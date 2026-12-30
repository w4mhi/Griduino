#pragma once
// PyPortal replacement: the volume control sets the software volume
#include "PyPortal.h"
#define DS1804_TEN 10000
class DS1804 {
public:
  DS1804(byte cs, byte inc, byte ud, unsigned long maxResistance) {}
  void lock() {}
  void unlock() {}
  void setToZero() { setWiperPosition(0); }
  byte setWiperPosition(byte position) {   // 0..99
    pyportalVolume = min(position, (byte)99);
    return pyportalVolume;
  }
  byte getWiperPosition() { return pyportalVolume; }
};
