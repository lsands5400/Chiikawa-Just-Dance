// Lindsey Sands
// lsands@g.hmc.edu
// 11-14-2026
// This is the top module for the Chiikawa Just Dance game. 
module top(input logic start, // Active-low physical pushbutton
            input logic songSelect, // Active-low physical pushbutton
            input logic reset, // Active-low physical pushbutton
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
    logic startButton; 
    logic songButton;
	logic         lcd_refresh;
    logic [319:0] lcd_prev;

    assign lcdRow1 = lcd[319:160];
	  assign lcdRow2 = lcd[159:0];

    // Internal High Speed Oscillator generates clock signal at 
    // 12 MHz
    HSOSC #(.CLKHF_DIV(2'b10))
		clk (.CLKHFPU(1'b1), .CLKHFEN(1'b1), .CLKHF(int_osc));
		
	// Synchronize and debounce active-low buttons (~20 ms @ 12 MHz = 240,000 cycles)
    buttonDebounce #(.DEBOUNCE_CYCLES(240_000)) db_start (
        .clk     (int_osc),
        .reset_n (reset),
        .btn_n   (start),
        .btn_out (startButton)
    );

    buttonDebounce #(.DEBOUNCE_CYCLES(240_000)) db_song (
        .clk     (int_osc),
        .reset_n (reset),
        .btn_n   (songSelect),
        .btn_out (songButton)
    );

    // Automatically pulse lcd_refresh whenever the selected LCD text changes OR game updates
    always_ff @(posedge int_osc or negedge reset) begin
        if (!reset) begin
            lcd_prev    <= 320'd0;
            lcd_refresh <= 1'b0;
        end
        else begin
            lcd_prev    <= lcd;
            lcd_refresh <= done || (lcd != lcd_prev);
        end
    end
	
	logic en;
	assign en = 1;

    lcdMux lm(gameStart, jdLCD, songSelLCD, lcd);
    songFSM sf(int_osc, reset, en, songButton, startButton, 
      songSelLCD, gameStart, song);
    justDance jd(int_osc, reset, gameStart, game_end,
      spi_sclk, spi_cs_n, spi_mosi, spi_miso, 
      spi_ready, jdLCD, ready, done, frame_error);
    lcdOutput out(int_osc, reset, lcd_refresh, lcdRow1, lcdRow2, 
      lcd_rs, lcd_e, lcd_db);
endmodule