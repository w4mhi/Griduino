#pragma once
// Adafruit PyPortal: there is no volume chip, so the volume is applied to each audio sample
#include <Arduino.h>

extern volatile int32_t pyportalVolume;   // 0..99, same range as the Feather's volume chip

// input and output: distance from the DAC's midpoint. Safe to call from an interrupt.
inline int32_t pyportalScale(int32_t sample) { return sample * pyportalVolume / 99; }
