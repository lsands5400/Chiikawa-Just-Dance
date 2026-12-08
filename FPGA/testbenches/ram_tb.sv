`timescale 1ns/1ps

module ram_tb;
    localparam ADDR_W = 1;
    localparam DATA_W = 17;

    logic [ADDR_W-1:0] addr;
    logic [DATA_W-1:0] din;
    logic              write_en;
    logic              clk;
    logic [DATA_W-1:0] dout;

    ram #(
        .addr_width(ADDR_W),
        .data_width(DATA_W)
    ) dut (
        .din(din),
        .addr(addr),
        .write_en(write_en),
        .clk(clk),
        .dout(dout)
    );

    initial clk = 0;
    always #5 clk = ~clk;

    initial begin
        $display("=== Starting ram_tb ===");
        addr = 0; din = 0; write_en = 0;
        @(posedge clk);

        // 1. Write 17'd1250 to addr 0 (score)
        addr <= 1'b0;
        din  <= 17'd1250;
        write_en <= 1'b1;
        @(posedge clk);

        // 2. Write 17'd7 to addr 1 (combo)
        addr <= 1'b1;
        din  <= 17'd7;
        write_en <= 1'b1;
        @(posedge clk);

        // 3. Disable write, read back addr 0
        write_en <= 1'b0;
        addr <= 1'b0;
        @(posedge clk); // Clock in addr 0
        #1;
        assert (dout === 17'd1250)
            else $error("FAIL: addr 0 expected 1250, got %0d", dout);

        // 4. Read back addr 1
        addr <= 1'b1;
        @(posedge clk);
        #1;
        assert (dout === 17'd7)
            else $error("FAIL: addr 1 expected 7, got %0d", dout);

        // 5. Verify write_en=0 prevents overwriting addr 1
        din <= 17'd9999;
        @(posedge clk);
        #1;
        assert (dout === 17'd7)
            else $error("FAIL: addr 1 overwritten when write_en=0, got %0d", dout);

        $display("=== ram_tb PASSED ===");
        $finish;
    end
endmodule