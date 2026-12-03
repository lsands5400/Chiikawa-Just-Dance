module lcd_hello_world #(
    parameter integer CLK_HZ = 12_000_000
)(
    input  logic       clk,
    input  logic       reset, // Active-low reset

    output logic       transistor_rs,
    output logic       transistor_e,
    output logic [3:0] transistor_db,
    output logic       debug_powerup
);

    // Timing in clock cycles
    localparam integer POWER_WAIT = CLK_HZ / 10;      // 100 ms power-on settle
    localparam integer INIT1_WAIT = (CLK_HZ / 1000) * 5; // 5 ms (>= 4.1 ms required)
    localparam integer INIT_WAIT  = CLK_HZ / 1000;    // 1 ms (>= 100 us required)
    localparam integer CMD_WAIT   = CLK_HZ / 1000;    // 1 ms normal command/data
    localparam integer CLEAR_WAIT = CLK_HZ / 100;     // 10 ms clear display (> 1.52 ms)
    localparam integer E_CYCLES   = CLK_HZ / 100_000; // 10 us E high / E low

    localparam logic [5:0] LAST_INDEX = 6'd35;

    typedef enum logic [2:0] {
        POWER_UP,
        SETUP,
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
    logic        current_rs;
    logic [3:0]  current_nibble;

    logic        lcd_rs;
    logic        lcd_e;
    logic [3:0]  lcd_db;

    // Index map:
    // 0..3:   3, 3, 3, 2 initialization nibbles (4-bit mode entry)
    // 4:      0x28 function set (4-bit, 2 lines, 5x8 dots)
    // 5:      0x0C display on, cursor off, blink off
    // 6:      0x01 clear display
    // 7:      0x06 entry mode (increment cursor, no shift)
    // 8..19:  "HELLO WORLD!"
    // 20:     0xC0 DDRAM address for line 2, column 0
    // 21..35: "ICE40 UP5K TEST"
    function automatic logic [7:0] get_data(input logic [5:0] i);
        case (i)
            6'd4:  get_data = 8'h28;
            6'd5:  get_data = 8'h0C;
            6'd6:  get_data = 8'h01;
            6'd7:  get_data = 8'h06;

            6'd8:  get_data = "H";
            6'd9:  get_data = "E";
            6'd10: get_data = "L";
            6'd11: get_data = "L";
            6'd12: get_data = "O";
            6'd13: get_data = " ";
            6'd14: get_data = "W";
            6'd15: get_data = "O";
            6'd16: get_data = "R";
            6'd17: get_data = "L";
            6'd18: get_data = "D";
            6'd19: get_data = "!";

            6'd20: get_data = 8'hC0;

            6'd21: get_data = "I";
            6'd22: get_data = "C";
            6'd23: get_data = "E";
            6'd24: get_data = "4";
            6'd25: get_data = "0";
            6'd26: get_data = " ";
            6'd27: get_data = "U";
            6'd28: get_data = "P";
            6'd29: get_data = "5";
            6'd30: get_data = "K";
            6'd31: get_data = " ";
            6'd32: get_data = "T";
            6'd33: get_data = "E";
            6'd34: get_data = "S";
            6'd35: get_data = "T";

            default: get_data = 8'h00;
        endcase
    endfunction

    function automatic logic get_rs(input logic [5:0] i);
        if ((i >= 6'd8 && i <= 6'd19) || (i >= 6'd21 && i <= 6'd35))
            get_rs = 1'b1;
        else
            get_rs = 1'b0;
    endfunction

    function automatic integer get_exec_wait(input logic [5:0] i);
        if (i == 6'd0)
            get_exec_wait = INIT1_WAIT;
        else if (i < 6'd4)
            get_exec_wait = INIT_WAIT;
        else if (i == 6'd6)
            get_exec_wait = CLEAR_WAIT;
        else
            get_exec_wait = CMD_WAIT;
    endfunction

    always_comb begin
        current_byte = get_data(index);
        current_rs   = get_rs(index);

        if (index == 6'd0 || index == 6'd1 || index == 6'd2)
            current_nibble = 4'h3;
        else if (index == 6'd3)
            current_nibble = 4'h2;
        else if (!nibble_phase)
            current_nibble = current_byte[7:4];
        else
            current_nibble = current_byte[3:0];
    end

    always_ff @(posedge clk or negedge reset) begin
        if (!reset) begin
            state        <= POWER_UP;
            timer        <= 32'd0;
            index        <= 6'd0;
            nibble_phase <= 1'b0;

            lcd_rs       <= 1'b0;
            lcd_e        <= 1'b0;
            lcd_db       <= 4'd0;
        end else begin
            case (state)
                POWER_UP: begin
                    lcd_e  <= 1'b0;
                    lcd_rs <= 1'b0;
                    lcd_db <= 4'd0;

                    if (timer >= POWER_WAIT - 1) begin
                        timer        <= 32'd0;
                        index        <= 6'd0;
                        nibble_phase <= 1'b0;
                        state        <= SETUP;
                    end else begin
                        timer <= timer + 32'd1;
                    end
                end

                SETUP: begin
					lcd_rs <= (index < 6'd4) ? 1'b0 : current_rs;
					lcd_db <= current_nibble;
					lcd_e  <= 1'b0;
					if (timer >= E_CYCLES - 1) begin
						timer <= 32'd0;
						state <= E_HIGH;
					end else begin
						timer <= timer + 32'd1;
					end
				end

                E_HIGH: begin
                    lcd_e <= 1'b1;

                    if (timer >= E_CYCLES - 1) begin
                        timer <= 32'd0;
                        state <= E_LOW;
                    end else begin
                        timer <= timer + 32'd1;
                    end
                end

                E_LOW: begin
                    lcd_e <= 1'b0;

                    if (timer >= E_CYCLES - 1) begin
                        timer <= 32'd0;
                        state <= EXEC_WAIT;
                    end else begin
                        timer <= timer + 32'd1;
                    end
                end

                EXEC_WAIT: begin
                    if (timer >= get_exec_wait(index) - 1) begin
                        timer <= 32'd0;

                        if (index < 6'd4) begin
                            index <= index + 6'd1;
                            state <= SETUP;
                        end else if (!nibble_phase) begin
                            nibble_phase <= 1'b1;
                            state        <= SETUP;
                        end else begin
                            nibble_phase <= 1'b0;

                            if (index >= LAST_INDEX) begin
                                state <= FINISHED;
                            end else begin
                                index <= index + 6'd1;
                                state <= SETUP;
                            end
                        end
                    end else begin
                        timer <= timer + 32'd1;
                    end
                end

                FINISHED: begin
                    lcd_e  <= 1'b0;
                    lcd_rs <= 1'b0;
                    timer  <= 32'd0;
                end

                default: begin
                    state <= POWER_UP;
                    timer <= 32'd0;
                end
            endcase
        end
    end

    assign transistor_rs = ~lcd_rs;
    assign transistor_e  = ~lcd_e;
    assign transistor_db = ~lcd_db;
    assign debug_powerup = (state == POWER_UP);

endmodule