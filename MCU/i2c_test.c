// Lindsey Sands
// lsands@g.hmc.edu
// test_i2c_imu.c - Standalone I2C & LSM6DSOX verification script

#include <stdio.h>
#include <stdint.h>
#include <stm32l432xx.h>

#include "STM32L432KC.h"
#include "STM32L432KC_GPIO.h"
#include "STM32L432KC_RCC.h"
#include "STM32L432KC_I2C.h"

// LSM6DSOX Register Addresses
#define LSM6DSOX_WHO_AM_I    0x0F  // Expected return value: 0x6C
#define LSM6DSOX_CTRL1_XL    0x10  // Accelerometer control
#define LSM6DSOX_CTRL2_G     0x11  // Gyroscope control
#define LSM6DSOX_CTRL3_C     0x12  // Control register 3 (BDU, IF_INC)
#define LSM6DSOX_OUTX_L_G    0x22  // Start of 12-byte Gyro + Accel burst read

#define AF4   4
#define HIGH  1
#define LOW   0

void delay_ms(uint32_t ms) {
  for (uint32_t i = 0; i < ms * 800; i++) {
    __NOP();
  }
}

int main(void) {
  // 1. Enable GPIO clocks
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN);

  // 2. Configure LSM6DSOX mode & address pins
  // CS = HIGH selects I2C mode; SA0 = LOW sets 7-bit address to 0b1101010 (0x6A)
  pinMode(I2C_CS, GPIO_OUTPUT);
  pinMode(I2C_SA0, GPIO_OUTPUT);
  digitalWrite(I2C_CS, HIGH);
  digitalWrite(I2C_SA0, LOW);

  // Configure I2C SCL and SDA pins
  pinMode(I2C_SCL, GPIO_ALT);
  pinMode(I2C_SDA, GPIO_ALT);
  setAltFunc(I2C_SCL, AF4);
  setAltFunc(I2C_SDA, AF4);

  // 3. Initialize I2C peripheral in Master mode
  initI2C();
  i2cMasterMode();

  printf("\n--- LSM6DSOX I2C Test Starting ---\n");

  // 4. Verify connection by reading WHO_AM_I (0x0F)
  uint8_t reg = LSM6DSOX_WHO_AM_I;
  uint8_t who_am_i = 0;
  i2cSend(&reg, 1, 0);          // Send register address without STOP
  i2cReceive(&who_am_i, 1);     // Repeated START and read 1 byte

  printf("WHO_AM_I = 0x%02X (Expected: 0x6C)\n", who_am_i);
  if (who_am_i != 0x6C) {
    printf("ERROR: IMU not detected! Check wiring, pull-ups, and SA0/CS pins.\n");
    while (1);
  }

  // 5. Configure LSM6DSOX registers
  // Enable Block Data Update (BDU = 1) and Auto-Increment (IF_INC = 1) -> 0x44
  uint8_t ctrl3[2] = {LSM6DSOX_CTRL3_C, 0x44};
  i2cSend(ctrl3, 2, 1);

  // Wake up Accelerometer: 104 Hz ODR, +/- 2g full scale (0x40)
  uint8_t ctrl1[2] = {LSM6DSOX_CTRL1_XL, 0x40};
  i2cSend(ctrl1, 2, 1);

  // Wake up Gyroscope: 104 Hz ODR, 250 dps full scale (0x40)
  uint8_t ctrl2[2] = {LSM6DSOX_CTRL2_G, 0x40};
  i2cSend(ctrl2, 2, 1);

  delay_ms(50); // Allow first sensor samples to settle
  printf("IMU Initialized. Streaming raw 16-bit values...\n\n");

  // 6. Continuously burst-read 12 bytes (Gyro X/Y/Z + Accel X/Y/Z)
  uint8_t startReg = LSM6DSOX_OUTX_L_G;
  uint8_t buf[12];

  while (1) {
    i2cSend(&startReg, 1, 0);   // Point to 0x22 (OUTX_L_G) with Repeated START
    i2cReceive(buf, 12);        // Read 12 consecutive bytes (0x22 through 0x2D)

    // Combine low and high bytes into signed 16-bit integers
    int16_t gx = (int16_t)((buf[1]  << 8) | buf[0]);
    int16_t gy = (int16_t)((buf[3]  << 8) | buf[2]);
    int16_t gz = (int16_t)((buf[5]  << 8) | buf[4]);

    int16_t ax = (int16_t)((buf[7]  << 8) | buf[6]);
    int16_t ay = (int16_t)((buf[9]  << 8) | buf[8]);
    int16_t az = (int16_t)((buf[11] << 8) | buf[10]);

    printf("Accel [X, Y, Z]: %6d, %6d, %6d  |  Gyro [X, Y, Z]: %6d, %6d, %6d\n",
           ax, ay, az, gx, gy, gz);

    delay_ms(200); // Print ~5 times per second
  }
}