// Lindsey Sands
// lsands@g.hmc.edu
// STM32L432KC_I2C.h
// Header for I2C functions

#ifndef STM32L4_I2C_H
#define STM32L4_I2C_H

#include <stdint.h>
#include <stm32l432xx.h>

#define I2C_CS  PA6   // PA6
#define I2C_SCL PA9   // PA9
#define I2C_SDA PA10  // PA10
#define I2C_SA0 PA8   // PA8

///////////////////////////////////////////////////////////////////////////////
// Function prototypes
///////////////////////////////////////////////////////////////////////////////

// Enables the I2C peripheral
void initI2C(void);

void setI2CCLK(void);

void i2cMasterMode(void);

void i2cSend(const uint8_t *data, uint32_t size, uint8_t stop);

void i2cReceive(uint8_t *dataOut, uint32_t size);

#endif