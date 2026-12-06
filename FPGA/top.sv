// Lindsey Sands
// lsands@g.hmc.edu
// 11-14-2026
// This is the top module for the Chiikawa Just Dance game. 
module top(input logic start, 
            input logic songSelect,
            input logic reset, 
            input logic spi_sclk,
            input logic spi_cs_n,
            input logic spi_mosi,
            input logic spi_miso, // unused
            input logic game_end,

            output logic spi_ready,
            output logic frame_error, // for debugging
            
            output logic song,
            output logic gameStart,
            
            output logic lcd_rs,
            output logic lcd_e,
            output logic [3:0] lcd_db);
    logic[319:0] songSelLCD, jdLCD, lcd;
    logic[159:0] lcdRow1, lcdRow2;
	logic int_osc, ready, done;

    assign lcdRow1 = lcd[319:160];
	  assign lcdRow2 = lcd[159:0];

    // Internal High Speed Oscillator generates clock signal at 
    // 12 MHz
    HSOSC #(.CLKHF_DIV(2'b10))
		clk (.CLKHFPU(1'b1), .CLKHFEN(1'b1), .CLKHF(int_osc));
	
	logic en;
	assign en = 1;

    lcdMux lm(start, jdLCD, songSelLCD, lcd);
    songFSM sf(int_osc, reset, en, songSelect, start, 
      songSelLCD, gameStart, song);
    justDance jd(int_osc, reset, gameStart, game_end,
      spi_sclk, spi_cs_n, spi_mosi, spi_miso, 
      spi_ready, jdLCD, ready, done, frame_error);
    lcdOutput out(int_osc, reset, done, lcdRow1, lcdRow2, 
      lcd_rs, lcd_e, lcd_db);
endmodule