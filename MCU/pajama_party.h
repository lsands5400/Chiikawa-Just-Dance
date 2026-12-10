#ifndef PAJAMA_PARTY_H
#define PAJAMA_PARTY_H

#include <stdint.h>

// 5 simplified gesture classes matching your Pajama Party legend
#define MOVE_PA_HAND_TO_FACE    0    // 1s-3s, 6s-7s, 11s-11.5s, 13s-17s
#define MOVE_PB_HAND_TO_WAIST   1    // 3s-4s, 8s-9s, 11.5s-12s
#define MOVE_PC_KEEP_AT_FACE    2    // 7s-8s (static hold pose)
#define MOVE_PD_WAVE_AT_FACE    3    // 9s-10s, 12s-13s
#define MOVE_PE_BOUNCE_WAIST    4    // 10s-11s
#ifndef MOVE_SKIP
#define MOVE_SKIP               0xFF // 0s-1s lead-in & 4s-6s ("jump and turn around" -> skipped)
#endif

// =========================================================================
// 6-axis feature signature: { AX, AY, AZ, GX_mean, GY_mean, GZ_mean }
// =========================================================================
static const float pajama_party_PA[6] = {  8000.0f,  7500.0f, 14500.0f, -2500.0f,  1500.0f,  1000.0f };
static const float pajama_party_PB[6] = {  6500.0f,  6000.0f, 15500.0f,  2000.0f, -1500.0f,  -800.0f };
static const float pajama_party_PC[6] = {  4500.0f, 10500.0f, -6100.0f,  -100.0f,  -400.0f,   180.0f };
static const float pajama_party_PD[6] = {  8500.0f,  9500.0f, 15000.0f, -3500.0f,  2200.0f, -1800.0f };
static const float pajama_party_PE[6] = {  7500.0f,  7000.0f, 15000.0f, -1500.0f,   500.0f,   600.0f };

static const float* pajama_party[5] = {
    pajama_party_PA,
    pajama_party_PB,
    pajama_party_PC,
    pajama_party_PD,
    pajama_party_PE
};

// 13 windows across 0s - 17s (11 graded arm moves + 2 skipped windows)
#define TOTAL_MOVES_PAJAMA  13
#define PAJAMA_PARTY_END_MS 17000

static const uint8_t  PAJAMA_PARTY_SEQUENCE[TOTAL_MOVES_PAJAMA] = {
    MOVE_SKIP,              // Lead-in: 0s - 1s
    MOVE_PA_HAND_TO_FACE,   // Moves 1-2: 1s - 3s (bring hand to face)
    MOVE_PB_HAND_TO_WAIST,  // Move 3:    3s - 4s (bring hand to waist)
    MOVE_SKIP,              // Moves 4-5: 4s - 6s (jump & turn around -> skipped)
    MOVE_PA_HAND_TO_FACE,   // Move 6:    6s - 7s (bring hand to face)
    MOVE_PC_KEEP_AT_FACE,   // Move 7:    7s - 8s (keep hand at face -> static hold)
    MOVE_PB_HAND_TO_WAIST,  // Move 8:    8s - 9s (bring hand to waist)
    MOVE_PD_WAVE_AT_FACE,   // Move 9:    9s - 10s (wave hands around face)
    MOVE_PE_BOUNCE_WAIST,   // Move 10:   10s - 11s (bounce hands around waist)
    MOVE_PA_HAND_TO_FACE,   // Move 11:   11s - 11.5s (bring hand to face)
    MOVE_PB_HAND_TO_WAIST,  // Move 12:   11.5s - 12s (bring hand to waist)
    MOVE_PD_WAVE_AT_FACE,   // Move 13:   12s - 13s (wave hands around face)
    MOVE_PA_HAND_TO_FACE    // Move 14:   13s - 17s (bring hand to face)
};

static const uint16_t PAJAMA_PARTY_START_MS[TOTAL_MOVES_PAJAMA] = {
    0, 1000, 3000, 4000, 6000, 7000, 8000, 9000, 10000, 11000, 11500, 12000, 13000
};

#endif // PAJAMA_PARTY_H
