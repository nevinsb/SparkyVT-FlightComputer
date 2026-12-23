// Sx1262Radio.cpp -- SX1262 LoRa radio for the Sparky flight computer, on Semtech's sx126x_driver 2.5.0.
// Needs sx126x.c, sx126x.h, sx126x_hal.h, sx126x_regs.h and sx126x_status.h in the same folder.
// Modules: DX-LR30-900M22S, Waveshare Core1262-HF, EBYTE E22-900M22S (all SX1262 on SPI).
#include <Arduino.h>
#include <SPI.h>
#include "sx126x.h"
#include "sx126x_hal.h"
#include "Sx1262Radio.h"

#define SX1262_SPI_HZ       4000000UL

// LoRa settings that match the stock SX127X driver and ground station:
// 125kHz bandwidth, spreading factor 7, coding rate 4/5, preamble 8, explicit header, CRC on, private sync word 0x12
#define SX1262_PREAMBLE     8
#define SX1262_SYNCWORD     0x12

// TCXO supply from DIO3. Use one of SX126X_TCXO_CTRL_1_6V ... _3_3V, or set SX1262_USE_TCXO to false for a plain crystal.
// CHECK THE MODULE DATASHEET BEFORE FIRST POWER-UP. A wrong value will not start the radio, and a value above what the
// TCXO is rated for can damage it, so do not try higher voltages by trial and error.
#define SX1262_USE_TCXO     true
#define SX1262_TCXO_VOLTAGE SX126X_TCXO_CTRL_1_8V

// Send a 1-byte test packet at startup to prove the DIO1 interrupt wire works.
// Without that interrupt the main loop would wait forever for the first packet to finish.
#define SX1262_DIO1_SELFTEST true

typedef struct{
  uint8_t cs, busy, rst, rxen, txen, dio1;
} sx1262Pins_t;

static sx1262Pins_t ctx;
static void (*txDoneCallback)(void) = NULL;
static volatile bool irqSeen = false;
static bool ready = false;
static bool asleep = false;

//---------------- hardware abstraction layer required by the Semtech driver ----------------
static bool waitBusy(const sx1262Pins_t *c, uint32_t timeoutMs){
  uint32_t t0 = millis();
  while(digitalRead(c->busy)){
    if(millis() - t0 > timeoutMs){return false;}}
  return true;}

sx126x_hal_status_t sx126x_hal_write(const void *context, const uint8_t *command, const uint16_t command_length,
                                     const uint8_t *data, const uint16_t data_length){
  const sx1262Pins_t *c = (const sx1262Pins_t*)context;
  if(!waitBusy(c, 100UL)){return SX126X_HAL_STATUS_ERROR;}
  SPI.beginTransaction(SPISettings(SX1262_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(c->cs, LOW);
  for(uint16_t i = 0; i < command_length; i++){SPI.transfer(command[i]);}
  for(uint16_t i = 0; i < data_length; i++){SPI.transfer(data[i]);}
  digitalWrite(c->cs, HIGH);
  SPI.endTransaction();
  return SX126X_HAL_STATUS_OK;}

sx126x_hal_status_t sx126x_hal_read(const void *context, const uint8_t *command, const uint16_t command_length,
                                    uint8_t *data, const uint16_t data_length){
  const sx1262Pins_t *c = (const sx1262Pins_t*)context;
  if(!waitBusy(c, 100UL)){return SX126X_HAL_STATUS_ERROR;}
  SPI.beginTransaction(SPISettings(SX1262_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(c->cs, LOW);
  for(uint16_t i = 0; i < command_length; i++){SPI.transfer(command[i]);}
  for(uint16_t i = 0; i < data_length; i++){data[i] = SPI.transfer(0x00);}
  digitalWrite(c->cs, HIGH);
  SPI.endTransaction();
  return SX126X_HAL_STATUS_OK;}

sx126x_hal_status_t sx126x_hal_reset(const void *context){
  const sx1262Pins_t *c = (const sx1262Pins_t*)context;
  digitalWrite(c->rst, LOW);
  delay(2);
  digitalWrite(c->rst, HIGH);
  delay(10);
  return waitBusy(c, 200UL) ? SX126X_HAL_STATUS_OK : SX126X_HAL_STATUS_ERROR;}

sx126x_hal_status_t sx126x_hal_wakeup(const void *context){
  const sx1262Pins_t *c = (const sx1262Pins_t*)context;
  digitalWrite(c->cs, LOW);
  delayMicroseconds(200);
  digitalWrite(c->cs, HIGH);
  return waitBusy(c, 200UL) ? SX126X_HAL_STATUS_OK : SX126X_HAL_STATUS_ERROR;}

//---------------- radio settings ----------------
// DIO1 interrupt: the packet has finished transmitting (or timed out)
static void dio1ISR(void){
  digitalWrite(ctx.rxen, LOW);//antenna switch idle
  digitalWrite(ctx.txen, LOW);
  irqSeen = true;
  if(txDoneCallback != NULL){txDoneCallback();}}

static void calImage(float mhz){
  if(mhz > 900.0F){sx126x_cal_img_in_mhz(&ctx, 902, 928);}
  else if(mhz > 850.0F){sx126x_cal_img_in_mhz(&ctx, 863, 870);}
  else if(mhz > 770.0F){sx126x_cal_img_in_mhz(&ctx, 779, 787);}
  else if(mhz > 460.0F){sx126x_cal_img_in_mhz(&ctx, 470, 510);}
  else{sx126x_cal_img_in_mhz(&ctx, 430, 440);}}

static bool setFreq(float mhz){
  calImage(mhz);
  return sx126x_set_rf_freq(&ctx, (uint32_t)((double)mhz * 1000000.0 + 0.5)) == SX126X_STATUS_OK;}

// Semtech recommends this after configuring the PA: better TX resistance to antenna mismatch (register 0x08D8, bits 4:1 = 0xF)
static void txClampFix(void){
  uint8_t r = 0;
  if(sx126x_read_register(&ctx, 0x08D8, &r, 1) == SX126X_STATUS_OK){
    r |= 0x1E;
    sx126x_write_register(&ctx, 0x08D8, &r, 1);}}

static bool setPower(int8_t pwr){
  if(pwr > 22){pwr = 22;}//SX1262 limits
  if(pwr < -9){pwr = -9;}
  sx126x_pa_cfg_params_t pa;
  pa.device_sel = 0x00;//SX1262
  pa.pa_lut = 0x01;
  if(pwr > 20){pa.pa_duty_cycle = 0x04;pa.hp_max = 0x07;}
  else if(pwr > 17){pa.pa_duty_cycle = 0x03;pa.hp_max = 0x05;}
  else if(pwr > 14){pa.pa_duty_cycle = 0x02;pa.hp_max = 0x03;}
  else{pa.pa_duty_cycle = 0x02;pa.hp_max = 0x02;}
  if(sx126x_set_pa_cfg(&ctx, &pa) != SX126X_STATUS_OK){return false;}
  txClampFix();
  if(sx126x_set_ocp_value(&ctx, 0x38) != SX126X_STATUS_OK){return false;}//140mA
  return sx126x_set_tx_params(&ctx, pwr, SX126X_RAMP_200_US) == SX126X_STATUS_OK;}

static bool setPktParams(uint8_t len){
  sx126x_pkt_params_lora_t p;
  p.preamble_len_in_symb = SX1262_PREAMBLE;
  p.header_type = SX126X_LORA_PKT_EXPLICIT;
  p.pld_len_in_bytes = len;
  p.crc_is_on = true;
  p.invert_iq_is_on = false;
  return sx126x_set_lora_pkt_params(&ctx, &p) == SX126X_STATUS_OK;}

static bool wakeIfAsleep(void){
  if(!asleep){return true;}
  if(sx126x_hal_wakeup(&ctx) != SX126X_HAL_STATUS_OK){return false;}
  asleep = false;
  return true;}

static bool startTx(const uint8_t *data, uint8_t len){
  if(!wakeIfAsleep()){return false;}
  if(sx126x_set_standby(&ctx, SX126X_STANDBY_CFG_RC) != SX126X_STATUS_OK){return false;}
  if(!setPktParams(len)){return false;}
  if(sx126x_write_buffer(&ctx, 0, data, len) != SX126X_STATUS_OK){return false;}
  if(sx126x_clear_irq_status(&ctx, SX126X_IRQ_ALL) != SX126X_STATUS_OK){return false;}
  digitalWrite(ctx.rxen, LOW);
  digitalWrite(ctx.txen, HIGH);//antenna switch to transmit
  if(sx126x_set_tx(&ctx, 1000UL) != SX126X_STATUS_OK){//1 second safety timeout
    digitalWrite(ctx.txen, LOW);
    return false;}
  return true;}

//---------------- public interface ----------------
bool sx1262Init(uint8_t csPin, uint8_t rstPin, uint8_t busyPin, uint8_t dio1Pin, uint8_t rxenPin, uint8_t txenPin,
                float freqMHz, int8_t powerDbm, void (*txDoneCb)(void)){

  ctx.cs = csPin;ctx.rst = rstPin;ctx.busy = busyPin;ctx.dio1 = dio1Pin;ctx.rxen = rxenPin;ctx.txen = txenPin;
  txDoneCallback = txDoneCb;
  pinMode(ctx.cs, OUTPUT);digitalWrite(ctx.cs, HIGH);
  pinMode(ctx.rst, OUTPUT);digitalWrite(ctx.rst, HIGH);
  pinMode(ctx.busy, INPUT);
  pinMode(ctx.rxen, OUTPUT);digitalWrite(ctx.rxen, LOW);
  pinMode(ctx.txen, OUTPUT);digitalWrite(ctx.txen, LOW);
  pinMode(ctx.dio1, INPUT);
  SPI.begin();
  ready = false;
  asleep = false;

  //reset and confirm that the chip answers
  sx126x_chip_status_t chipStatus;
  if(sx126x_reset(&ctx) != SX126X_STATUS_OK ||
     sx126x_set_standby(&ctx, SX126X_STANDBY_CFG_RC) != SX126X_STATUS_OK ||
     sx126x_get_status(&ctx, &chipStatus) != SX126X_STATUS_OK ||
     chipStatus.chip_mode != SX126X_CHIP_MODE_STBY_RC){
    Serial.println(F("SX1262 not responding. Check power, SPI wires, NSS, NRST and BUSY pins"));
    return false;}

  //crystal or TCXO, then calibrate everything
  if(SX1262_USE_TCXO){
    sx126x_set_dio3_as_tcxo_ctrl(&ctx, SX1262_TCXO_VOLTAGE, 320UL);}//320 x 15.625us = 5ms to settle
  sx126x_clear_device_errors(&ctx);
  sx126x_cal(&ctx, SX126X_CAL_ALL);
  delay(10);
  sx126x_errors_mask_t devErrors = 0;
  sx126x_get_device_errors(&ctx, &devErrors);
  if(devErrors & SX126X_ERRORS_XOSC_START){
    Serial.println(F("SX1262 oscillator did not start. Check SX1262_USE_TCXO and SX1262_TCXO_VOLTAGE for this module"));
    return false;}

  //LoRa configuration, same as the SX127X driver
  sx126x_mod_params_lora_t mod;
  mod.sf = SX126X_LORA_SF7;
  mod.bw = SX126X_LORA_BW_125;
  mod.cr = SX126X_LORA_CR_4_5;
  mod.ldro = 0;
  bool ok = true;
  ok = ok && sx126x_set_reg_mode(&ctx, SX126X_REG_MODE_DCDC) == SX126X_STATUS_OK;
  ok = ok && sx126x_set_pkt_type(&ctx, SX126X_PKT_TYPE_LORA) == SX126X_STATUS_OK;
  ok = ok && setFreq(freqMHz);
  ok = ok && setPower(powerDbm);
  ok = ok && sx126x_set_buffer_base_address(&ctx, 0, 0) == SX126X_STATUS_OK;
  ok = ok && sx126x_set_lora_mod_params(&ctx, &mod) == SX126X_STATUS_OK;
  ok = ok && sx126x_set_lora_sync_word(&ctx, SX1262_SYNCWORD) == SX126X_STATUS_OK;
  ok = ok && setPktParams(32);
  ok = ok && sx126x_set_dio_irq_params(&ctx, SX126X_IRQ_TX_DONE | SX126X_IRQ_TIMEOUT,
                                       SX126X_IRQ_TX_DONE | SX126X_IRQ_TIMEOUT, 0, 0) == SX126X_STATUS_OK;
  ok = ok && sx126x_clear_irq_status(&ctx, SX126X_IRQ_ALL) == SX126X_STATUS_OK;
  if(!ok){
    Serial.println(F("SX1262 configuration failed"));
    return false;}

  attachInterrupt(digitalPinToInterrupt(ctx.dio1), dio1ISR, RISING);

  //optional wiring test of the DIO1 interrupt
  if(SX1262_DIO1_SELFTEST){
    uint8_t testByte = 0x55;
    irqSeen = false;
    bool started = startTx(&testByte, 1);
    uint32_t t0 = millis();
    while(!irqSeen && millis() - t0 < 300UL){delay(1);}
    if(!started || !irqSeen){
      Serial.println(F("SX1262 DIO1 interrupt not seen. Check the DIO1 wire (radioIRQ pin)"));
      detachInterrupt(digitalPinToInterrupt(ctx.dio1));
      return false;}}

  ready = true;
  Serial.println(F("SX1262 Radio OK!"));
  return true;}

bool sx1262SetFrequency(float freqMHz){
  if(!ready){return false;}
  if(!wakeIfAsleep()){return false;}
  if(sx126x_set_standby(&ctx, SX126X_STANDBY_CFG_RC) != SX126X_STATUS_OK){return false;}
  return setFreq(freqMHz);}

bool sx1262SetPower(int8_t powerDbm){
  if(!ready){return false;}
  if(!wakeIfAsleep()){return false;}
  if(sx126x_set_standby(&ctx, SX126X_STANDBY_CFG_RC) != SX126X_STATUS_OK){return false;}
  return setPower(powerDbm);}

bool sx1262Send(const uint8_t *data, uint8_t len){
  if(!ready){return false;}
  return startTx(data, len);}

void sx1262Sleep(void){
  if(!ready){return;}
  sx126x_set_sleep(&ctx, SX126X_SLEEP_CFG_WARM_START);
  asleep = true;}
