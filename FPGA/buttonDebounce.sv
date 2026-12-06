// 2-FF Synchronizer + Glitch/Bounce Filter for Active-Low Buttons
module buttonDebounce #(
    parameter integer DEBOUNCE_CYCLES = 240_000 // 20 ms at 12 MHz
)(
    input  logic clk,
    input  logic reset_n,
    input  logic btn_n,    // Active-low raw pin
    output logic btn_out   // Active-high clean debounced output
);
    logic sync_0, sync_1;
    logic [19:0] count;

    always_ff @(posedge clk or negedge reset_n) begin
        if (!reset_n) begin
            sync_0  <= 1'b0;
            sync_1  <= 1'b0;
            btn_out <= 1'b0;
            count   <= 20'd0;
        end
        else begin
            // Invert active-low button and pass through 2-stage synchronizer
            sync_0 <= ~btn_n;
            sync_1 <= sync_0;

            if (sync_1 == btn_out) begin
                count <= 20'd0;
            end
            else if (count >= DEBOUNCE_CYCLES - 1) begin
                btn_out <= sync_1;
                count   <= 20'd0;
            end
            else begin
                count <= count + 20'd1;
            end
        end
    end
endmodule