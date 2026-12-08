`timescale 1ns/1ps

module songFSM_tb;
    logic         clk;
    logic         reset;
    logic         en;
    logic         songSelect;
    logic         startButton;
    logic [319:0] songSelLCD;
    logic         start;
    logic         song;

    songFSM dut (.*);

    initial clk = 0;
    always #5 clk = ~clk;

    task press_select();
        begin
            @(posedge clk);
            songSelect <= 1'b1;
            repeat (3) @(posedge clk); // Hold for 3 cycles to verify single-edge trigger
            songSelect <= 1'b0;
            @(posedge clk);
        end
    endtask

    task press_start();
        begin
            @(posedge clk);
            startButton <= 1'b1;
            repeat (2) @(posedge clk);
            startButton <= 1'b0;
            @(posedge clk);
        end
    endtask

    initial begin
        $display("=== Starting songFSM_tb ===");
        reset = 0; en = 1; songSelect = 0; startButton = 0;
        repeat (2) @(posedge clk);
        reset = 1;
        @(posedge clk);
        #1;

        // 1. Check initial state S0
        assert (start === 1'b0 && song === 1'b0)
            else $error("FAIL: Reset should clear start and song");
        assert (songSelLCD[319:160] === "Select a song       ")
            else $error("FAIL: Expected S0 LCD prompt, got %s", songSelLCD[319:160]);

        // 2. Pressing start in S0 must NOT start the game
        press_start();
        #1;
        assert (start === 1'b0)
            else $error("FAIL: Game should not start from S0");

        // 3. Cycle S0 -> S1 -> S2 -> S0 -> S1 -> S2
        press_select(); // -> S1 (Morning Dance)
        #1;
        assert (songSelLCD[159:0] === " Morning Dance      ")
            else $error("FAIL: Expected Morning Dance, got %s", songSelLCD[159:0]);

        press_select(); // -> S2 (Pajama Party)
        #1;
        assert (songSelLCD[159:0] === " Pajama Party       ")
            else $error("FAIL: Expected Pajama Party, got %s", songSelLCD[159:0]);

        press_select(); // -> S0 (Wrap around)
        #1;
        assert (songSelLCD[319:160] === "Select a song       ")
            else $error("FAIL: Expected wrap back to S0");

        press_select(); // -> S1
        press_select(); // -> S2 (Pajama Party)

        // 4. Press start in S2 -> should latch start=1 and song=1
        press_start();
        #1;
        assert (start === 1'b1 && song === 1'b1)
            else $error("FAIL: Expected start=1, song=1 (Pajama Party)");

        // 5. Further songSelect presses after start must not change song
        press_select();
        #1;
        assert (song === 1'b1)
            else $error("FAIL: Song changed after game started");

        $display("=== songFSM_tb PASSED ===");
        $finish;
    end
endmodule