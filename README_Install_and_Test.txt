SPARKY 411B FIRMWARE ADD-ONS  --  INSTALL AND TEST NOTES
Built against HPR-Rocket-Flight-Computer V4_7_3 (Teensy 4.1).

WHAT IS IN THIS FOLDER
  Device_Drivers_External.ino   Replacement for your file of the same name. The sensor stubs are unchanged;
                                the packet-radio section now drives an SX1262 (radio = 3).
  Sx1262Radio.cpp / .h          The SX1262 radio code (LoRa, 125 kHz, SF7, CR 4/5, same as the stock SX127X driver).
  sx126x.c, sx126x.h,           Semtech sx126x_driver 2.5.0, copied from your zip. Only these five files are needed.
  sx126x_hal.h, sx126x_regs.h,
  sx126x_status.h
  FlashLog.ino                  Black-box flight log on the SPI flash, gated on a verified SD card.
  FlashStore.cpp / .h           LittleFS wrapper for the W25Q128 flash (kept in its own file on purpose, see below).
  EEPROM Settings.txt           Put in the root of the SD card. radio = 3, radio pins, servo 3 moved to pin 37.
  LoRa_Sniffer/                 Receive-only test sketch for the ground side, prints every packet to a PC.

HOW TO INSTALL
 1. Copy every file above (except the LoRa_Sniffer folder and this note) into your "Main Code" sketch folder.
    Replace Device_Drivers_External.ino when asked.
 2. Your zip's Main Code folder holds BOTH HPR_Rocket_Flight_PC_V4_7_2.ino and ..._V4_7_3.ino. Keep only one of them
    in the folder when you compile.
 3. Make two edits in HPR_Rocket_Flight_PC_V4_7_3.ino:

    (a) In setup(), directly after   beginSD();
          flashLogBegin();
          flashLogPreflight();

    (b) In loop(), directly above the comment   //Radio packet handling
          //Black-box flash log
          flashLogRecord();
          flashLogService();

 4. No extra libraries are needed. LittleFS and SdFat come with Teensyduino.
 5. Put "EEPROM Settings.txt" on the SD card. The firmware reads it at power-up, stores it, and deletes the file.

WHY THE FLASH CODE IS IN A SEPARATE .cpp
  SdFat and the Teensy FS library both define FILE_READ and FILE_WRITE with different values. Keeping LittleFS in its own
  source file means the two never share a compile unit, so the file-mode macros cannot clash. Your firmware's own SD code is untouched.

WIRING (BREADBOARD, SAME PINS AS THE PCB)
  SX1262 radio module (read the real names off your module's silkscreen before wiring):
    VCC -> 3V3        GND -> GND
    NSS -> 9          SCK -> 13       MOSI -> 11      MISO -> 12     (SPI0, shared with the H3LIS331DL)
    NRST -> 34        BUSY -> 29      DIO1 -> 28      RXEN -> 30     TXEN -> 31
    DIO2 -> not connected
    Antenna on before power. Low power only for first tests.
  Flash module (VCC, CS, DO, GND, CLK, DI on your module):
    VCC -> 3V3   GND -> GND   CS -> 38   CLK -> 27   DI -> 26   DO -> 39
    (DI = MOSI, DO = MISO; the module is on SPI1)

THINGS TO CHECK BEFORE THE FIRST POWER-UP
  * TCXO voltage. Sx1262Radio.cpp has SX1262_USE_TCXO and SX1262_TCXO_VOLTAGE (1.8 V is a guess). Check the DX-LR30-900M22S
    datasheet. Do not raise the value by trial and error: a TCXO can be damaged by a supply above its rating.
  * Antenna switch. The code drives RXEN high to receive and TXEN high to transmit. If the module datasheet says the switch
    is controlled by DIO2 instead, the code needs one extra command (sx126x_set_dio2_as_rf_sw_ctrl).
  * Radio current. At +22 dBm the module can draw well over 100 mA; the Teensy 3V3 pin is shared with other parts.
    Stay at low power on the breadboard (the firmware limits 915 MHz to low power unless FHSS is on).

TEST SEQUENCE
  1. Compile and upload. Open the serial monitor at 38400 baud.
     Expect "SX1262 Radio OK!" and "Flash log ON". If not:
       "SX1262 not responding"          -> power, SPI wires, NSS, NRST, BUSY
       "oscillator did not start"       -> TCXO setting
       "DIO1 interrupt not seen"        -> DIO1 wire to pin 28
       "Flash chip not found"           -> flash wiring on SPI1
       "Flash log OFF: SD card missing" -> insert a card (this is the gate working)
  2. Run LoRa_Sniffer on the ground board (set its pins and the same frequency as TXfreq). Expect one "RX,..." line
     per second once the startup time has passed.
  3. Gate test: power up with no SD card. Expect "Flash log OFF". Power up with a card. Expect "Flash log ON".
  4. Archive test: power up with a card (this opens an empty log), then power up again.
     Expect "Flash archived to SD and erased, files: 1" and a file /FLASHARC/flt0000.bin on the SD card.
  5. Never test with igniters connected.

WHAT WAS CHECKED, AND WHAT WAS NOT
  Checked: every new file compiles against the real Teensy 4 core headers and your firmware's declarations.h, and the symbols
  link. The SX1262 command bytes (frequency, power, modulation, packet and interrupt settings) were run through Semtech's
  driver on a PC and compared with the datasheet.
  NOT checked: nothing has run on real hardware. The flight-log record layout, timing in flight and the SD archive
  routine are untested.

KNOWN LIMITS
  * Frequency hopping (FHSS) is not ported. 915 MHz runs single-channel at the firmware's low-power limit.
  * Flash logging does not restart after an in-flight rapid reset (that path returns from setup() before beginSD()).
  * If the stock RFD900/3DR path (radio = 2) is used, the stock driver sets the TX flag and nothing clears it, so only one
    packet would go out. Fix: in loop(), directly after the line that calls sendTelemetryPkt(), add
        if(sensors.radio == 2){TX = false;}
    and set servo 3 to pin 37 (already done in the EEPROM file) because that driver uses Serial2 (pins 7 and 8).
  * The ground station decoder (Parse_Packet.ino) is not ported. The sniffer prints raw hex only.

FLASH RECORD FORMAT (22 bytes, little-endian, 50 per second from liftoff to touchdown)
  uint32 t_us, float baroAlt, float kalmanAlt, int16 offVertical x10, int16 accelZ, int16 highGz, uint16 battery mV, uint16 flags
  flags: bit0 liftoff, 1 inFlight, 2 boosterBurnout, 3 apogee, 4 apogeeFire, 5 mainDeploy, 6 touchdown, 7 timeOut,
         8-11 pyro 1-4 firing, 12-15 pyro 1-4 continuity
