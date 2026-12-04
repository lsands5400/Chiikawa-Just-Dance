module lcdOutput #(
    parameter integer CLK_HZ = 12_000_000
)(
    input  logic       clk,
    input  logic       reset,
    input  logic       row1,
    input  logic       row2,

    output logic       transistor_rs,
    output logic       transistor_e,
    output logic [3:0] transistor_db,
);

    // Timing constants
    localparam integer POWER_WAIT   = CLK_HZ / 10;        // 100 ms
    localparam integer SETUP_WAIT   = CLK_HZ / 500_000;   // 2 us (safe margin for level shifters)
    localparam integer E_CYCLES     = CLK_HZ / 100_000;   // 10 us
    localparam integer INIT_WAIT_5M = CLK_HZ / 200;       // 5 ms (> 4.1 ms required)
    localparam integer INIT_WAIT    = CLK_HZ / 5_000;     // 200 us (> 100 us required)
    localparam integer CLEAR_WAIT   = CLK_HZ / 400;       // 2.5 ms (> 1.52 ms required)

    // Sequence:
    // 0: Single nibble 0x3 (wait 5 ms)
    // 1: Single nibble 0x3 (wait 200 us)
    // 2: Single nibble 0x3 (wait 200 us)
    // 3: Single nibble 0x2 -> Switches to 4-bit mode (wait 200 us)
    // 4: Function set 0x28 (4-bit, 2-line, 5x8 font)
    // 5: Display OFF 0x08
    // 6: Clear display 0x01 (wait 2.5 ms)
    // 7: Entry mode 0x06 (increment, no shift)
    // 8: Display ON 0x0C (display on, cursor off)
    // 9: First row address 0x80
    // 10-21: First row text ("HELLO WORLD!")
    // 22: Second row address 0xC0
    // 23-37: Second row text ("ICE40 UP5K TEST")

    localparam logic [5:0] LAST_INDEX = 6'd37;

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
    logic [5:0]  index;
    logic        nibble_phase;

    logic [7:0]  current_byte;
    logic [3:0]  current_nibble;
    logic        current_rs;
    logic        is_single_nibble;

    logic        lcd_rs;
    logic [3:0]  lcd_db;

    // Command and character lookup
    function automatic logic [7:0] get_data(input logic [5:0] i);
        case (i)
            // Single-nibble initialization steps (upper nibble holds value)
            6'd0:  get_data = 8'h30;
            6'd1:  get_data = 8'h30;
            6'd2:  get_data = 8'h30;
            6'd3:  get_data = 8'h20;

            // Standard 4-bit commands
            6'd4:  get_data = 8'h28; // Function set: 4-bit, 2 lines, 5x8 dots
            6'd5:  get_data = 8'h08; // Display OFF
            6'd6:  get_data = 8'h01; // Clear display
            6'd7:  get_data = 8'h06; // Entry mode set: increment
            6'd8:  get_data = 8'h0C; // Display ON, cursor OFF
            6'd9:  get_data = 8'h80; // Set DDRAM address: Row 0, Col 0

            // TODO: Write a for loop to replace this
            // First row: HELLO WORLD!
            6'd10: get_data = "H";
            6'd11: get_data = "E";
            6'd12: get_data = "L";
            6'd13: get_data = "L";
            6'd14: get_data = "O";
            6'd15: get_data = " ";
            6'd16: get_data = "W";
            6'd17: get_data = "O";
            6'd18: get_data = "R";
            6'd19: get_data = "L";
            6'd20: get_data = "D";
            6'd21: get_data = "!";

            // Second row address
            6'd22: get_data = 8'hC0; // Set DDRAM address: Row 1, Col 0

            // Second row: ICE40 UP5K TEST
            6'd23: get_data = "I";
            6'd24: get_data = "C";
            6'd25: get_data = "E";
            6'd26: get_data = "4";
            6'd27: get_data = "0";
            6'd28: get_data = " ";
            6'd29: get_data = "U";
            6'd30: get_data = "P";
            6'd31: get_data = "5";
            6'd32: get_data = "K";
            6'd33: get_data = " ";
            6'd34: get_data = "T";
            6'd35: get_data = "E";
            6'd36: get_data = "S";
            6'd37: get_data = "T";

            default: get_data = 8'h00;
        endcase
    endfunction

    // RS = 1 only for character data
    function automatic logic get_rs(input logic [5:0] i);
        if ((i >= 6'd10 && i <= 6'd21) ||
            (i >= 6'd23 && i <= 6'd37))
            get_rs = 1'b1;
        else
            get_rs = 1'b0;
    endfunction

    // Execution wait time after a transfer completes
    function automatic integer get_exec_wait(input logic [5:0] i);
        if (i == 6'd0)
            get_exec_wait = INIT_WAIT_5M;
        else if (i == 6'd6)
            get_exec_wait = CLEAR_WAIT;
        else
            get_exec_wait = INIT_WAIT;
    endfunction

    // Select the nibble to transmit
    always_comb begin
        current_byte     = get_data(index);
        current_rs       = get_rs(index);
        is_single_nibble = (index <= 6'd3);

        if (!nibble_phase)
            current_nibble = current_byte[7:4];
        else
            current_nibble = current_byte[3:0];
    end

    // LCD controller FSM
    always_ff @(posedge clk or negedge reset) begin
        if (!reset) begin
            state        <= POWER_UP;
            timer        <= 32'd0;
            index        <= 6'd0;
            nibble_phase <= 1'b0;

            lcd_rs       <= 1'b0;
            lcd_db       <= 4'd0;
        end
        else begin
            case (state)

                POWER_UP: begin
                    lcd_rs <= 1'b0;
                    lcd_db <= 4'd0;

                    if (timer >= POWER_WAIT - 1) begin
                        timer        <= 32'd0;
                        index        <= 6'd0;
                        nibble_phase <= 1'b0;
                        state        <= SETUP;
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Put RS and data nibble on the bus
                SETUP: begin
                    lcd_rs <= current_rs;
                    lcd_db <= current_nibble;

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

                // Pulse E HIGH (LCD latches data on falling edge of E)
                E_HIGH: begin
                    if (timer >= E_CYCLES - 1) begin
                        timer <= 32'd0;
                        state <= E_LOW;
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Hold E LOW for data hold time, then decide next nibble vs exec wait
                E_LOW: begin
                    if (timer >= SETUP_WAIT - 1) begin
                        timer <= 32'd0;

                        if (is_single_nibble || nibble_phase) begin
                            // Full instruction/nibble sent; wait for LCD execution
                            state <= EXEC_WAIT;
                        end
                        else begin
                            // High nibble done; immediately set up low nibble
                            nibble_phase <= 1'b1;
                            state        <= SETUP;
                        end
                    end
                    else begin
                        timer <= timer + 32'd1;
                    end
                end

                // Wait for the LCD to finish processing the instruction
                EXEC_WAIT: begin
                    if (timer >= get_exec_wait(index) - 1) begin
                        timer        <= 32'd0;
                        nibble_phase <= 1'b0;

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

                FINISHED: begin
                    timer <= 32'd0;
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