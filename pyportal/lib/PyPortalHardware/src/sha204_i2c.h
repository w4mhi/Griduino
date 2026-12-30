#pragma once
// PyPortal replacement: there is no ATSHA204 chip, so report "no answer"
#include <Arduino.h>
#define SWI_FUNCTION_RETCODE_SUCCESS 0
class atsha204Class {
public:
  int simpleWakeup() { return -1; }
  int simpleGetSerialNumber(uint8_t *serial) { return -1; }
  int simpleSleep() { return 0; }
};
