#pragma once
// Tab5 replacement: ESP32-P4 task watchdog, reporting reset causes as SAMD51 RCAUSE bits
#include <Arduino.h>
class Tab5Watchdog {
public:
  int enable(int periodMs);   // returns actual period, or 0=failed
  void disable();
  void reset();
  bool isRunning() { return running; }
  uint8_t resetCause();

private:
  bool running = false;
};
extern Tab5Watchdog Watchdog;

// memory that keeps its contents through a reset, but not through a power cycle
extern uint32_t tab5BackupRam[8];
#define BKUPRAM_ADDR (tab5BackupRam)
