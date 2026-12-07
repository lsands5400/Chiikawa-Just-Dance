
# Chiikawa Just Dance
This repository holds code to create a [Chiikawa](https://en.wikipedia.org/wiki/Chiikawa)-themed Just Dance game.

Like Just Dance as played on a Nintendo Wii, players hold a controller while dancing along to the characters on the screen. The controller collects data to compare the player's movements to the correct movements for the selected dance.

The game has two dances to choose from: 1) "Morning Song" and 2) "Pajama Party". The dances are from the Japanese cartoon, Chiikawa.

![](media/pajama_party.gif)

## Parts
This repository is built for specific components. 

FPGA -> iCE40 UP5K
MCU -> STM32L432KC
LCD -> CFAH2002A-TMI-JT
IMU -> LSM6DSOX

## Repository Features
There are a few different repository features. 

Overall, the main MCU C code for the project can be found in the MCU folder. The SystemVerilog files for the FPGA can be found in the FPGA folder. 

Firstly, there is a test script for the LCD-FPGA connection. The script is found in the testLCD folder. The script specifically connects the iCE40 UP5K FPGA and the CFAH2002A-TMI-JT LCD Module. It sends the message "HELLO WORLD!" on the first row and "ICE40 UP5K TEST" on the second row. 

Secondly, to test the SPI connection between the MCU and FPGA there's a script that sends different scores from the MCU to the FPGA to be output on the LCD. The script also tests the song FSM functionality. It can be found in the MCU/MCU_SPI_connection folder.

 
## Instructions:

To test your LCD wiring, download testLCD_testLCD.bin in the testLCD folder and then flash that to the FPGA.

To run the entire project, download just_dance_just_dance.bin, flash that to the FPGA, and then open the MCU project in SEGGER and flash that to the MCU. Make sure jumpers are on both J4 and J3 on the development board.

After you flash to the FPGA, remember to press the restart button. The changes do not update until you do. 

To flash to the FPGA with openFPGALoader: 
**replace lindz with your user name
--LCD test
openFPGALoaderWSL -b ice40_generic -c ft232  -f "[insert path to testLCD_testLCD.bin]"

--Chiikawa Just Dance
openFPGALoaderWSL -b ice40_generic -c ft232  -f "[insert path to just_dance_just_dance.bin]"