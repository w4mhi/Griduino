#pragma once
// Tab5 replacement: no barometer is connected yet, so begin() reports "not found".
// When one is added, delete this file, add the real library to platformio.ini,
// and set HAS_BAROMETER to 1 in hardware.h
#include <Arduino.h>
#include <Wire.h>
#define BMP3XX_DEFAULT_ADDRESS 0x77
class Adafruit_BMP3XX {
public:
  bool begin_SPI(int cs) { return false; }
  bool begin_I2C(uint8_t address, TwoWire *wire) { return false; }
  uint8_t chipID() { return 0; }
  bool performReading() { return false; }
  float readTemperature() { return 0; }
  float readPressure() { return 0; }
  float readAltitude(float seaLevel) { return 0; }
};
