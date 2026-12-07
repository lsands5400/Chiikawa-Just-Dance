// Lindsey Sands
// lsands@g.hmc.edu
// main.c

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stm32l432xx.h>

#include "STM32L432KC.h"
#include "STM32L432KC_GPIO.h"
#include "STM32L432KC_RCC.h"
#include "STM32L432KC_I2C.h"
#include "STM32L432KC_TIM.h"
#include "STM32L432KC_SPI.h"
#include "pajama_party.h"
#include "morning_song.h"

////////////////////////////////////////////////
// Constants
////////////////////////////////////////////////

#define MCK_FREQ 100000
#define SONG PB0 
#define START PB7
#define SPI_READY PB1
#define GAME_OVER PB6
#define FRAME_ERROR PA12
#define AF4 4
#define HIGH 1
#define LOW 0

// LSM6DSOX Registers
#define LSM6DSOX_CTRL1_XL  0x10  // Accelerometer control register
#define LSM6DSOX_CTRL2_G   0x11  // Gyroscope control register
#define LSM6DSOX_OUTX_L_G  0x22  // Start of 12-byte Gyro (6B) + Accel (6B) burst read
#define LSM6DSOX_OUTX_L_A  0x28  // Start of 6-byte Accel (X, Y, Z) burst read

////////////////////////////////////////////////
// Function Prototypes
////////////////////////////////////////////////

void sendCategory(const char* category);
void delay_ms(uint32_t ms);
void initIMU(void);

////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////

void initIMU(void) {
  // Wake up Accelerometer: 104 Hz ODR, +/- 2g full scale (0b01000000 = 0x40)
  uint8_t accelConfig[2] = {LSM6DSOX_CTRL1_XL, 0x40};
  i2cSend(accelConfig, 2, 1);

  // Wake up Gyroscope: 104 Hz ODR, 250 dps full scale (0b01000000 = 0x40)
  uint8_t gyroConfig[2] = {LSM6DSOX_CTRL2_G, 0x40};
  i2cSend(gyroConfig, 2, 1);
}

void sendCategory(const char* category) {
  // 1. Wait until FPGA is ready
  while (!digitalRead(SPI_READY));

  // 2. Pull chip select low and give FPGA 2-FF synchronizer a few cycles to see it
  digitalWrite(SPI_CE, 0);
  for (volatile int d = 0; d < 20; d++);

  // 3. Send all 9 characters
  for (int j = 0; j < 9; j++) {
    spiSendReceive(category[j]);
    if (digitalRead(FRAME_ERROR) == 1) {
      printf("Frame error detected\n");
    }
  }

  // 4. Wait for SPI peripheral shift register to empty, then release CS
  while (SPI1->SR & SPI_SR_BSY);
  for (volatile int d = 0; d < 20; d++);
  digitalWrite(SPI_CE, 1);

  // 5. Hold the move on screen before sending the next move
  delay_ms(2000);
}

void delay_ms(uint32_t ms) {
  for (uint32_t i = 0; i < ms * 800; i++) {
    __NOP();
  }
}

////////////////////////////////////////////////
// Main
////////////////////////////////////////////////
/*
int main(void) { 
  // Enable GPIO clocks
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN);

  // Configure I2C pins (I2C_CS high = I2C mode, I2C_SA0 low = address 0b1101010)
  pinMode(I2C_CS, GPIO_OUTPUT); 
  pinMode(I2C_SA0, GPIO_OUTPUT); // Must be GPIO_OUTPUT, not GPIO_ALT
  pinMode(I2C_SCL, GPIO_ALT); 
  pinMode(I2C_SDA, GPIO_ALT); 
  setAltFunc(I2C_SCL, AF4);
  setAltFunc(I2C_SDA, AF4);
  digitalWrite(I2C_CS, HIGH);
  digitalWrite(I2C_SA0, LOW);

  // Configure Game & SPI control pins
  pinMode(SPI_READY, GPIO_INPUT);
  pinMode(GAME_OVER, GPIO_OUTPUT);
  pinMode(FRAME_ERROR, GPIO_INPUT);
  pinMode(START, GPIO_INPUT);
  pinMode(SONG, GPIO_INPUT);
  pinMode(SPI_CE, GPIO_OUTPUT);
  digitalWrite(GAME_OVER, LOW);
  digitalWrite(SPI_CE, HIGH);

  // Initialize I2C and wake up LSM6DSOX IMU
  initI2C();
  i2cMasterMode(); 
  initIMU();

  // Initialize SPI (CPOL = 0, CPHA = 0; check if your FPGA expects CPHA = 1)
  initSPI(1, 0, 0);

  // Wait for start signal
  while (!digitalRead(START));
  printf("Game starting...\n");

  // Select baseline array and length based on SONG switch
  int songChoice = digitalRead(SONG);
  const int16_t* songBaseline;
  uint32_t baselineLen;

  if (songChoice) {
    printf("Song selected: Pajama Party\n");
    songBaseline = pajama_party;
    baselineLen = sizeof(pajama_party) / sizeof(pajama_party[0]);
  } else {
    printf("Song selected: Morning Song\n");
    songBaseline = morning_song;
    baselineLen = sizeof(morning_song) / sizeof(morning_song[0]);
  }

  uint8_t startReg = LSM6DSOX_OUTX_L_A;
  uint8_t rawData[6]; // X_L, X_H, Y_L, Y_H, Z_L, Z_H
  const char* category;

  for (uint32_t i = 0; i < baselineLen; i++) {
    // Point to accelerometer output registers (no STOP), then read 6 bytes
    i2cSend(&startReg, 1, 0);
    i2cReceive(rawData, 6);

    // Reconstruct signed 16-bit X-axis acceleration (adjust axis/combination as needed)
    int16_t accelX = (int16_t)((rawData[1] << 8) | rawData[0]);

    // Calculate accuracy (1.0 = exact match, scaled against 16g/2g range tolerance)
    float error = fabsf((float)(accelX - songBaseline[i])) / 16384.0f;
    float accuracy = 1.0f - error;

    if (accuracy >= 0.90f) {
      category = "Perfect  ";
    } else if (accuracy >= 0.80f) {
      category = "Good     ";
    } else if (accuracy >= 0.70f) {
      category = "OK       ";
    } else {
      category = "Miss     ";
    }
    
    sendCategory(category);
  }

  // Hold final move on screen briefly before asserting GAME_OVER
  delay_ms(2000);
  digitalWrite(GAME_OVER, HIGH);

  while (1); // Prevent main() from returning
}
*/