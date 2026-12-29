#pragma once
/*
  Tab5 replacement: the same functions, for a BMP180 or BMP085 barometer.

  Wiring:  ExtPort1, SDA-G0, SCL-G1, powered by 3V3. Never use 5V, the Tab5 is not made for it.
           Tested with Adafruit's 10-DOF board (product 1604).

  It may be missing: then isConnected() is false. It is found again when it is connected later.
*/
#include <Arduino.h>
#include <Wire.h>
#define BMP3XX_DEFAULT_ADDRESS 0x77

class Adafruit_BMP3XX {
public:
  bool begin_SPI(int cs) { return false; }
  bool begin_I2C(uint8_t address, TwoWire *wire);
  uint8_t chipID();
  bool isConnected();                    // not in the original library
  bool performReading();                 // all functions below do this too, when the last reading is old
  float readTemperature();               // Celsius
  float readPressure();                  // Pascals, 0=not connected
  float readAltitude(float seaLevel);    // meters, for a sea level pressure in hPa
};
