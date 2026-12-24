// Sx1262Radio.h -- plain interface to the SX1262 LoRa radio (Semtech sx126x_driver 2.5.0 underneath).
// Basic types only, so it can be called from the flight computer's .ino tabs.
#pragma once
#include <stdint.h>

// Start the radio. txDoneCb is called from the DIO1 interrupt when a packet has finished sending.
bool sx1262Init(uint8_t csPin, uint8_t rstPin, uint8_t busyPin, uint8_t dio1Pin, uint8_t rxenPin, uint8_t txenPin,
                float freqMHz, int8_t powerDbm, void (*txDoneCb)(void));
bool sx1262SetFrequency(float freqMHz);
bool sx1262SetPower(int8_t powerDbm);
bool sx1262Send(const uint8_t *data, uint8_t len);   // non-blocking, returns once the packet has started
void sx1262Sleep(void);
