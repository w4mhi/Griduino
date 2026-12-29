#pragma once
// Tab5 replacement: there is no NeoPixel
#include <Arduino.h>
#define NEO_GRB    0
#define NEO_KHZ800 0
class Adafruit_NeoPixel {
public:
  Adafruit_NeoPixel(int count, int pin, int type) {}
  void begin() {}
  void clear() {}
  void show() {}
};
