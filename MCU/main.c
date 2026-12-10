#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <stm32l432xx.h>

#include "STM32L432KC.h"
#include "STM32L432KC_GPIO.h"
#include "STM32L432KC_RCC.h"
#include "STM32L432KC_I2C.h"
#include "STM32L432KC_SPI.h"
#include "categories.h"
#include "morning_song.h"
#include "pajama_party.h"

#define TEST_MODE_ALL_PERFECT   0 // Set to '0' for testing all misses and in-between (compare live movement to baseline data) cases; set to '1' for testing all-perfect case (for FPGA/SPI testing)

////////////////////////////////////////////////
// Constants
////////////////////////////////////////////////

#define SONG                    PB0
#define START                   PB7
#define SPI_READY               PB1
#define GAME_OVER               PB6
#define FRAME_ERROR             PA12

#define SAMPLE_RATE_HZ          10
#define SAMPLE_PERIOD_MS        (1000 / SAMPLE_RATE_HZ)

// LSM6DSOX IM I2C registers 
#define LSM6DSOX_WHO_AM_I       0x0F
#define LSM6DSOX_CTRL1_XL       0x10
#define LSM6DSOX_CTRL2_G        0x11
#define LSM6DSOX_CTRL3_C        0x12
#define LSM6DSOX_OUTX_L_G       0x22

// Reseting sensor offsets and stationary thresholds to reject idle players
#define GYRO_BIAS_X             -63.15f
#define GYRO_BIAS_Y             -61.44f
#define GYRO_BIAS_Z              15.52f
#define GYRO_STATIONARY_THRESH  45.0f
#define ACCEL_1G_BASELINE       16565.0f
#define ACCEL_STATIONARY_TOL    450.0f

#define AF4                     4 // Alternate function 4 for I2C1 pins 
#define HIGH                    1
#define LOW                     0

////////////////////////////////////////////////
// Data Structure & 1 ms SysTick Timer
////////////////////////////////////////////////

// Bundles the gesture interpretation of songs so the loop runs identically for each song
typedef struct {
  const char*         name;
  const float* const* features;
  const uint8_t*      sequence;
  const uint16_t*     start_ms;
  uint8_t             total_moves;
  uint32_t            end_ms;
  uint8_t             static_move_id;
} SongConfig_t;

volatile uint32_t msTicks = 0;

void SysTick_Handler(void) { msTicks++; } // incremement global ms counter every 1 ms via SysTick hardware interrupt

void initSysTick(void) {
  SystemCoreClockUpdate();
  SysTick_Config(SystemCoreClock / 1000);
}

void delay_ms(uint32_t ms) {
  uint32_t start = msTicks;
  while ((msTicks - start) < ms);
}

////////////////////////////////////////////////
// Helper Functions (Print, IMU, Init, Motion Readings, SPI)
////////////////////////////////////////////////

// Lightweight integer printer to avoid heavy printf("%d") stack usage
void printInt(int32_t val) {
  char buf[12];
  int i = 0;
  if (val == 0) { printf("0"); return; }
  if (val < 0) {
    printf("-");
    if (val == -2147483648) { printf("2147483648"); return; }
    val = -val;
  }
  while (val > 0) { buf[i++] = '0' + (val % 10); val /= 10; }
  while (i > 0) { char c[2] = {buf[--i], '\0'}; printf(c); }
}

// Enables block data update, register auto-increment, and 104 Hz sampling on LSM6DSOX
void initIMU(void) {
  uint8_t ctrl3[2] = {LSM6DSOX_CTRL3_C, 0x44};
  i2cSend(ctrl3, 2, 1);
  uint8_t ctrl1[2] = {LSM6DSOX_CTRL1_XL, 0x40};
  i2cSend(ctrl1, 2, 1);
  uint8_t ctrl2[2] = {LSM6DSOX_CTRL2_G, 0x40};
  i2cSend(ctrl2, 2, 1);
}

// Computes 6D cosine similarity (-1.0 to 1.0) between live motion and reference
float cosineSim6D(const float a[6], const float b[6]) {
  float dot = 0.0f, normA = 0.0f, normB = 0.0f;
  for (int k = 0; k < 6; k++) {
    dot += a[k] * b[k];
    normA += a[k] * a[k];
    normB += b[k] * b[k];
  }
  if (normA < 1.0f || normB < 1.0f) return 0.0f;
  return dot / (sqrtf(normA) * sqrtf(normB));
}

// Send a 9-byte category packet (e.g. "PERFECT") over SPI once FPGA asserts SPI_READY
void sendCategory(const char* grade_str) {
  while (!digitalRead(SPI_READY));
  digitalWrite(SPI_CE, 0);
  for (volatile int d = 0; d < 20; d++);
  for (int j = 0; j < 9; j++) {
    spiSendReceive(grade_str[j]);
    if (digitalRead(FRAME_ERROR) == 1) printf("Frame error detected!\n");
  }
  while (SPI1->SR & SPI_SR_BSY);
  for (volatile int d = 0; d < 20; d++);
  digitalWrite(SPI_CE, 1);
}

////////////////////////////////////////////////
// Main (Game Loop)
////////////////////////////////////////////////
int main(void) {

  // Enable single-cycle float and sqrtf() math 
  SCB->CPACR |= ((3UL << 20) | (3UL << 22));
  __DSB(); __ISB();

  // Enable GPIO clocks for Ports A-C 
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN);

  // Set IMU to I2C mode (CS high) with slave address 0x6A (SA0 low)
  pinMode(I2C_CS, GPIO_OUTPUT);
  pinMode(I2C_SA0, GPIO_OUTPUT);
  digitalWrite(I2C_CS, HIGH);
  digitalWrite(I2C_SA0, LOW);

  // Configure I2C1 alternate function pins
  pinMode(I2C_SCL, GPIO_ALT);
  pinMode(I2C_SDA, GPIO_ALT);
  setAltFunc(I2C_SCL, AF4);
  setAltFunc(I2C_SDA, AF4);

  // Configure FPGA control pins and set SPI_CE idle high
  pinMode(SPI_READY, GPIO_INPUT);
  pinMode(GAME_OVER, GPIO_OUTPUT);
  pinMode(FRAME_ERROR, GPIO_INPUT);
  pinMode(START, GPIO_INPUT);
  pinMode(SONG, GPIO_INPUT);
  pinMode(SPI_CE, GPIO_OUTPUT);
  digitalWrite(GAME_OVER, LOW);
  digitalWrite(SPI_CE, HIGH);

  // Enable internal pull-down resistors on START (PB7) and SONG (PB0) so floating pins never false-trigger
  GPIOB->PUPDR &= ~((3UL << (7 * 2)) | (3UL << (0 * 2)));
  GPIOB->PUPDR |=  ((2UL << (7 * 2)) | (2UL << (0 * 2)));

  // Initialize I2C, 1 ms SysTick, and SPI master
  initI2C();
  initSysTick();
  i2cMasterMode();
  initSPI(1, 0, 0);

  // I2C Connection: Confirm LSM6DSOX responds with WHO_AM_I = 0x6C before starting
  uint8_t reg = LSM6DSOX_WHO_AM_I, who_am_i = 0;
  i2cSend(&reg, 1, 0);
  i2cReceive(&who_am_i, 1);
  if (who_am_i != 0x6C) { printf("ERROR: IMU not detected!\n"); while (1); }
  initIMU();
  delay_ms(50);

  printf("\n=== Just Dance Multi-Song MCU/IMU Ready (10 Hz) ===\n");
  printf("Select song (PB0) and press START button (PB7)...\n");

  uint8_t startReg = LSM6DSOX_OUTX_L_G, buf[12];

  // Continuous loop allowing back-to-back song rounds
  while (1) {
    digitalWrite(GAME_OVER, LOW);

    // Wait for a clean rising-edge button press on START (PB7) with 30 ms debounce
    while (digitalRead(START));   // Ensure START is released first
    delay_ms(30);
    while (!digitalRead(START));  // Block until START button is actually pressed
    delay_ms(30);                 // Debounce rising edge
    if (!digitalRead(START)) continue; // Ignore brief noise glitches

    printf("Game starting!\n");

    // Select song configuration based on PB0 level (1 = Pajama Party, 0 = Morning Song)
    int songChoice = digitalRead(SONG);
    SongConfig_t activeSong = songChoice
      ? (SongConfig_t){"Pajama Party", pajama_party, PAJAMA_PARTY_SEQUENCE, PAJAMA_PARTY_START_MS, TOTAL_MOVES_PAJAMA, PAJAMA_PARTY_END_MS, MOVE_PC_KEEP_AT_FACE}
      : (SongConfig_t){"Morning Song", morning_song, MORNING_SONG_SEQUENCE, MORNING_SONG_START_MS, TOTAL_MOVES_MORNING, MORNING_SONG_END_MS, MOVE_MD_HANDS_UP_STILL};

    printf("Song selected: "); printf(activeSong.name); printf("\n");

    //int32_t totalScore = 0, combo = 0;
    uint32_t nextSampleTime = msTicks;

    // Iterate through every choreography window in the active song
    for (uint8_t moveIdx = 0; moveIdx < activeSong.total_moves; moveIdx++) {
      uint8_t targetGesture = activeSong.sequence[moveIdx];
      uint32_t startMs = activeSong.start_ms[moveIdx];
      uint32_t endMs = (moveIdx + 1 < activeSong.total_moves) ? activeSong.start_ms[moveIdx + 1] : activeSong.end_ms;
      uint32_t targetSamples = (endMs - startMs) / SAMPLE_PERIOD_MS;

      // Skip non-graded windows (lead-ins/jumps) while preserving 100 ms sample alignment
      if (targetGesture == MOVE_SKIP) {
        for (uint32_t s = 0; s < targetSamples; s++) {
          while ((int32_t)(msTicks - nextSampleTime) < 0);
          nextSampleTime += SAMPLE_PERIOD_MS;
        }
        printf("Window "); printInt(moveIdx + 1); printf(" (t="); printInt(startMs); printf(" ms) | Skipped\n");
        continue;
      }

      const float* refFeature = activeSong.features[targetGesture];
      bool isStaticHold = (targetGesture == activeSong.static_move_id);
      uint32_t stationaryCount = 0, firstActiveSample = 0;
      bool sawActiveMotion = false;
      double sumAx = 0.0, sumAy = 0.0, sumAz = 0.0, sumGx = 0.0, sumGy = 0.0, sumGz = 0.0;

      // Sample IMU every 100 ms across the window
      for (uint32_t s = 0; s < targetSamples; s++) {
        while ((int32_t)(msTicks - nextSampleTime) < 0);
        nextSampleTime += SAMPLE_PERIOD_MS;

        // Burst-read 12 bytes (GX, GY, GZ, AX, AY, AZ) from IMU
        i2cSend(&startReg, 1, 0);
        i2cReceive(buf, 12);

        int16_t gx_raw = (int16_t)((buf[1] << 8) | buf[0]);
        int16_t gy_raw = (int16_t)((buf[3] << 8) | buf[2]);
        int16_t gz_raw = (int16_t)((buf[5] << 8) | buf[4]);
        int16_t ax_raw = (int16_t)((buf[7] << 8) | buf[6]);
        int16_t ay_raw = (int16_t)((buf[9] << 8) | buf[8]);
        int16_t az_raw = (int16_t)((buf[11] << 8) | buf[10]);

        float gx = (float)gx_raw - GYRO_BIAS_X;
        float gy = (float)gy_raw - GYRO_BIAS_Y;
        float gz = (float)gz_raw - GYRO_BIAS_Z;
        float ax = (float)ax_raw, ay = (float)ay_raw, az = (float)az_raw;

        // Track stationary samples and detect movement onset delay
        float gyroMag = sqrtf(gx*gx + gy*gy + gz*gz);
        float accelMag = sqrtf(ax*ax + ay*ay + az*az);

        if ((gyroMag < GYRO_STATIONARY_THRESH) && (fabsf(accelMag - ACCEL_1G_BASELINE) < ACCEL_STATIONARY_TOL)) {
          stationaryCount++;
        } else if (!sawActiveMotion) {
          sawActiveMotion = true;
          firstActiveSample = s;
        }

        // Accumulate signed accel for static hold poses, or squared accel for dynamic RMS
        if (isStaticHold) { sumAx += ax; sumAy += ay; sumAz += az; }
        else { sumAx += (double)ax * ax; sumAy += (double)ay * ay; sumAz += (double)az * az; }
        sumGx += gx; sumGy += gy; sumGz += gz;
      }

      // Compute 6D feature vector: [AX, AY, AZ, GX_mean, GY_mean, GZ_mean]
      float liveFeature[6];
      if (isStaticHold) {
        liveFeature[0] = (float)(sumAx / targetSamples);
        liveFeature[1] = (float)(sumAy / targetSamples);
        liveFeature[2] = (float)(sumAz / targetSamples);
      } else {
        liveFeature[0] = sqrtf((float)(sumAx / targetSamples));
        liveFeature[1] = sqrtf((float)(sumAy / targetSamples));
        liveFeature[2] = sqrtf((float)(sumAz / targetSamples));
      }
      liveFeature[3] = (float)(sumGx / targetSamples);
      liveFeature[4] = (float)(sumGy / targetSamples);
      liveFeature[5] = (float)(sumGz / targetSamples);

      // For the all-perfect test case
#if TEST_MODE_ALL_PERFECT
      for (int k = 0; k < 6; k++) liveFeature[k] = refFeature[k];
      stationaryCount = 0; firstActiveSample = 0;
#endif

      // Grade move by cosine similarity, reaction onset delay, and idle check
      float sim = cosineSim6D(liveFeature, refFeature);
      int32_t simPct = (int32_t)(sim * 100.0f);
      uint32_t onsetDelayMs = firstActiveSample * SAMPLE_PERIOD_MS;
      int gradeIdx = 3;

      bool mostlyStationary = (stationaryCount >= (targetSamples * 85 / 100));

      //if (!isStaticHold && mostlyStationary) { gradeIdx = 3; }
      //else if (sim >= 0.85f && onsetDelayMs <= 400) { gradeIdx = 0; totalScore += 100; combo++; } // Perfect
      //else if (sim >= 0.72f && onsetDelayMs <= 800) { gradeIdx = 1; totalScore += 70; combo++; } // Good 
      //else if (sim >= 0.55f) { gradeIdx = 2; totalScore += 40; combo++; } // Ok
      //else { gradeIdx = 3; } // Miss 

      //if (gradeIdx == 3) combo = 0; // Reset combo streak on MISS

      if (!isStaticHold && mostlyStationary) { gradeIdx = 3; }
      else if (sim >= 0.85f && onsetDelayMs <= 400) { gradeIdx = 0;} // Perfect
      else if (sim >= 0.72f && onsetDelayMs <= 800) { gradeIdx = 1;} // Good 
      else if (sim >= 0.55f) { gradeIdx = 2;} // Ok
      else { gradeIdx = 3; } // Miss 


      // Send grade string to FPGA over SPI and print telemetry
      const char* resultStr = category[gradeIdx];
      sendCategory(resultStr);

      //printf("Window "); printInt(moveIdx + 1); printf(" (t="); printInt(startMs); printf(" ms) | Grade: '");
      //printf(resultStr); printf("' | Sim%: "); printInt(simPct); printf(" | Onset: "); printInt(onsetDelayMs);
      //printf(" ms | Combo: "); printInt(combo); printf(" | Score: "); printInt(totalScore); printf("\n");

      printf("Window "); printInt(moveIdx + 1); printf(" (t="); printInt(startMs); printf(" ms) | Grade: '");
      printf(resultStr); printf("\n");
    }

    // Assert GAME_OVER high to trigger end-of-song screen on FPGA, then wait for START release
    delay_ms(500);
    digitalWrite(GAME_OVER, HIGH);
    //printf("Song finished! Final Score: "); printInt(totalScore); printf("\n");
    printf("Song finished!"); printf("\n");

    while (digitalRead(START));
    delay_ms(200);
  }
}
