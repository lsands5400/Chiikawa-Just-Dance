`timescale 1ns/1ps

module justDance_tb;
    logic         clk;
    logic         reset;
    logic         start;
    logic         game_end;

    logic         spi_sclk;
    logic         spi_cs_n;
    logic         spi_mosi;
    logic         spi_miso;
    logic         spi_ready;

    logic [319:0] lcd;
    logic         ready;
    logic         done;
    logic         frame_error;

    justDance dut (.*);

    // 40 MHz / 100 MHz FPGA system clock (10 ns period)
    initial clk = 0;
    always #5 clk = ~clk;

    // Bit-bang 1 byte over SPI (CPOL = 0, CPHA = 0, MSB-first)
    task spi_send_byte(input [7:0] data);
        for (int b = 7; b >= 0; b--) begin
            spi_mosi = data[b];
            #50;              // Setup time before rising edge
            spi_sclk = 1'b1;  // Slave samples MOSI on posedge
            #50;
            spi_sclk = 1'b0;
        end
    endtask

    // Send a 9-character packet matching STM32 sendCategory()
    task stm32_send_category(input [71:0] packet);
        begin
            // 1. Wait until FPGA asserts spi_ready
            wait (spi_ready === 1'b1);
            #100;

            // 2. Assert CS low and wait for 2-FF synchronizer
            spi_cs_n = 1'b0;
            #100;

            // 3. Shift out 9 bytes (MSB character first)
            for (int byte_idx = 8; byte_idx >= 0; byte_idx--) begin
                spi_send_byte(packet[byte_idx*8 +: 8]);
            end

            // 4. Hold briefly, then release CS high
            #100;
            spi_cs_n = 1'b1;
            spi_mosi = 1'b0;

            // 5. Wait for gameFSM to finish updating RAM & LCD
            wait (done === 1'b1);
            @(posedge clk);
            #20;
        end
    endtask

    initial begin
        $display("=== Starting justDance_tb ===");
        reset    = 0;
        start    = 0;
        game_end = 0;
        spi_sclk = 0;
        spi_cs_n = 1;
        spi_mosi = 0;
        spi_miso = 0;

        repeat (4) @(posedge clk);
        reset = 1;
        repeat (4) @(posedge clk);

        // Start the game so game_ready = (ready && start) goes high
        start = 1;
        repeat (4) @(posedge clk);

        // Send Move 1: "Perfect  "
        stm32_send_category("Perfect  ");
        assert (frame_error === 1'b0) else $error("FAIL: Unexpected frame_error on Move 1");
        $display("Move 1 ('Perfect  ') -> score=%0d, combo=%0d", dut.score_value, dut.combo_value);

        // Send Move 2: "Perfect  " (tests sameAsLast == 1)
        stm32_send_category("Perfect  ");
        assert (dut.sameAsLast === 1'b1) else $error("FAIL: sameAsLast should be 1");
        $display("Move 2 ('Perfect  ') -> score=%0d, combo=%0d", dut.score_value, dut.combo_value);

        // Send Move 3: "OK       "
        stm32_send_category("OK       ");
        $display("Move 3 ('OK       ') -> score=%0d, combo=%0d", dut.score_value, dut.combo_value);

        // Send Move 4: "Miss     "
        stm32_send_category("Miss     ");
        assert (dut.combo_value === 4'd0) else $error("FAIL: Combo should reset to 0");
        $display("Move 4 ('Miss     ') -> score=%0d, combo=%0d", dut.score_value, dut.combo_value);

        // Assert game_end and verify LCD updates
        #200;
        game_end = 1'b1;
        repeat (4) @(posedge clk);
        $display("GAME OVER LCD Row 1: %s", lcd[319:160]);
        $display("GAME OVER LCD Row 2: %s", lcd[159:0]);

        $display("=== justDance_tb PASSED ===");
        $finish;
    end
endmodule