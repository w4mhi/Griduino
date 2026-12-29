#pragma once
// Tab5 replacement: same interface as Griduino's resistive touch library, using the capacitive screen
#include <Arduino.h>

class ScreenPoint {
public:
  int16_t x = 0, y = 0;
};

class Resistive_Touch_Screen {
public:
  Resistive_Touch_Screen(int xp, int yp, int xm, int ym, int ohms) {}
  void setScreenSize(int width, int height) {}
  void setResistanceRange(int xMin, int xMax, int yMin, int yMax, int ohms) {}
  void setThreshhold(int start, int end) {}

  // true once at the start of each touch
  bool newScreenTap(ScreenPoint *pPoint, int orientation);
};
