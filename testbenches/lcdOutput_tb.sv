`timescale 1ns/1ps

module lcdOutput_tb();
    logic         clk;
    logic         reset;
    logic [159:0] row1;
    logic [159:0] row2;

    logic         transistor_rs;
    logic         transistor_e;
    logic [3:0]   transistor_db;

    // Reconstructed un-inverted LCD bus signals
    logic         lcd_rs;
    logic         lcd_e;
    logic [3:0]   lcd_db;

    assign lcd_rs = ~transistor_rs;
    assign lcd_e  = ~transistor_e;
    assign lcd_db = ~transistor_db;

    // Use a scaled-down CLK_HZ (1 MHz) for fast simulation while keeping cycle ratios valid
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

    // Monitor & reconstruct every byte latched by the LCD on the falling edge of E
    logic        nibble_toggle = 0;
    logic [3:0]  upper_nibble;
    logic [7:0]  captured_byte;
    int          transfer_count = 0;

    always @(negedge lcd_e) begin
        if (reset) begin
            // First 4 transfers (0..3) are single-nibble 4-bit initialization commands
            if (transfer_count < 4) begin
                $display("[%0t ns] Init Nibble %0d | RS=%b | Nibble=0x%1h",
                         $time, transfer_count, lcd_rs, lcd_db);
                transfer_count++;
            end
            else begin
                if (!nibble_toggle) begin
                    upper_nibble  = lcd_db;
                    nibble_toggle = 1'b1;
                end
                else begin
                    captured_byte = {upper_nibble, lcd_db};
                    nibble_toggle = 1'b0;

                    if (lcd_rs)
                        $display("[%0t ns] Transfer %0d | DATA (RS=1) | 0x%2h ('%s')",
                                 $time, transfer_count, captured_byte, captured_byte);
                    else
                        $display("[%0t ns] Transfer %0d | CMD  (RS=0) | 0x%2h",
                                 $time, transfer_count, captured_byte);

                    transfer_count++;
                end
            end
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

        // Wait until the controller finishes transmitting all 51 entries
        wait (dut.state == dut.FINISHED);
        #5000;

        // Verify total transfers: 4 init nibbles + 47 full bytes = 51 transfers
        assert (transfer_count == 51)
            $display("PASS: All %0d LCD initialization and character transfers completed!", transfer_count);
        else
            $error("FAIL: Expected 51 transfers, but captured %0d.", transfer_count);

        $finish;
    end
endmodule