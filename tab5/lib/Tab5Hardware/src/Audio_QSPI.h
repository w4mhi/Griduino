#pragma once
// Tab5 replacement: plays Griduino's spoken-word WAV files (16-bit mono) on the speaker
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
  bool begin() { return true; }
  bool play(const char *filename);   // blocking: returns when playback is finished
  bool play(const String filename) { return play(filename.c_str()); }
  bool say(const char *text);   // letters and digits as one sound; returns immediately, false=file is missing
  bool getInfo(WaveInfo *pInfo, const char *filename);
};
