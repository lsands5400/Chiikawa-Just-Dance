`timescale 1ns/1ps

module lcdOutput_tb();
    logic         clk;
    logic         reset;
    logic [159:0] row1;
    logic [159:0] row2;

    logic         transistor_rs;
    logic         transistor_e;
    logic [7:0]   transistor_db;

    // Reconstructed un-inverted LCD bus signals
    logic         lcd_rs;
    logic         lcd_e;
    logic [7:0]   lcd_db;

    assign lcd_rs = ~transistor_rs;
    assign lcd_e  = ~transistor_e;
    assign lcd_db = ~transistor_db;

    // Scaled-down CLK_HZ (1 MHz) for fast simulation
    lcdOutput #(
        .CLK_HZ(1_000_000)
    ) dut (
        .clk           (clk),
        .reset         (reset),
        .row1          (row1),
        .row2          (row2),
        .transistor_rs (transistor_rs),
        .transistor_e  (transistor_e),
        .transistor_db (transistor_db)
    );

    // 1 MHz clock (1000 ns period)
    always begin
        clk = 0; #500;
        clk = 1; #500;
    end

    // Monitor & log every 8-bit byte latched by the LCD on the falling edge of E
    int transfer_count = 0;

    always @(negedge lcd_e) begin
        if (reset) begin
            if (lcd_rs)
                $display("[%0t ns] Transfer %0d | DATA (RS=1) | 0x%2h ('%s')",
                         $time, transfer_count, lcd_db, lcd_db);
            else
                $display("[%0t ns] Transfer %0d | CMD  (RS=0) | 0x%2h",
                         $time, transfer_count, lcd_db);

            transfer_count++;
        end
    end

    // Stimulus
    initial begin
        // Pad strings to 20 characters (160 bits)
        row1 = "PERFECT  COMBO = 1x ";
        row2 = "SCORE: 60000        ";

        // Apply active-low reset
        reset = 0;
        #2000;
        reset = 1;

        // Wait until the controller finishes transmitting all 50 bytes
        wait (dut.state == dut.FINISHED);
        #5000;

        // Verify total transfers: 8 commands + 20 row1 chars + 1 cmd + 20 row2 chars = 50
        assert (transfer_count == 50)
            $display("PASS: All %0d 8-bit LCD transfers completed!", transfer_count);
        else
            $error("FAIL: Expected 50 transfers, but captured %0d.", transfer_count);

        $finish;
    end
endmodule