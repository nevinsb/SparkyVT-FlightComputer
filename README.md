# SparkyVT-FlightComputer

A flight computer project based on and credited to the original work:

- [SparkyVT/HPR-Rocket-Flight-Computer](https://github.com/SparkyVT/HPR-Rocket-Flight-Computer) (MIT license)

This repository holds the changes for a redesign built around a Teensy 4.1:

- an SX1262 LoRa radio (replacing the SX127X radio) through the firmware's external-radio hook
- an SPI flash chip used as a crash-survivable black-box log, written only when a working SD card is confirmed
- a plan for a new board: servo outputs at battery voltage, an ARM switch terminal for the energetics, a power module for
  5 V and battery voltage/current sensing, through-hole breakout modules on the back side

**Status: breadboard stage. Nothing here has been run on hardware yet.** The firmware files compile against the real Teensy 4
core and the upstream sketch's declarations. Read `firmware/INSTALL.txt` before powering anything.

See `FILE_INDEX.md` for what every file is and where it goes.

Never connect real igniters while testing.
