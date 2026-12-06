
## Chiikawa Just Dance

 
# Instructions:

To test your LCD wiring, download testLCD_testLCD.bin in the testLCD folder and then flash that to the FPGA.

To run the entire project, download just_dance_just_dance.bin, flash that to the FPGA, and then open the MCU project in SEGGER and flash that to the MCU. Make sure jumpers are on both J4 and J3 on the development board.

After you flash to the FPGA, remember to press the restart button. The changes do not update until you do. 

To flash to the FPGA: 
**replace lindz with your user name
--LCD test
openFPGALoaderWSL -b ice40_generic -c ft232  -f "C:\Users\lindz\my_designs\testLCD\testLCD\testLCD_testLCD.bin"

--Chiikawa Just Dance
openFPGALoaderWSL -b ice40_generic -c ft232  -f "C:\Users\lindz\my_designs\just_dance\just_dance\just_dance_just_dance.bin"