//-----------------------------------------------
//LoRa_Sniffer.ino: receive-only test tool for the Sparky SX1262 telemetry link
//Prints one line per packet to the serial port (115200 baud):
//  RX,<ms>,<length>,<rssi dBm>,<snr dB>,<hex bytes>     or     CRCERR / HDRERR
//Works on any Arduino-compatible board that has an SX1262 module on SPI (STM32duino, ESP32, Teensy ...).
//Needs these files from the flight sketch in THIS folder: sx126x.c, sx126x.h, sx126x_hal.h, sx126x_regs.h, sx126x_status.h
//-----------------------------------------------
#include <SPI.h>
#include "sx126x.h"
#include "sx126x_hal.h"

//---------- EDIT THESE FOR YOUR BOARD ----------
#define PIN_NSS    10
#define PIN_NRST    9
#define PIN_BUSY    8
#define PIN_DIO1    2
#define PIN_RXEN    3
#define PIN_TXEN    4
#define FREQ_MHZ    915.0F      //must equal TXfreq in the flight computer settings
#define USE_TCXO    true
#define TCXO_VOLTAGE SX126X_TCXO_CTRL_1_8V   //see the module datasheet
#define SPI_HZ      4000000UL
//------------------------------------------------

//LoRa settings: identical to the flight computer (125kHz, SF7, CR4/5, preamble 8, explicit header, CRC on, sync 0x12)
typedef struct{uint8_t cs, busy, rst, rxen, txen;} snifferPins_t;
snifferPins_t ctx = {PIN_NSS, PIN_BUSY, PIN_NRST, PIN_RXEN, PIN_TXEN};

static bool waitBusy(uint32_t ms){
  uint32_t t0 = millis();
  while(digitalRead(PIN_BUSY)){if(millis() - t0 > ms){return false;}}
  return true;}

sx126x_hal_status_t sx126x_hal_write(const void* c, const uint8_t* cmd, const uint16_t cl, const uint8_t* d, const uint16_t dl){
  if(!waitBusy(100)){return SX126X_HAL_STATUS_ERROR;}
  SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_NSS, LOW);
  for(uint16_t i = 0; i < cl; i++){SPI.transfer(cmd[i]);}
  for(uint16_t i = 0; i < dl; i++){SPI.transfer(d[i]);}
  digitalWrite(PIN_NSS, HIGH);
  SPI.endTransaction();
  return SX126X_HAL_STATUS_OK;}

sx126x_hal_status_t sx126x_hal_read(const void* c, const uint8_t* cmd, const uint16_t cl, uint8_t* d, const uint16_t dl){
  if(!waitBusy(100)){return SX126X_HAL_STATUS_ERROR;}
  SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_NSS, LOW);
  for(uint16_t i = 0; i < cl; i++){SPI.transfer(cmd[i]);}
  for(uint16_t i = 0; i < dl; i++){d[i] = SPI.transfer(0x00);}
  digitalWrite(PIN_NSS, HIGH);
  SPI.endTransaction();
  return SX126X_HAL_STATUS_OK;}

sx126x_hal_status_t sx126x_hal_reset(const void* c){
  digitalWrite(PIN_NRST, LOW);delay(2);digitalWrite(PIN_NRST, HIGH);delay(10);
  return waitBusy(200) ? SX126X_HAL_STATUS_OK : SX126X_HAL_STATUS_ERROR;}

sx126x_hal_status_t sx126x_hal_wakeup(const void* c){
  digitalWrite(PIN_NSS, LOW);delayMicroseconds(200);digitalWrite(PIN_NSS, HIGH);
  return waitBusy(200) ? SX126X_HAL_STATUS_OK : SX126X_HAL_STATUS_ERROR;}

static void startRx(){
  sx126x_set_standby(&ctx, SX126X_STANDBY_CFG_RC);
  sx126x_clear_irq_status(&ctx, SX126X_IRQ_ALL);
  digitalWrite(PIN_TXEN, LOW);
  digitalWrite(PIN_RXEN, HIGH);//antenna switch to receive
  sx126x_set_rx_with_timeout_in_rtc_step(&ctx, SX126X_RX_CONTINUOUS);}

static void imageCal(float mhz){
  if(mhz > 900.0F){sx126x_cal_img_in_mhz(&ctx, 902, 928);}
  else if(mhz > 850.0F){sx126x_cal_img_in_mhz(&ctx, 863, 870);}
  else if(mhz > 770.0F){sx126x_cal_img_in_mhz(&ctx, 779, 787);}
  else if(mhz > 460.0F){sx126x_cal_img_in_mhz(&ctx, 470, 510);}
  else{sx126x_cal_img_in_mhz(&ctx, 430, 440);}}

void setup(){
  Serial.begin(115200);
  delay(1000);
  pinMode(PIN_NSS, OUTPUT);digitalWrite(PIN_NSS, HIGH);
  pinMode(PIN_NRST, OUTPUT);digitalWrite(PIN_NRST, HIGH);
  pinMode(PIN_BUSY, INPUT);
  pinMode(PIN_DIO1, INPUT);
  pinMode(PIN_RXEN, OUTPUT);digitalWrite(PIN_RXEN, LOW);
  pinMode(PIN_TXEN, OUTPUT);digitalWrite(PIN_TXEN, LOW);
  SPI.begin();

  sx126x_chip_status_t st;
  if(sx126x_reset(&ctx) != SX126X_STATUS_OK || sx126x_set_standby(&ctx, SX126X_STANDBY_CFG_RC) != SX126X_STATUS_OK ||
     sx126x_get_status(&ctx, &st) != SX126X_STATUS_OK || st.chip_mode != SX126X_CHIP_MODE_STBY_RC){
    Serial.println(F("SX1262 not responding, check wiring and pin numbers"));
    while(true){delay(1000);}}

  if(USE_TCXO){sx126x_set_dio3_as_tcxo_ctrl(&ctx, TCXO_VOLTAGE, 320UL);}
  sx126x_clear_device_errors(&ctx);
  sx126x_cal(&ctx, SX126X_CAL_ALL);
  delay(10);
  sx126x_errors_mask_t errs = 0;
  sx126x_get_device_errors(&ctx, &errs);
  if(errs & SX126X_ERRORS_XOSC_START){
    Serial.println(F("Oscillator did not start, check USE_TCXO and TCXO_VOLTAGE"));
    while(true){delay(1000);}}

  sx126x_mod_params_lora_t mod = {SX126X_LORA_SF7, SX126X_LORA_BW_125, SX126X_LORA_CR_4_5, 0};
  sx126x_pkt_params_lora_t pkt = {8, SX126X_LORA_PKT_EXPLICIT, 255, true, false};
  sx126x_set_reg_mode(&ctx, SX126X_REG_MODE_DCDC);
  sx126x_set_pkt_type(&ctx, SX126X_PKT_TYPE_LORA);
  imageCal(FREQ_MHZ);
  sx126x_set_rf_freq(&ctx, (uint32_t)((double)FREQ_MHZ * 1000000.0 + 0.5));
  sx126x_set_buffer_base_address(&ctx, 0, 0);
  sx126x_set_lora_mod_params(&ctx, &mod);
  sx126x_set_lora_sync_word(&ctx, 0x12);
  sx126x_set_lora_pkt_params(&ctx, &pkt);
  sx126x_set_dio_irq_params(&ctx, SX126X_IRQ_RX_DONE | SX126X_IRQ_CRC_ERROR | SX126X_IRQ_HEADER_ERROR,
                            SX126X_IRQ_RX_DONE | SX126X_IRQ_CRC_ERROR | SX126X_IRQ_HEADER_ERROR, 0, 0);
  startRx();
  Serial.println(F("Sniffer ready, waiting for packets"));}

void loop(){
  if(!digitalRead(PIN_DIO1)){return;}
  sx126x_irq_mask_t irq = 0;
  sx126x_get_and_clear_irq_status(&ctx, &irq);
  if(irq & SX126X_IRQ_CRC_ERROR){Serial.println(F("CRCERR"));}
  else if(irq & SX126X_IRQ_HEADER_ERROR){Serial.println(F("HDRERR"));}
  else if(irq & SX126X_IRQ_RX_DONE){
    sx126x_rx_buffer_status_t rb;
    sx126x_pkt_status_lora_t ps;
    uint8_t buf[255];
    sx126x_get_rx_buffer_status(&ctx, &rb);
    sx126x_get_lora_pkt_status(&ctx, &ps);
    sx126x_read_buffer(&ctx, rb.buffer_start_pointer, buf, rb.pld_len_in_bytes);
    Serial.print(F("RX,"));Serial.print(millis());Serial.print(',');
    Serial.print(rb.pld_len_in_bytes);Serial.print(',');
    Serial.print(ps.rssi_pkt_in_dbm);Serial.print(',');
    Serial.print(ps.snr_pkt_in_db);Serial.print(',');
    for(uint8_t i = 0; i < rb.pld_len_in_bytes; i++){
      if(buf[i] < 16){Serial.print('0');}
      Serial.print(buf[i], HEX);}
    Serial.println();}
  startRx();}
