#include <stdio.h>
#include <stm32l432xx.h>
#include "STM32L432KC.h"
#include "categories.h"

////////////////////////////////////////////////
// Constants
////////////////////////////////////////////////

#define MCK_FREQ 100000
#define SONG PA8 
#define START PA9

////////////////////////////////////////////////
// Function Prototypes
////////////////////////////////////////////////

void sendCategory(char*);

////////////////////////////////////////////////
// Main
////////////////////////////////////////////////

int main(void) {

  // Configure flash latency and set clock to run at 84 MHz

  // Enable GPIOA clock
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN);

  // "clock divide" = master clock frequency / desired baud rate
  // the phase for the SPI clock is 1 and the polarity is 0
  initSPI(1, 0, 0);

  // wait for start signal and song selection
  while(!START); // TODO: can I replace this with spi_ready/load?
  printf("Game starting...");

  // read song selection
  int songChoice = digitalRead(SONG);
  if(songChoice == 0) {
    printf("Song selected: Morning Song");
  }
  else {
    printf("Song selected: Pajama Party");
  }

  // Load and done pins
  pinMode(PA5, GPIO_OUTPUT);  // LOAD
  pinMode(PA6, GPIO_INPUT);   // DONE
  
  // debugging LEDs
  pinMode(PA9, GPIO_OUTPUT);
  pinMode(PA10, GPIO_OUTPUT);
  digitalWrite(PA9, 0);
  digitalWrite(PA10, 0);

  // Artificial chip select signal to allow 8-bit CE-based SPI decoding on the logic analyzers.
  pinMode(PA11, GPIO_OUTPUT);
  digitalWrite(PA11, 1);

  // send categories
  sendCategories(category);
}

////////////////////////////////////////////////
// Functions
////////////////////////////////////////////////

void sendCategories(char* category) {
    int i;

    // Write LOAD high
    digitalWrite(PA5, 1);

    // Send categories
    // TODO: currently, this loop never ends
    for(i = 0; i < 4; i++) {
        digitalWrite(PA11, 1); // Arificial CE high
        spiSendReceive(category[i]);
        digitalWrite(PA11, 0); // Arificial CE low
        if(i == 3) {
            i == 0;
        }
    }

    while(SPI1->SR & SPI_SR_BSY); // Confirm all SPI transactions are completed
    digitalWrite(PA5, 0); // Write LOAD low
}

