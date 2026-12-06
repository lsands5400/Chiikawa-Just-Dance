// Lindsey Sands
// lsands@g.hmc.edu
// 11-15-2026
// This is the song selection FSM.

module songFSM (
    input  logic         clk,
    input  logic         reset,       // Active-low reset (matches lcdOutput)
    input  logic         en,
    input  logic         songSelect,
    input  logic         startButton,

    output logic [319:0] songSelLCD,
    output logic         start,
    output logic         song
);

    typedef enum logic [1:0] {
        S0, // Prompt: Select a song
        S1, // Song 0: Morning Dance
        S2  // Song 1: Pajama Party
    } statetype;

    statetype state, nextstate;

    logic startButtonPrev, songSelectPrev;
    logic startPulse, songSelectPulse;
    logic gameStarted;
    logic selectedSong;

    // Rising-edge detection for both buttons
    always_ff @(posedge clk or negedge reset) begin
        if (!reset) begin
            startButtonPrev <= 1'b0;
            songSelectPrev  <= 1'b0;
        end
        else begin
            startButtonPrev <= startButton;
            songSelectPrev  <= songSelect;
        end
    end

    assign startPulse      = startButton && !startButtonPrev;
    assign songSelectPulse = songSelect  && !songSelectPrev;

    // State register & latched game start / song choice
    always_ff @(posedge clk or negedge reset) begin
        if (!reset) begin
            state        <= S0;
            gameStarted  <= 1'b0;
            selectedSong <= 1'b0;
        end
        else if (en) begin
            state <= nextstate;

            if ((state == S1 || state == S2) && startPulse) begin
                gameStarted  <= 1'b1;
                selectedSong <= (state == S2); // 0 = Morning Dance, 1 = Pajama Party
            end
        end
    end

    assign start = gameStarted;
    assign song  = selectedSong;

    // Next-state logic (advances once per songSelect button press)
    always_comb begin
        nextstate = state;

        if (!gameStarted) begin
            case (state)
                S0: begin
                    if (songSelectPulse)
                        nextstate = S1;
                end

                S1: begin
                    if (songSelectPulse && !startPulse)
                        nextstate = S2;
                end

                S2: begin
                    if (songSelectPulse && !startPulse)
                        nextstate = S0; 
                end

                default: nextstate = S0;
            endcase
        end
    end

    // LCD text output logic (each row is exactly 20 characters = 160 bits)
    always_comb begin
        songSelLCD = {40{8'h20}}; // Default all 40 characters to spaces

        case (state)
            S0: begin
                songSelLCD[319:160] = "Select a song       ";
                songSelLCD[159:0]   = " Press select       ";
            end

            S1: begin
                songSelLCD[319:160] = "Selected Song:      ";
                songSelLCD[159:0]   = " Morning Dance      ";
            end

            S2: begin
                songSelLCD[319:160] = "Selected Song:      ";
                songSelLCD[159:0]   = " Pajama Party       ";
            end

            default: begin
                songSelLCD = {40{8'h20}};
            end
        endcase
    end

endmodule