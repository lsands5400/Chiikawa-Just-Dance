// Lindsey Sands
// lsands@g.hmc.edu
// STM32L432KC_I2C.c
// Source code for I2C functions

#include <stdint.h>
#include "STM32L432KC.h"
#include "STM32L432KC_GPIO.h"
#include "STM32L432KC_RCC.h"
#include "STM32L432KC_I2C.h"

#define LSM6DSOX_ADDR 0b1101010 // SA0 connected to GND (0x6A)

void setI2CCLK(void) {
  // Set I2C1 clock source to HSI16 (16 MHz) in RCC_CCIPR
  // Bits [13:12] I2C1SEL: 00 = PCLK, 01 = SYSCLK, 10 = HSI16
  RCC->CR |= RCC_CR_HSION;
  while (!(RCC->CR & RCC_CR_HSIRDY)); // Wait for HSI16 to stabilize

  RCC->CCIPR &= ~RCC_CCIPR_I2C1SEL;
  RCC->CCIPR |= (0b10 << RCC_CCIPR_I2C1SEL_Pos);
}

void initI2C(void) {
  // 1. Configure I2C1 kernel clock (HSI16 = 16 MHz)
  setI2CCLK();

  // 2. Enable I2C1 peripheral clock (ENR1, not SMENR1)
  RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;

  // 3. Configure GPIO pins for I2C1 (e.g., PA9 = SCL, PA10 = SDA on AF4)
  // Note: Ensure GPIOA clock is enabled and pins are set to Alternate Function 4,
  // Open-Drain, Very High Speed, with Pull-ups enabled.
  gpioEnable(GPIO_PORT_A);
  pinMode(PA9, GPIO_ALT);
  pinMode(PA10, GPIO_ALT);
  GPIOA->OTYPER |= (1 << 9) | (1 << 10);       // Open-drain
  GPIOA->OSPEEDR |= (0b11 << 18) | (0b11 << 20); // High speed
  GPIOA->PUPDR |= (0b01 << 18) | (0b01 << 20);   // Internal pull-ups (external 4.7k recommended)
  GPIOA->AFR[1] |= (4 << GPIO_AFRH_AFSEL9_Pos) | (4 << GPIO_AFRH_AFSEL10_Pos); // AF4 = I2C1

  // 4. Disable I2C before configuration (Clear PE bit)
  I2C1->CR1 &= ~I2C_CR1_PE;

  // 5. Configure noise filters
  I2C1->CR1 &= ~I2C_CR1_ANFOFF;               // 0 = Analog noise filter ENABLED
  I2C1->CR1 &= ~(0b1111 << I2C_CR1_DNF_Pos);  // Digital noise filter disabled

  // 6. Configure I2C_TIMINGR for 400 kHz Fast-Mode using HSI16 (16 MHz)
  // From STM32L4 Reference Manual Table 182 (f_I2CCLK = 16 MHz, 400 kHz):
  // PRESC = 1, SCLL = 0x9, SCLH = 0x3, SDADEL = 0x2, SCLDEL = 0x3
  I2C1->TIMINGR = 0; // Clear register first
  I2C1->TIMINGR |= (1 << I2C_TIMINGR_PRESC_Pos);
  I2C1->TIMINGR |= (0x9 << I2C_TIMINGR_SCLL_Pos);
  I2C1->TIMINGR |= (0x3 << I2C_TIMINGR_SCLH_Pos);
  I2C1->TIMINGR |= (0x2 << I2C_TIMINGR_SDADEL_Pos);
  I2C1->TIMINGR |= (0x3 << I2C_TIMINGR_SCLDEL_Pos);

  // 7. Enable clock stretching (must be 0 in Master mode)
  I2C1->CR1 &= ~I2C_CR1_NOSTRETCH;

  // 8. Enable I2C peripheral (DO THIS LAST)
  I2C1->CR1 |= I2C_CR1_PE;
}

void i2cMasterMode(void) {
  // 7-bit addressing mode
  I2C1->CR2 &= ~I2C_CR2_ADD10;

  // Set 7-bit slave address in SADD[7:1] (shifted left by 1)
  I2C1->CR2 &= ~I2C_CR2_SADD;
  I2C1->CR2 |= ((LSM6DSOX_ADDR << 1) << I2C_CR2_SADD_Pos);

  // Keep interrupts disabled since i2cSend/i2cReceive use polling
  I2C1->CR1 &= ~(I2C_CR1_TXIE | I2C_CR1_RXIE);
}

// Writes 'size' bytes from 'data' to the slave.
// Set 'stop' = 1 to end with a STOP condition, or 0 to hold the bus for a Repeated START.
void i2cSend(const uint8_t *data, uint32_t size, uint8_t stop) {
  uint32_t numBytesTX = 0;

  // Configure transfer: Write (RD_WRN = 0), clear & set NBYTES
  I2C1->CR2 &= ~(I2C_CR2_RD_WRN | I2C_CR2_NBYTES | I2C_CR2_AUTOEND);
  I2C1->CR2 |= (size << I2C_CR2_NBYTES_Pos);

  if (stop) {
    I2C1->CR2 |= I2C_CR2_AUTOEND; // Automatically send STOP after NBYTES
  }

  // Generate START condition
  I2C1->CR2 |= I2C_CR2_START;

  while (numBytesTX < size) {
    // Check for NACK
    if (I2C1->ISR & I2C_ISR_NACKF) {
      I2C1->ICR |= I2C_ICR_NACKCF; // Clear NACK flag
      return;
    }

    // Wait until TXDR is ready for next byte
    if (I2C1->ISR & I2C_ISR_TXIS) {
      I2C1->TXDR = data[numBytesTX];
      numBytesTX++;
    }
  }

  if (stop) {
    // Wait for hardware-generated STOPF flag, then clear it
    while (!(I2C1->ISR & I2C_ISR_STOPF));
    I2C1->ICR |= I2C_ICR_STOPCF;
  } else {
    // Wait for Transfer Complete (TC) so caller can issue a Repeated START
    while (!(I2C1->ISR & I2C_ISR_TC));
  }
}

// Reads 'size' bytes from the slave into 'dataOut' and ends with a STOP condition.
void i2cReceive(uint8_t *dataOut, uint32_t size) {
  uint32_t numBytesRX = 0;

  // Configure transfer: Read (RD_WRN = 1), clear & set NBYTES, enable AUTOEND
  I2C1->CR2 &= ~(I2C_CR2_NBYTES);
  I2C1->CR2 |= I2C_CR2_RD_WRN | (size << I2C_CR2_NBYTES_Pos) | I2C_CR2_AUTOEND;

  // Generate START (or Repeated START) condition
  I2C1->CR2 |= I2C_CR2_START;

  while (numBytesRX < size) {
    if (I2C1->ISR & I2C_ISR_NACKF) {
      I2C1->ICR |= I2C_ICR_NACKCF;
      return;
    }

    // Wait until RXDR has received data
    if (I2C1->ISR & I2C_ISR_RXNE) {
      dataOut[numBytesRX] = (uint8_t)(I2C1->RXDR & I2C_RXDR_RXDATA);
      numBytesRX++;
    }
  }

  // Wait for hardware-generated STOPF flag, then clear it
  while (!(I2C1->ISR & I2C_ISR_STOPF));
  I2C1->ICR |= I2C_ICR_STOPCF;
}