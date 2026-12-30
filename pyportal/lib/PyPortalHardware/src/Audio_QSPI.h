#pragma once
// PyPortal replacement: plays Griduino's spoken-word WAV files (16-bit mono) with software volume
#include <Arduino.h>

struct WaveInfo {
  char filename[32];
  int filesize;
  int samplesPerSec;
  int bytesPerSample;
  int numSamples;
  int holdtime;
};

class AudioQSPI {
public:
  bool begin();
  bool play(const char *filename);   // blocking: returns when playback is finished
  bool play(const String filename) { return play(filename.c_str()); }
  bool getInfo(WaveInfo *pInfo, const char *filename);
};
