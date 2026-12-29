#pragma once
// Tab5 replacement: the volume control sets the Tab5's speaker volume
#include "Tab5.h"
#define DS1804_TEN 10000
class DS1804 {
public:
  DS1804(byte cs, byte inc, byte ud, unsigned long maxResistance) {}
  void lock() {}
  void unlock() {}
  void setToZero() { setWiperPosition(0); }
  byte setWiperPosition(byte position) {   // 0..99
    wiper = position;
    tab5SetVolume(position);
    return wiper;
  }
  byte getWiperPosition() { return wiper; }

private:
  byte wiper = 0;
};
