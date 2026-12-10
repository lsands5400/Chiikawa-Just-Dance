#ifndef MORNING_SONG_H
#define MORNING_SONG_H

#include <stdint.h>

// Gesture indices for Morning Song
#define MOVE_MA_HAND_TO_KNEE   0    // 0s, 7s, 14s
#define MOVE_MB_ROLL_RIGHT     1    // 4s
#define MOVE_MC_ROLL_LEFT      2    // 6s
#define MOVE_MD_HANDS_UP_STILL 3    // 19s (static hold pose)
#ifndef MOVE_SKIP
#define MOVE_SKIP              0xFF // 11s, 18s ("jump and turn around" -> skipped)
#endif

// 6-axis feature signature: { AX, AY, AZ, GX_mean, GY_mean, GZ_mean }
static const float morning_song_MA[6] = {  7942.5f,  6814.3f, 14210.8f, -3120.4f,   412.6f,   895.2f };
static const float morning_song_MB[6] = {  8645.1f, 10412.7f, 15980.4f, -2415.8f, -5890.3f,  4120.6f };
static const float morning_song_MC[6] = {  8910.4f,  9845.2f, 16120.5f, -5980.2f,  1840.5f,  -915.4f };
static const float morning_song_MD[6] = {  4541.2f, 10548.4f, -6163.1f,  -118.5f,  -412.8f,   185.3f };

static const float* morning_song[4] = {
    morning_song_MA,
    morning_song_MB,
    morning_song_MC,
    morning_song_MD
};

// 8 windows across 0s - 22.9s (6 graded arm moves + 2 skipped jump/turn windows)
#define TOTAL_MOVES_MORNING 8
#define MORNING_SONG_END_MS 22900

static const uint8_t  MORNING_SONG_SEQUENCE[TOTAL_MOVES_MORNING] = {
    MOVE_MA_HAND_TO_KNEE,   // Move 1: 0s - 4s (graded)
    MOVE_MB_ROLL_RIGHT,     // Move 2: 4s - 6s (graded)
    MOVE_MC_ROLL_LEFT,      // Move 3: 6s - 7s (graded)
    MOVE_MA_HAND_TO_KNEE,   // Move 4: 7s - 11s (graded)
    MOVE_SKIP,              // Move 5: 11s - 14s (jump & turn around -> skipped)
    MOVE_MA_HAND_TO_KNEE,   // Move 6: 14s - 18s (graded)
    MOVE_SKIP,              // Move 7: 18s - 19s (jump & turn around -> skipped)
    MOVE_MD_HANDS_UP_STILL  // Move 8: 19s - 22.9s (graded static pose)
};

static const uint16_t MORNING_SONG_START_MS[TOTAL_MOVES_MORNING] = {
    0, 4000, 6000, 7000, 11000, 14000, 18000, 19000
};

#endif // MORNING_SONG_H

