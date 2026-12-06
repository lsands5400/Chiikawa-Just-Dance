module lcdOutput #(
    parameter integer CLK_HZ = 12_000_000
)(
    input  logic          clk,
    input  logic          reset,
    input  logic          refresh,
    input  logic [159:0]  row1,
    input  logic [159:0]  row2,

    output logic          transistor_rs,
    output logic          transistor_e,
    output logic [7:0]    transistor_db
);

    // Timing constants
    localparam integer POWER_WAIT   = CLK_HZ / 10;        // 100 ms
    localparam integer SETUP_WAIT   = CLK_HZ / 500_000;   // 2 us
    localparam integer E_CYCLES     = CLK_HZ / 100_000;   // 10 us
    localparam integer INIT_WAIT_5M = CLK_HZ / 200;       // 5 ms (> 4.1 ms required)
    localparam integer INIT_WAIT    = CLK_HZ / 5_000;     // 200 us (> 100 us required)
    localparam integer CLEAR_WAIT   = CLK_HZ / 400;       // 2.5 ms (> 1.52 ms required)

    // Sequence (50 total 8-bit transfers):
    // 0:     0x30 - Function set 8-bit (wait 5 ms)
    // 1:     0x30 - Function set 8-bit (wait 200 us)
    // 2:     0x30 - Function set 8-bit (wait 200 us)
    // 3:     0x38 - Function set: 8-bit, 2 lines, 5x8 dots
    // 4:     0x08 - Display OFF
    // 5:     0x01 - Clear display (wait 2.5 ms)
    // 6:     0x06 - Entry mode set: increment
    // 7:     0x0C - Display ON, cursor OFF
    // 8:     0x80 - Set DDRAM address: Row 0, Col 0  <-- Refresh restarts here
    // 9-28:  Row 1 characters (20 bytes)
    // 29:    0xC0 - Set DDRAM address: Row 1, Col 0
    // 30-49: Row 2 characters (20 bytes)

    localparam logic [5:0] REFRESH_INDEX = 6'd8;
    localparam logic [5:0] LAST_INDEX    = 6'd49;

    typedef enum logic [2:0] {
        POWER_UP,
        SETUP,
        DATA_SETUP,
        E_HIGH,
        E_LOW,
        EXEC_WAIT,
        FINISHED
    } state_t;

    state_t state;

    logic [31:0]  timer;
    logic [5:0]   index;

    logic [159:0] row1_buf;
    logic [159:0] row2_buf;
    logic         refresh_pending;

    logic [7:0]   current_byte;
    logic         current_rs;

    logic         lcd_rs;
    logic [7:0]   lcd_db;

    // Command and character lookup (reads from buffered row1_buf / row2_buf)
    function automatic logic [7:0] get_data(input logic [5:0] i);
        logic [4:0] char_pos;
        if (i >= 6'd9 && i <= 6'd28) begin
            char_pos = 5'd19 - (i - 6'd9);
            get_data = row1_buf[char_pos * 8 +: 8];
        end
        else if (i >= 6'd30 && i <= 6'd49) begin
            char_pos = 5'd19 - (i - 6'd30);
            get_data = row2_buf[char_pos * 8 +: 8];
        end
        else begin
            case (i)
                6'd0:  get_data = 8'h30; // 8-bit init #1
                6'd1:  get_data = 8'h30; // 8-bit init #2
                6'd2:  get_data = 8'h30; // 8-bit init #3
                6'd3:  get_data = 8'h38; // Function set: 8-bit, 2 lines, 5x8 dots
                6'd4:  get_data = 8'h08; // Display OFF
                6'd5:  get_data = 8'h01; // Clear display
                6'd6:  get_data = 8'h06; // Entry mode set: increment
                6'd7:  get_data = 8'h0C; // Display ON, cursor OFF
                6'd8:  get_data = 8'h80; // Set DDRAM address: Row 0, Col 0
                6'd29: get_data = 8'hC0; // Set DDRAM address: Row 1, Col 0

                default: get_data = 8'h00;
            endcase
        end
    endfunction

    // RS = 1 only for character data (indices 9..28 and 30..49)
    function automatic logic get_rs(input logic [5:0] i);
        if ((i >= 6'd9 && i <= 6'd28) ||
            (i >= 6'd30 && i <= 6'd49))
            get_rs = 1'b1;
        else
            get_rs = 1'b0;
    endfunction

    // Execution wait time after a transfer completes
    function automatic integer get_exec_wait(input logic [5:0] i);
        if (i == 6'd0)
            get_exec_wait = INIT_WAIT_5M;
        else if (i == 6'd5)
            get_exec_wait = CLEAR_WAIT;
        else
            get_exec_wait = INIT_WAIT;
    endfunction

    // Combinational lookup for current byte and RS
    always_comb begin
        current_byte = get_data(index);
        current_rs   = get_rs(index);
    end

    // LCD controller FSM
    always_ff @(posedge clk or negedge reset) begin
        if (!reset) begin
            state           <= POWER_UP;
            timer           <= 32'd0;
            index           <= 6'd0;
            row1_buf        <= 160'd0;
            row2_buf        <= 160'd0;
            refresh_pending <= 1'b0;

            lcd_rs          <= 1'b0;
            lcd_db          <= 8'd0;
        end
        else begin
            // Capture any refresh pulse that arrives while busy
            if (refresh)
                refresh_pending <= 1'b1;

            case (state)

                POWER_UP: begin
                    lcd_rs <= 1'b0;
                    lcd_db <= 8'd0;

                    if (timer >= POWER_WAIT - 1) begin
                        timer           <= 32'd0;
                        index           <= 6'd0;
                        row1_buf        <= row1;
                        row2_buf        <= row2;
                        refresh_pending <= 1'b0;
                        state           <= SETUP;
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Put RS and full 8-bit data byte on the bus
                SETUP: begin
                    lcd_rs <= current_rs;
                    lcd_db <= current_byte;

                    timer  <= 32'd0;
                    state  <= DATA_SETUP;
                end

                // Allow data/RS to settle before E rises
                DATA_SETUP: begin
                    if (timer >= SETUP_WAIT - 1) begin
                        timer <= 32'd0;
                        state <= E_HIGH;
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Pulse E HIGH (LCD latches all 8 bits on falling edge of E)
                E_HIGH: begin
                    if (timer >= E_CYCLES - 1) begin
                        timer <= 32'd0;
                        state <= E_LOW;
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Hold E LOW for data hold time before waiting for execution
                E_LOW: begin
                    if (timer >= SETUP_WAIT - 1) begin
                        timer <= 32'd0;
                        state <= EXEC_WAIT;
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Wait for the LCD to finish processing the instruction
                EXEC_WAIT: begin
                    if (timer >= get_exec_wait(index) - 1) begin
                        timer <= 32'd0;

                        if (index == LAST_INDEX) begin
                            state <= FINISHED;
                        end
                        else begin
                            index <= index + 6'd1;
                            state <= SETUP;
                        end
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Idle until refresh == 1 (or a refresh arrived during the previous write)
                FINISHED: begin
                    timer <= 32'd0;

                    if (refresh || refresh_pending) begin
                        row1_buf        <= row1;
                        row2_buf        <= row2;
                        refresh_pending <= 1'b0;
                        index           <= REFRESH_INDEX; // Jump to 0x80 (Row 0, Col 0)
                        state           <= SETUP;
                    end
                end

                default: begin
                    state <= POWER_UP;
                    timer <= 32'd0;
                end

            endcase
        end
    end

    // NPN transistor inversion:
    // FPGA LOW  -> transistor OFF -> pull-up pulls LCD pin HIGH
    // FPGA HIGH -> transistor ON  -> transistor pulls LCD pin LOW
    assign transistor_rs = ~lcd_rs;
    assign transistor_e  = ~(state == E_HIGH);
    assign transistor_db = ~lcd_db;

endmodule