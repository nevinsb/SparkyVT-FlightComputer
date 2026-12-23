// FlashStore.cpp -- LittleFS wrapper for the W25Q128 on SPI1.  Teensy 4.1 only.
#include <Arduino.h>
#include <LittleFS.h>
#include "FlashStore.h"

static LittleFS_SPIFlash sparkyFlash;
static File   logFile;
static File   listDir;
static File   readFile;
static bool   mounted = false;

bool fsBegin(uint8_t csPin){
  mounted = sparkyFlash.begin(csPin, SPI1);
  return mounted;}

bool fsReady(){return mounted;}

bool fsOpenNewLog(){
  if(!mounted){return false;}
  if(logFile){logFile.close();}
  int next = 0;
  File root = sparkyFlash.open("/");
  for(File e = root.openNextFile(); e; e = root.openNextFile()){
    if(!e.isDirectory() && strncmp(e.name(), "flt", 3) == 0){
      int v = atoi(e.name() + 3) + 1;
      if(v > next){next = v;}}}
  root.close();
  char name[20];
  snprintf(name, sizeof name, "/flt%04d.bin", next);
  logFile = sparkyFlash.open(name, FILE_WRITE);
  return (bool)logFile;}

size_t fsWrite(const uint8_t *buf, size_t n){
  if(!logFile){return 0;}
  return logFile.write(buf, n);}

void fsFlush(){if(logFile){logFile.flush();}}
void fsCloseLog(){if(logFile){logFile.flush();logFile.close();}}
bool fsLogIsOpen(){return (bool)logFile;}

bool fsListRewind(){
  if(!mounted){return false;}
  if(listDir){listDir.close();}
  listDir = sparkyFlash.open("/");
  return (bool)listDir;}

bool fsListNext(char *name, size_t nameLen, uint32_t *size){
  if(!listDir){return false;}
  for(File e = listDir.openNextFile(); e; e = listDir.openNextFile()){
    if(e.isDirectory()){e.close();continue;}
    strlcpy(name, e.name(), nameLen);
    *size = (uint32_t)e.size();
    e.close();
    return true;}
  return false;}

bool fsReadOpen(const char *name){
  if(readFile){readFile.close();}
  char path[40];
  snprintf(path, sizeof path, "/%s", name);
  readFile = sparkyFlash.open(path, FILE_READ);
  return (bool)readFile;}

int fsReadChunk(uint8_t *buf, size_t n){
  if(!readFile){return -1;}
  return readFile.read(buf, n);}

void fsReadClose(){if(readFile){readFile.close();}}

bool fsEraseAll(){
  if(!mounted){return false;}
  if(logFile){logFile.close();}
  if(listDir){listDir.close();}
  if(readFile){readFile.close();}
  return sparkyFlash.quickFormat();}
