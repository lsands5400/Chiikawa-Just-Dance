// Lindsey Sands
// lsands@g.hmc.edu
// main.c

#include <stdio.h>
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

////////////////////////////////////////////////
// Variables
////////////////////////////////////////////////
volatile uint32_t baselineLen;
volatile int8_t* rawData;
volatile uint32_t txSize;
volatile float accuracy;
volatile char* category;

////////////////////////////////////////////////
// Function Prototypes
////////////////////////////////////////////////

void sendCategory(char*);
void delay_ms(uint32_t ms);

////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////

void sendCategory(const char* category) {
    // Wait until FPGA is ready
    while (!digitalRead(SPI_READY));

    // Pull chip select low
    digitalWrite(SPI_CE, 0);
    // 2. Pull chip select low and give FPGA 2-FF 
    // synchronizer a few cycles to see it
    for (volatile int d = 0; d < 20; d++);

    // Send all 9 characters
    for (int j = 0; j < 9; j++) {
        spiSendReceive(category[j]);
        if(digitalRead(FRAME_ERROR) == 1) {
            printf("Frame error detected");
        }
    }

    // 4. Wait for SPI peripheral shift register 
    // to empty, then release CS
    // Wait for SPI transmission to finish
    while (SPI1->SR & SPI_SR_BSY);
    for (volatile int d = 0; d < 20; d++);
    // End SPI transaction
    digitalWrite(SPI_CE, 1);

    // 5. Wait for FPGA to de-assert SPI_READY (confirming packet was latched)
    //    and hold the move on screen before sending the next move
    delay_ms(2000); // 2 seconds per dance move (adjust to match song tempo)
}

// Simple blocking millisecond delay (calibrated for ~80-84 MHz SYSCLK)
void delay_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms * 800; i++) {
        __NOP();
    }
}

////////////////////////////////////////////////
// Main
////////////////////////////////////////////////

int main(void) { 

  // GPIO set up

  // Enable clocks
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN);

  // Set pin modes and alternate functions
  // Drive initial values for the necessary pins
  pinMode(I2C_CS, GPIO_OUTPUT); 
  pinMode(I2C_SCL, GPIO_ALT); 
  pinMode(I2C_SDA, GPIO_ALT); 
  pinMode(I2C_SA0, GPIO_ALT);
  setAltFunc(I2C_SCL, AF4);
  setAltFunc(I2C_SDA, AF4);
  digitalWrite(I2C_CS, HIGH);
  digitalWrite(I2C_SA0, LOW);

  pinMode(SPI_READY, GPIO_INPUT);
  pinMode(GAME_OVER, GPIO_OUTPUT);
  pinMode(FRAME_ERROR, GPIO_INPUT);
  pinMode(START, GPIO_INPUT);
  pinMode(SONG, GPIO_INPUT);
  digitalWrite(GAME_OVER, LOW);

  // initialize I2C in master mode
  initI2C();
  i2cMasterMode(); 

  // "clock divide" = master clock frequency / desired baud rate
  // the phase for the SPI clock is 1 and the polarity is 0
  initSPI(1, 0, 0);

  // wait for start signal and song selection
  while(!(digitalRead(START)));
  printf("Game starting...");

  // read song selection and choose the baseline accordingly
  int songChoice = digitalRead(SONG);
  if(songChoice) {
   printf("Song selected: Pajama Party");
   // TODO: set song baseline data 
   // uint32_t baselineLen = ;
  }
  else {
    printf("Song selected: Morning Song");
    // TODO: set song baseline data const char* songBaseline =
    // uint32_t baselineLen = ;
  }

  // Artificial chip select signal to allow 8-bit CE-based SPI decoding on the logic analyzers.
  pinMode(SPI_CE, GPIO_OUTPUT);
  digitalWrite(SPI_CE, HIGH);

  // TODO: create a for loop that reads data from the IMU, compares it to the baseline data,
  // and then sends the assesment to the FPGA over SPI
  // read data from IMU
  for (int i = 0; i < baselineLen; i++) {
    i2cReceive(rawData, txSize);
    if (songChoice) {
      accuracy = ((rawData - pajama_party[i]) / (pajama_party[i]));
    }
    else {
      accuracy = ((rawData - morning_song[i]) / (morning_song[i]));
    }

    if ((accuracy <= 1.0) && (accuracy >= 0.9)) {
      category = "Perfect  ";
    }
    else if ((accuracy < 0.9) && (accuracy >= 0.80)) {
      category = "Good     ";
    }
    else if ((accuracy < 0.8) && (accuracy >= 0.70)) {
      category = "OK       ";
    }
    else {
      category = "Miss     ";
    }
    
    // send categories
    sendCategory(category);
  }

  // Hold final move on screen briefly before asserting GAME_OVER
  delay_ms(2000);
  digitalWrite(GAME_OVER, 1);
}

/*************************** End of file ****************************/
