
module top (
    input  logic reset,

    output logic lcd_rs,
    output logic lcd_e,
    output logic [3:0] lcd_db,
	output logic debug_powerup

);

    logic int_osc;
	
	// Internal High Speed Oscillator generates clock signal at 
    // 12 MHz
    HSOSC #(.CLKHF_DIV(2'b10))
		clk (.CLKHFPU(1'b1), .CLKHFEN(1'b1), .CLKHF(int_osc));

    // LCD Hello World controller
    lcd_hello_world #(
        .CLK_HZ(12000000)
    ) lcd_inst (
        .clk(int_osc),
        .reset(reset),

        .transistor_rs(lcd_rs),
        .transistor_e(lcd_e),
        .transistor_db(lcd_db),
		.debug_powerup(debug_powerup)
    );

endmodule
