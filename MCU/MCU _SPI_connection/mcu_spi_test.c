#include <stdio.h>
#include <stm32l432xx.h>
#include "../STM32L432KC.h"
#include "../STM32L432KC_GPIO.h"
#include "../STM32L432KC_SPI.h"
#include "../STM32L432KC_RCC.h"
#include "../STM32L432KC_GPIO.h"
#include "categories.h"

////////////////////////////////////////////////
// Constants
////////////////////////////////////////////////

#define MCK_FREQ 100000
#define SONG PB0 
#define START PB7
#define SPI_READY PB1
#define GAME_OVER PB6
#define FRAME_ERROR PA12


////////////////////////////////////////////////
// Function Prototypes
////////////////////////////////////////////////

void sendCategory(char*);
void delay_ms(uint32_t ms);

////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////

void sendCategories(const char* category[]) {
    for (int i = 0; i < 4; i++) {

        // Wait until FPGA is ready
        while (!digitalRead(SPI_READY));

        // Pull chip select low
        digitalWrite(SPI_CE, 0);
        // 2. Pull chip select low and give FPGA 2-FF 
        // synchronizer a few cycles to see it
        for (volatile int d = 0; d < 20; d++);

        // Send all 9 characters
        for (int j = 0; j < 9; j++) {
            spiSendReceive(category[i][j]);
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

    // Hold final move on screen briefly before asserting GAME_OVER
    delay_ms(2000);
    digitalWrite(GAME_OVER, 1);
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

  // Configure flash latency and set clock to run at 84 MHz

  // Enable GPIO clocks
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN);

  // "clock divide" = master clock frequency / desired baud rate
  // the phase for the SPI clock is 1 and the polarity is 0
  initSPI(1, 0, 0);

  pinMode(SPI_READY, GPIO_INPUT);
  pinMode(GAME_OVER, GPIO_OUTPUT);
  pinMode(FRAME_ERROR, GPIO_INPUT);
  pinMode(START, GPIO_INPUT);
  pinMode(SONG, GPIO_INPUT);

  // wait for start signal and song selection
  digitalWrite(GAME_OVER, 0);
  while(!(digitalRead(START)));
  printf("Game starting...");

  // read song selection
  int songChoice = digitalRead(SONG);
  if(songChoice) {
   printf("Song selected: Pajama Party");
  }
  else {
    printf("Song selected: Morning Song");
  }

  /**
  // debugging LEDs
  pinMode(PA9, GPIO_OUTPUT);
  pinMode(PA10, GPIO_OUTPUT);
  digitalWrite(PA9, 0);
  digitalWrite(PA10, 0);
   **/

  // Artificial chip select signal to allow 8-bit CE-based SPI decoding on the logic analyzers.
  pinMode(SPI_CE, GPIO_OUTPUT);
  digitalWrite(SPI_CE, 1);

  // send categories
  sendCategories(category);
}




