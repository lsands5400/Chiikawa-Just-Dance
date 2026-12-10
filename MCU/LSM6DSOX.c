// LSM6DSOX I2C Connections and Dance Move Logger (accel and orientation)
// Purpose: to verify I2C IMU readings 

#include <stdio.h>
#include <stdint.h>
#include <stm32l432xx.h>

#include "STM32L432KC.h"
#include "STM32L432KC_GPIO.h"
#include "STM32L432KC_RCC.h"
#include "STM32L432KC_I2C.h"

// Pin Definitions
#define START_BTN  PA7

// Recording Settings
#define SAMPLE_RATE_HZ   10    // 50 samples per second (20 ms per sample)
#define RECORD_SECONDS   17    // NOTE: Modify this line with duration of dance video collecting baseline data for
#define NUM_SAMPLES      (SAMPLE_RATE_HZ * RECORD_SECONDS) // 500 samples per trial
#define SAMPLE_PERIOD_MS (1000 / SAMPLE_RATE_HZ)           // 20 ms

// LSM6DSOX Registers
#define LSM6DSOX_WHO_AM_I    0x0F
#define LSM6DSOX_CTRL1_XL    0x10
#define LSM6DSOX_CTRL2_G     0x11
#define LSM6DSOX_CTRL3_C     0x12
#define LSM6DSOX_OUTX_L_G    0x22

#define AF4   4
#define HIGH  1
#define LOW   0

// Global millisecond counter driven by SysTick interrupt
volatile uint32_t msTicks = 0;

// RAM buffer to store samples at exact intervals without printf latency (500 * 12B = 6 KB)
int16_t sampleBuf[NUM_SAMPLES][6];

void SysTick_Handler(void) {
  msTicks++;
}

void initSysTick(void) {
  SystemCoreClockUpdate(); // Reads actual SYSCLK frequency (4 MHz default or 80 MHz PLL)
  SysTick_Config(SystemCoreClock / 1000); // Trigger interrupt every 1 ms
}

void delay_ms(uint32_t ms) {
  uint32_t start = msTicks;
  while ((msTicks - start) < ms);
}

void printInt(int32_t val) {
  char buf[12];
  int i = 0;

  if (val == 0) {
    printf("0");
    return;
  }
  if (val < 0) {
    printf("-");
    if (val == -2147483648) {
      printf("2147483648");
      return;
    }
    val = -val;
  }
  while (val > 0) {
    buf[i++] = '0' + (val % 10);
    val /= 10;
  }
  while (i > 0) {
    char c[2] = {buf[--i], '\0'};
    printf(c);
  }
}

void initIMU(void) {
  // Enable BDU (Block Data Update) and IF_INC (Auto-Increment)
  uint8_t ctrl3[2] = {LSM6DSOX_CTRL3_C, 0x44};
  i2cSend(ctrl3, 2, 1);

  // Accelerometer: 104 Hz ODR, +/- 2g full scale (0x40)
  uint8_t ctrl1[2] = {LSM6DSOX_CTRL1_XL, 0x40};
  i2cSend(ctrl1, 2, 1);

  // Gyroscope: 104 Hz ODR, 250 dps full scale (0x40)
  uint8_t ctrl2[2] = {LSM6DSOX_CTRL2_G, 0x40};
  i2cSend(ctrl2, 2, 1);
}

int main(void) {
  // 1. Enable GPIO clocks & initialize 1 ms hardware SysTick timer
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN);
  initSysTick();

  // 2. Configure LSM6DSOX I2C pins
  pinMode(I2C_CS, GPIO_OUTPUT);
  pinMode(I2C_SA0, GPIO_OUTPUT);
  digitalWrite(I2C_CS, HIGH);
  digitalWrite(I2C_SA0, LOW);

  pinMode(I2C_SCL, GPIO_ALT);
  pinMode(I2C_SDA, GPIO_ALT);
  setAltFunc(I2C_SCL, AF4);
  setAltFunc(I2C_SDA, AF4);

  // 3. Configure Active-Low Start Button (PA7) with internal pull-up
  pinMode(START_BTN, GPIO_INPUT);
  GPIOA->PUPDR &= ~(0b11 << (7 * 2));
  GPIOA->PUPDR |=  (0b01 << (7 * 2)); // 01 = Pull-up enabled on PA7

  // 4. Initialize I2C and IMU
  initI2C();
  i2cMasterMode();

  uint8_t reg = LSM6DSOX_WHO_AM_I;
  uint8_t who_am_i = 0;
  i2cSend(&reg, 1, 0);
  i2cReceive(&who_am_i, 1);

  if (who_am_i != 0x6C) {
    printf("ERROR: IMU not detected!\n");
    while (1);
  }

  initIMU();
  delay_ms(50);

  printf("\n=== LSM6DSOX Dance Move Logger ===\n");
  printf("Trial,Sample,Time_ms,AX,AY,AZ,GX,GY,GZ\n");

  uint8_t startReg = LSM6DSOX_OUTX_L_G;
  uint8_t buf[12];
  int32_t trial = 4; // NOTE: Modify this line for each trial run 

  while (1) {
    // Wait for active-low button press on PA7
    while (digitalRead(START_BTN));
    delay_ms(50); // Debounce
    while (digitalRead(START_BTN));

    printf("Get ready...\n");
    delay_ms(1000);
    printf("RECORDING (10s)...\n");

    // Capture samples at exact 20 ms intervals into RAM
    uint32_t nextSampleTime = msTicks;
    for (int32_t s = 0; s < NUM_SAMPLES; s++) {
      while ((int32_t)(msTicks - nextSampleTime) < 0); // Wait until exact 20 ms tick
      nextSampleTime += SAMPLE_PERIOD_MS;

      i2cSend(&startReg, 1, 0);
      i2cReceive(buf, 12);

      sampleBuf[s][0] = (int16_t)((buf[7]  << 8) | buf[6]);  // AX
      sampleBuf[s][1] = (int16_t)((buf[9]  << 8) | buf[8]);  // AY
      sampleBuf[s][2] = (int16_t)((buf[11] << 8) | buf[10]); // AZ
      sampleBuf[s][3] = (int16_t)((buf[1]  << 8) | buf[0]);  // GX
      sampleBuf[s][4] = (int16_t)((buf[3]  << 8) | buf[2]);  // GY
      sampleBuf[s][5] = (int16_t)((buf[5]  << 8) | buf[4]);  // GZ
    }

    printf("DONE! Printing CSV...\n");

    // Dump buffered samples to terminal after capture completes
    for (int32_t s = 0; s < NUM_SAMPLES; s++) {
      printInt(trial); printf(",");
      printInt(s); printf(",");
      printInt(s * SAMPLE_PERIOD_MS); printf(",");
      printInt(sampleBuf[s][0]); printf(",");
      printInt(sampleBuf[s][1]); printf(",");
      printInt(sampleBuf[s][2]); printf(",");
      printInt(sampleBuf[s][3]); printf(",");
      printInt(sampleBuf[s][4]); printf(",");
      printInt(sampleBuf[s][5]); printf("\n");
    }

    // Wait for button release back to HIGH before arming next trial
    while (!digitalRead(START_BTN));
    delay_ms(200);
    trial++;
  }
}