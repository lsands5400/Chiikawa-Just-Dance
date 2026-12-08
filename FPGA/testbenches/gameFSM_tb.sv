`timescale 1ns/1ps

module gameFSM_tb;
    logic        clk;
    logic        reset;
    logic [71:0] category;
    logic        category_valid;
    logic        same;
    logic        ready;
    logic        done;
    logic [16:0] score_value;
    logic [3:0]  combo_value;

    gameFSM dut (.*);

    initial clk = 0;
    always #5 clk = ~clk;

    task send_judgment(input [71:0] cat, input logic is_same);
        begin
            wait (ready === 1'b1);
            @(posedge clk);
            category       <= cat;
            same           <= is_same;
            category_valid <= 1'b1;
            @(posedge clk);
            category_valid <= 1'b0;

            // Wait for 1-cycle done pulse
            wait (done === 1'b1);
            @(posedge clk);
            #1;
        end
    endtask

    initial begin
        $display("=== Starting gameFSM_tb ===");
        reset = 0; category = "         "; category_valid = 0; same = 0;
        repeat (2) @(posedge clk);
        reset = 1;

        // Wait for INIT_SCORE -> INIT_COMBO -> IDLE
        wait (ready === 1'b1);
        #1;
        assert (score_value === 17'd0 && combo_value === 4'd0)
            else $error("FAIL: Initial score/combo not 0");

        // 1. First "Perfect  " (same = 0 -> +3000, combo stays 0)
        send_judgment("Perfect  ", 1'b0);
        $display("After 1st Perfect (same=0): score=%0d, combo=%0d", score_value, combo_value);
        assert (score_value == 17'd3000 && combo_value == 4'd0)
            else $error("FAIL: Expected score=3000, combo=0; got score=%0d, combo=%0d", score_value, combo_value);

        // 2. Second "Perfect  " (same = 1 -> combo increments to 1)
        send_judgment("Perfect  ", 1'b1);
        $display("After 2nd Perfect (same=1): score=%0d, combo=%0d", score_value, combo_value);
        assert (score_value > 17'd3000 && combo_value == 4'd1)
            else $error("FAIL: Expected combo=1; got score=%0d, combo=%0d", score_value, combo_value);

        // 3. Third "Perfect  " (same = 1 -> combo increments to 2)
        send_judgment("Perfect  ", 1'b1);
        $display("After 3rd Perfect (same=1): score=%0d, combo=%0d", score_value, combo_value);
        assert (combo_value == 4'd2)
            else $error("FAIL: Expected combo=2; got score=%0d, combo=%0d", score_value, combo_value);

        // 4. "Good     " (same = 0 -> +2000, combo resets to 0)
        send_judgment("Good     ", 1'b0);
        $display("After Good (same=0): score=%0d, combo=%0d", score_value, combo_value);
        assert (combo_value == 4'd0)
            else $error("FAIL: Expected combo reset to 0 on same=0; got %0d", combo_value);

        // 5. "Miss     " (same = 0 -> +0, combo stays 0)
        send_judgment("Miss     ", 1'b0);
        $display("After Miss: score=%0d, combo=%0d", score_value, combo_value);
        assert (combo_value == 4'd0)
            else $error("FAIL: Miss did not keep combo at 0; got %0d", combo_value);

        $display("=== gameFSM_tb PASSED ===");
        $finish;
    end
endmodule