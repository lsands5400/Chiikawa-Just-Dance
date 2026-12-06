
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
    output logic [3:0]    transistor_db
);

    // Timing constants
    localparam integer POWER_WAIT   = CLK_HZ / 10;        // 100 ms
    localparam integer SETUP_WAIT   = CLK_HZ / 500_000;   // 2 us
    localparam integer E_CYCLES     = CLK_HZ / 100_000;   // 10 us
    localparam integer INIT_WAIT_5M = CLK_HZ / 200;       // 5 ms
    localparam integer INIT_WAIT    = CLK_HZ / 5_000;     // 200 us
    localparam integer CLEAR_WAIT   = CLK_HZ / 400;       // 2.5 ms

    // Transfer index:
    // 0: 0x3 nibble (initialization)
    // 1: 0x3 nibble
    // 2: 0x3 nibble
    // 3: 0x2 nibble (switch to 4-bit mode)
    // 4: 0x28 Function set: 4-bit, 2 lines, 5x8
    // 5: 0x08 Display OFF
    // 6: 0x01 Clear display
    // 7: 0x06 Entry mode: increment
    // 8: 0x0C Display ON, cursor OFF
    // 9: 0x80 Set DDRAM address: row 1
    // 10-29: Row 1 characters
    // 30: 0xC0 Set DDRAM address: row 2
    // 31-50: Row 2 characters

    localparam logic [5:0] REFRESH_INDEX = 6'd9;
    localparam logic [5:0] LAST_INDEX    = 6'd50;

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

    logic [31:0] timer;
    logic [5:0] index;

    // 0 = upper nibble, 1 = lower nibble
    logic nibble_phase;

    logic [159:0] row1_buf;
    logic [159:0] row2_buf;
    logic refresh_pending;

    logic [7:0] current_byte;
    logic [3:0] current_nibble;
    logic current_rs;

    logic lcd_rs;
    logic [3:0] lcd_db;


    // Get the byte associated with the current transfer
    function automatic logic [7:0] get_data(input logic [5:0] i);

        logic [4:0] char_pos;

        if (i >= 6'd10 && i <= 6'd29) begin
            char_pos = 5'd19 - (i - 6'd10);
            get_data = row1_buf[char_pos * 8 +: 8];
        end
        else if (i >= 6'd31 && i <= 6'd50) begin
            char_pos = 5'd19 - (i - 6'd31);
            get_data = row2_buf[char_pos * 8 +: 8];
        end
        else begin
            case (i)
                6'd0:  get_data = 8'h03;
                6'd1:  get_data = 8'h03;
                6'd2:  get_data = 8'h03;
                6'd3:  get_data = 8'h02;

                6'd4:  get_data = 8'h28;
                6'd5:  get_data = 8'h08;
                6'd6:  get_data = 8'h01;
                6'd7:  get_data = 8'h06;
                6'd8:  get_data = 8'h0C;
                6'd9:  get_data = 8'h80;

                6'd30: get_data = 8'hC0;

                default: get_data = 8'h00;
            endcase
        end
    endfunction


    // RS = 1 for character data only
    function automatic logic get_rs(input logic [5:0] i);

        if ((i >= 6'd10 && i <= 6'd29) ||
            (i >= 6'd31 && i <= 6'd50))
            get_rs = 1'b1;
        else
            get_rs = 1'b0;

    endfunction


    // Execution wait after a complete transfer
    function automatic integer get_exec_wait(input logic [5:0] i);

        if (i == 6'd0)
            get_exec_wait = INIT_WAIT_5M;
        else if (i == 6'd6)
            get_exec_wait = CLEAR_WAIT;
        else
            get_exec_wait = INIT_WAIT;

    endfunction


    // Select the nibble to put on DB4-DB7
    always_comb begin

        current_byte = get_data(index);
        current_rs   = get_rs(index);

        if (index <= 6'd3) begin
            // Initialization sends one nibble per transfer
            current_nibble = current_byte[3:0];
        end
        else if (nibble_phase == 1'b0) begin
            // Upper nibble first
            current_nibble = current_byte[7:4];
        end
        else begin
            // Lower nibble second
            current_nibble = current_byte[3:0];
        end

    end


    // LCD controller FSM
    always_ff @(posedge clk or negedge reset) begin

        if (!reset) begin

            state           <= POWER_UP;
            timer           <= 32'd0;
            index           <= 6'd0;
            nibble_phase    <= 1'b0;

            row1_buf        <= 160'd0;
            row2_buf        <= 160'd0;
            refresh_pending <= 1'b0;

            lcd_rs          <= 1'b0;
            lcd_db          <= 4'd0;

        end
        else begin

            if (refresh)
                refresh_pending <= 1'b1;

            case (state)

                // Wait for LCD power-up
                POWER_UP: begin

                    lcd_rs <= 1'b0;
                    lcd_db <= 4'd0;

                    if (timer >= POWER_WAIT - 1) begin

                        timer           <= 32'd0;
                        index           <= 6'd0;
                        nibble_phase    <= 1'b0;

                        row1_buf        <= row1;
                        row2_buf        <= row2;
                        refresh_pending <= 1'b0;

                        state <= SETUP;

                    end
                    else begin
                        timer <= timer + 32'd1;
                    end

                end


                // Put RS and the selected nibble on the bus
                SETUP: begin

                    lcd_rs <= current_rs;
                    lcd_db <= current_nibble;

                    timer <= 32'd0;
                    state <= DATA_SETUP;

                end


                // Allow data and RS to settle
                DATA_SETUP: begin

                    if (timer >= SETUP_WAIT - 1) begin

                        timer <= 32'd0;
                        state <= E_HIGH;

                    end
                    else begin
                        timer <= timer + 32'd1;
                    end

                end


                // Enable HIGH
                E_HIGH: begin

                    if (timer >= E_CYCLES - 1) begin

                        timer <= 32'd0;
                        state <= E_LOW;

                    end
                    else begin
                        timer <= timer + 32'd1;
                    end

                end


                // Enable LOW
                E_LOW: begin

                    if (timer >= SETUP_WAIT - 1) begin

                        timer <= 32'd0;

                        if (index <= 6'd3) begin
                            // Initialization transfers use one nibble
                            nibble_phase <= 1'b0;
                            state <= EXEC_WAIT;
                        end
                        else if (nibble_phase == 1'b0) begin
                            // Upper nibble finished; send lower nibble
                            nibble_phase <= 1'b1;
                            state <= SETUP;
                        end
                        else begin
                            // Both nibbles finished
                            nibble_phase <= 1'b0;
                            state <= EXEC_WAIT;
                        end

                    end
                    else begin
                        timer <= timer + 32'd1;
                    end

                end


                // Wait for LCD instruction execution
                EXEC_WAIT: begin

                    if (timer >= get_exec_wait(index) - 1) begin

                        timer <= 32'd0;

                        if (index == LAST_INDEX) begin

                            state <= FINISHED;

                        end
                        else begin

                            index <= index + 6'd1;
                            nibble_phase <= 1'b0;
                            state <= SETUP;

                        end

                    end
                    else begin
                        timer <= timer + 32'd1;
                    end

                end


                // Wait for refresh request
                FINISHED: begin

                    timer <= 32'd0;

                    if (refresh || refresh_pending) begin

                        row1_buf        <= row1;
                        row2_buf        <= row2;
                        refresh_pending <= 1'b0;

                        index        <= REFRESH_INDEX;
                        nibble_phase <= 1'b0;

                        state <= SETUP;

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
    // FPGA LOW  -> transistor OFF -> LCD HIGH
    // FPGA HIGH -> transistor ON  -> LCD LOW

    assign transistor_rs = ~lcd_rs;
    assign transistor_e  = ~(state == E_HIGH);
    assign transistor_db = ~lcd_db;

endmodule
