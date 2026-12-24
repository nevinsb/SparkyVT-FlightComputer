// FlashStore.h -- thin C-style interface to the on-board SPI NOR flash (W25Q128) through LittleFS.
// The LittleFS code lives in FlashStore.cpp so that it never shares a compile unit with SdFat
// (SdFat and the Teensy FS.h both define FILE_READ / FILE_WRITE with different values).
#pragma once
#include <stdint.h>
#include <stddef.h>

bool   fsBegin(uint8_t csPin);                 // mount the flash on SPI1 (formats it on first use)
bool   fsReady();                              // true after a successful fsBegin()
bool   fsOpenNewLog();                         // open the next /fltNNNN.bin for writing
size_t fsWrite(const uint8_t *buf, size_t n);  // append to the open log file
void   fsFlush();                              // push buffered data to the flash chip
void   fsCloseLog();                           // close the open log file
bool   fsLogIsOpen();
bool   fsListRewind();                         // start a directory listing of the flash
bool   fsListNext(char *name, size_t nameLen, uint32_t *size);  // next regular file, false at the end
bool   fsReadOpen(const char *name);           // open a file for reading
int    fsReadChunk(uint8_t *buf, size_t n);    // bytes read, 0 at the end, <0 on error
void   fsReadClose();
bool   fsEraseAll();                           // quick-format the flash (destroys every file)
