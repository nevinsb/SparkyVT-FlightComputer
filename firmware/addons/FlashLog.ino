//-----------------------------------------------
//FlashLog.ino: black-box flight log on the SPI flash chip, gated on a verified SD card
//-----------------------------------------------
//Policy
// 1) flashLogPreflight() runs once at power-up, right after beginSD(). It proves the SD card is present AND writable
//    (write, read back, delete a test file) and latches the result. Flash writes are refused unless that latch is true.
// 2) If the flash still holds files from an earlier flight, they are copied to /FLASHARC on the SD card and checked
//    with a CRC32 read-back. The flash is erased ONLY after every file verified, and only after the SD card is probed
//    a second time. Any failure leaves the flash untouched and keeps flash logging off for this flight.
// 3) Nothing here probes or writes the SD card during flight. In flight the log goes to the flash only.
// 4) The rapid-reset recovery path returns from setup() before beginSD(), so it never reaches the archive-and-erase step.
//
//Functions you call from the main sketch (see FlashLog_Integration.txt):
//  flashLogBegin();      flashLogPreflight();   flashLogRecord();     flashLogService();
//-----------------------------------------------
#include <SdFat.h>
#include "FlashStore.h"

extern SdFs SD;//defined in SD.ino

#define FLASH_CS_PIN          38//SPI1 chip select for the flash
#define FLASH_RING_SIZE       4096UL//RAM buffer between the main loop and the flash, power of two
#define FLASH_PAGE_BYTES      256UL//most bytes written per flashLogService() call
#define FLASH_SYNC_BYTES      2048UL//push buffered data to the chip this often
#define FLASH_REC_INTERVAL_US 20000UL//50 records per second

typedef struct __attribute__((packed)){
  uint32_t t_us;//fltTime.tmClock
  float baroAlt;//baro.Alt
  float kalmanAlt;//Kalman.alt
  int16_t offVert10;//Kalman.offVert in tenths of a degree
  int16_t accelZ;//accel.z
  int16_t highGz;//highG.z
  uint16_t battmV;//battery voltage in millivolts
  uint16_t flags;//bit 0 liftoff, 1 inFlight, 2 boosterBurnout, 3 apogee, 4 apogeeFire, 5 mainDeploy, 6 touchdown, 7 timeOut
                 //bit 8-11 pyro 1-4 firing, bit 12-15 pyro 1-4 continuity
} FlashRec;

static uint8_t  flashRing[FLASH_RING_SIZE];
static volatile uint32_t flashHead = 0UL;
static volatile uint32_t flashTail = 0UL;
static uint32_t flashDropped = 0UL;
static uint32_t flashSinceSync = 0UL;
static uint32_t flashLastRec = 0UL;
static bool     flashSdLatched = false;

static uint32_t flashCrc32(uint32_t crc, const uint8_t *p, size_t n){
  crc = ~crc;
  while(n--){
    crc ^= *p++;
    for(int k = 0; k < 8; k++){crc = (crc >> 1) ^ (0xEDB88320UL & (0UL - (crc & 1UL)));}}
  return ~crc;}

//Card present AND writable. Slow (tens of milliseconds): use on the ground only.
static bool flashSdProbe(){
  SD.remove("sfl.tmp");
  FsFile f = SD.open("sfl.tmp", O_RDWR | O_CREAT | O_TRUNC);
  if(!f){return false;}
  uint32_t tag = micros();
  uint32_t back = 0UL;
  bool ok = (f.write((const uint8_t*)&tag, 4) == 4);
  ok = ok && f.sync();
  ok = ok && f.seekSet(0) && (f.read(&back, 4) == 4) && (back == tag);
  f.close();
  SD.remove("sfl.tmp");
  return ok;}

//Copy one file from the flash to the SD card and verify it by reading the copy back
static bool flashCopyOneToSD(const char *name, uint32_t expectedSize){
  char dst[40];
  snprintf(dst, sizeof dst, "/FLASHARC/%s", name);
  if(!fsReadOpen(name)){return false;}
  SD.remove(dst);
  FsFile out = SD.open(dst, O_WRONLY | O_CREAT | O_TRUNC);
  if(!out){fsReadClose();return false;}
  uint8_t buf[512];
  uint32_t crcA = 0UL, total = 0UL;
  int n;
  bool ok = true;
  while((n = fsReadChunk(buf, sizeof buf)) > 0){
    if(out.write(buf, n) != (size_t)n){ok = false;break;}
    crcA = flashCrc32(crcA, buf, n);
    total += n;}
  if(n < 0){ok = false;}
  fsReadClose();
  if(ok){ok = out.sync();}
  out.close();
  if(!ok || total != expectedSize){return false;}
  FsFile chk = SD.open(dst, O_RDONLY);
  if(!chk){return false;}
  uint32_t crcB = 0UL, totalB = 0UL;
  while((n = chk.read(buf, sizeof buf)) > 0){crcB = flashCrc32(crcB, buf, n);totalB += n;}
  chk.close();
  return (crcA == crcB) && (totalB == total);}

//Copy everything to the SD card, verify, then erase the flash. Returns true only if the flash is safe to use.
static bool flashArchiveToSD(){
  fsCloseLog();
  if(!flashSdProbe()){return false;}
  if(!fsListRewind()){return false;}
  SD.mkdir("/FLASHARC");
  char name[24];
  uint32_t size = 0UL;
  int copied = 0;
  while(fsListNext(name, sizeof name, &size)){
    if(!flashCopyOneToSD(name, size)){
      Serial.print(F("Flash archive FAILED on "));Serial.println(name);
      return false;}
    copied++;}
  if(copied == 0){return true;}//nothing to archive, nothing to erase
  if(!flashSdProbe()){return false;}//card must still be there right before the erase
  if(!fsEraseAll()){return false;}
  Serial.print(F("Flash archived to SD and erased, files: "));Serial.println(copied);
  return true;}

//-----------------------------------------------
//Call once in setup(), right after beginSD()
//-----------------------------------------------
bool flashLogBegin(){
  bool ok = fsBegin(FLASH_CS_PIN);
  if(!ok){Serial.println(F("Flash chip not found"));}
  return ok;}

//Call once in setup(), after flashLogBegin(). Returns true if flash logging is on for this flight.
bool flashLogPreflight(){
  flashSdLatched = false;
  if(!fsReady()){return false;}
  if(!flashSdProbe()){
    Serial.println(F("Flash log OFF: SD card missing or not writable. Flash left untouched."));
    return false;}
  if(!flashArchiveToSD()){
    Serial.println(F("Flash log OFF: archive to SD failed. Flash left untouched."));
    return false;}
  if(!fsOpenNewLog()){
    Serial.println(F("Flash log OFF: could not open a log file."));
    return false;}
  flashHead = flashTail = 0UL;
  flashSdLatched = true;
  Serial.println(F("Flash log ON"));
  return true;}

//-----------------------------------------------
//In flight: cheap calls that never touch the SD card
//-----------------------------------------------
static bool flashLogPush(const void *buf, size_t n){
  if(!flashSdLatched){return false;}
  if((flashHead - flashTail) + n > FLASH_RING_SIZE){flashDropped++;return false;}
  const uint8_t *p = (const uint8_t*)buf;
  for(size_t i = 0; i < n; i++){flashRing[(flashHead + i) & (FLASH_RING_SIZE - 1UL)] = p[i];}
  flashHead = flashHead + n;
  return true;}

//Call every pass through loop(). Builds one record at FLASH_REC_INTERVAL_US while the rocket is flying.
void flashLogRecord(){
  if(!flashSdLatched){return;}
  if(!events.liftoff || events.touchdown || events.timeOut){return;}
  uint32_t now = (uint32_t)fltTime.tmClock;
  if(now - flashLastRec < FLASH_REC_INTERVAL_US){return;}
  flashLastRec = now;

  FlashRec r;
  r.t_us = now;
  r.baroAlt = baro.Alt;
  r.kalmanAlt = Kalman.alt;
  r.offVert10 = (int16_t)(Kalman.offVert * 10.0F);
  r.accelZ = accel.z;
  r.highGz = highG.z;
  r.battmV = (uint16_t)(voltage * 1000.0F);
  r.flags = 0;
  if(events.liftoff){r.flags |= 0x0001;}
  if(events.inFlight){r.flags |= 0x0002;}
  if(events.boosterBurnout){r.flags |= 0x0004;}
  if(events.apogee){r.flags |= 0x0008;}
  if(events.apogeeFire){r.flags |= 0x0010;}
  if(events.mainDeploy){r.flags |= 0x0020;}
  if(events.touchdown){r.flags |= 0x0040;}
  if(events.timeOut){r.flags |= 0x0080;}
  if(pyro1.fireStatus){r.flags |= 0x0100;}
  if(pyro2.fireStatus){r.flags |= 0x0200;}
  if(pyro3.fireStatus){r.flags |= 0x0400;}
  if(pyro4.fireStatus){r.flags |= 0x0800;}
  if(pyro1.contStatus){r.flags |= 0x1000;}
  if(pyro2.contStatus){r.flags |= 0x2000;}
  if(pyro3.contStatus){r.flags |= 0x4000;}
  if(pyro4.contStatus){r.flags |= 0x8000;}
  flashLogPush(&r, sizeof r);}

//Call every pass through loop(). Writes at most one page to the flash per call.
void flashLogService(){
  if(!flashSdLatched){return;}
  uint32_t avail = flashHead - flashTail;
  if(avail == 0UL){
    //after landing, close the file once the buffer is empty
    if((events.touchdown || events.timeOut) && fsLogIsOpen()){fsCloseLog();}
    return;}
  uint8_t page[FLASH_PAGE_BYTES];
  size_t n = (avail < FLASH_PAGE_BYTES) ? avail : FLASH_PAGE_BYTES;
  for(size_t i = 0; i < n; i++){page[i] = flashRing[(flashTail + i) & (FLASH_RING_SIZE - 1UL)];}
  if(fsWrite(page, n) == n){
    flashTail = flashTail + n;
    flashSinceSync += n;
    if(flashSinceSync >= FLASH_SYNC_BYTES){fsFlush();flashSinceSync = 0UL;}}}
