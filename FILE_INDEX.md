# File index

## Folder layout

```
SparkyVT-FlightComputer/
  README.md
  LICENSE                                  upstream MIT license (add your own copyright line under it)
  FILE_INDEX.md                            this file
  firmware/
    INSTALL.txt                            install, wiring, test steps, known limits
    addons/                                files you COPY INTO the upstream "Main Code" sketch folder
      Device_Drivers_External.ino            REPLACES the upstream file of the same name
      Sx1262Radio.cpp / Sx1262Radio.h        SX1262 radio code
      FlashLog.ino                           SD-gated flash black-box log
      FlashStore.cpp / FlashStore.h          LittleFS wrapper for the flash chip
      sx126x.c, sx126x.h, sx126x_hal.h,      Semtech sx126x_driver 2.5.0 (Clear BSD license)
      sx126x_regs.h, sx126x_status.h
      LICENSE_Semtech_sx126x.txt             Semtech license text, keep with the driver
    patches/
      main_sketch_flashlog.patch             the two edits to HPR_Rocket_Flight_PC_V4_7_3.ino
    eeprom/
      EEPROM Settings.txt                    goes on the SD card root
  tools/
    LoRa_Sniffer/                            its OWN Arduino sketch folder (receive-only test tool)
      LoRa_Sniffer.ino
      sx126x.c, sx126x.h, sx126x_hal.h, sx126x_regs.h, sx126x_status.h
      LICENSE_Semtech_sx126x.txt
  hardware/
    Breadboard_Wiring_Table.csv              every wire for the breadboard build
    Sparky_411B_Silkscreen_Plan.txt          marking plan for the new board
    draft_rev411/                            OLDER design (LM2596 buck, INA226 shunt). Superseded, being redone as rev B
      Sparky_411_Netlist.txt
      Sparky_411_BOM.csv
  docs/                                      put saved connection diagrams here
```

## What each file is

| File | Purpose | Status |
|---|---|---|
| firmware/addons/Device_Drivers_External.ino | Upstream file with the packet-radio section replaced to drive the SX1262 (radio = 3). Sensor stubs unchanged. | Compiles; not run on hardware |
| firmware/addons/Sx1262Radio.cpp, .h | SX1262 setup, transmit, frequency and power, DIO1 interrupt. Constants at the top: TCXO voltage, antenna switch pins. | Compiles; TCXO voltage is a guess to verify |
| firmware/addons/FlashLog.ino | Checks the SD card at boot, archives and erases old flash logs, logs 22-byte records at 50 Hz in flight. | Compiles; not run on hardware |
| firmware/addons/FlashStore.cpp, .h | LittleFS access for the W25Q128 on SPI1, kept in a separate file so it never mixes with SdFat. | Compiles; not run on hardware |
| firmware/addons/sx126x.* | Semtech driver, unmodified. | From Semtech |
| firmware/patches/main_sketch_flashlog.patch | Adds 4 lines to the upstream main sketch (flash log start and service calls). | Applies cleanly to V4_7_3 |
| firmware/eeprom/EEPROM Settings.txt | radio = 3, radio pins, servo 3 on pin 37, HWid 411. | Draft |
| tools/LoRa_Sniffer/LoRa_Sniffer.ino | Prints each received packet (length, RSSI, SNR, hex) on the serial port. Set the pin numbers for your ground board first. | Compiles; pins are placeholders |
| hardware/Breadboard_Wiring_Table.csv | Pin-by-pin wiring for the breadboard. | Matches the latest diagrams |
| hardware/Sparky_411B_Silkscreen_Plan.txt | What to print on the board. | Draft |
| hardware/draft_rev411/* | First board design. Replaced by the PM02D plan. | Outdated |

## Setting up on your computer

1. Start from the upstream "Main Code" folder. Keep only ONE main file in it: delete HPR_Rocket_Flight_PC_V4_7_2.ino and
   keep HPR_Rocket_Flight_PC_V4_7_3.ino.
2. Copy everything in `firmware/addons/` into that folder. Say yes to replacing Device_Drivers_External.ino.
3. Apply the patch (or type the four lines in by hand, see `firmware/INSTALL.txt`).
   From the Main Code folder:  `patch HPR_Rocket_Flight_PC_V4_7_3.ino ../path/to/main_sketch_flashlog.patch`
4. Copy `EEPROM Settings.txt` to the root of the SD card.
5. Open the sketch in Arduino with Teensyduino, board Teensy 4.1.
6. For the ground side, open `tools/LoRa_Sniffer/LoRa_Sniffer.ino` as its own sketch.

## Putting this on GitHub (web upload)

1. In the repository, delete the stray files: the five `mnt_user-data_outputs_...` files, the loose copies at the top
   level (all the .ino, .cpp, .h, .c files, the two README files, EEPROM Settings.txt) and Sparky_411B_Firmware.zip.
   Open each file and use the trash-can icon, then commit.
2. Unzip the upload bundle on your computer.
3. On the repository page choose Add file, then Upload files, and drag the FOLDERS (firmware, tools, hardware, docs)
   and the loose files (README.md, LICENSE, FILE_INDEX.md) from the unzipped folder into the page. GitHub keeps the folder
   structure when you drag folders. A .zip file is stored as a zip, it is not unpacked.
4. Commit. Your existing README.md will be replaced by the new one.
