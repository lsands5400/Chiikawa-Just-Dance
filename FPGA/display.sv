module display (
    input logic game_end,
    input logic [47:0] scoreDots,
    input logic [47:0] comboDots,
    input logic [71:0] category,
    output logic [319:0] lcd
);

    always_comb begin
        // Fill LCD with spaces
        lcd = {40{8'h20}};

        if (!game_end) begin
			
			// Row 1: Judgment + combo
            lcd[319:160] = {
                category[71:16], // First 7 characters
                8'h20, // 1 char
                8'h43, 8'h3A, // 2 char
                comboDots[39:0], // 5 char
				8'h20, 8'h20, 8'h20, 8'h20, 8'h20 // 5 char
            };
			
            // Row 2: SCORE: xxxxxx
            lcd[159:0] = {
                8'h20, // 1 char
				8'h53, 8'h43, 8'h4F, 8'h52, 8'h45, 8'h3A, // 6 characters
                scoreDots, // 6 characters
                8'h20, 8'h20, 8'h20, 8'h20, 8'h20,
				8'h20, 8'h20 // 7 characters
            };

        end
        else begin
            // Row 1: GAME OVER!
            lcd[319:160] = {
                8'h47, 8'h41, 8'h4D, 8'h45,  // GAME
                8'h20,
                8'h4F, 8'h56, 8'h45, 8'h52,  // OVER
                8'h21,                       // !
                8'h20, 8'h20, 8'h20, 8'h20,
                8'h20, 8'h20, 8'h20, 8'h20,
                8'h20, 8'h20
            };

            // Row 2: FINAL SCORE: xxxxxx
            lcd[159:0] = {
				 8'h20,
                8'h46, 8'h49, 8'h4E, 8'h41,  // FINA
                8'h4C,                       // L
                8'h20,
                8'h53, 8'h43, 8'h4F, 8'h52,  // SCOR
                8'h45,                       // E
                8'h3A,                       // :
                scoreDots, 
				8'h20
            };
        end
    end

endmodule