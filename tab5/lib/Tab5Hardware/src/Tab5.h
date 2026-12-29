#pragma once
/*
  File:     Tab5.h

  Purpose:  Board support for running Griduino on the M5Stack Tab5.
            M5Unified.h is deliberately NOT included here, because some of its
            names could collide with Griduino's own (Button, Rect, Point, ...).
*/
#include <Arduino.h>

void tab5Begin();                        // call first in setup(): power, screen, speaker, GPS pins
void tab5SetBacklight(int brightness);   // 0..255, or -1 to apply the present value again
void tab5Flush();                        // copy changed rows of Griduino's 320x240 image to the screen

void tab5StartSdCardCheck();   // Tab5SdCard.cpp
                               // for its results, see Tab5TrackFile.h

// Audio. tab5PlayPcm() takes ownership of a buffer from tab5AllocPcm() and returns immediately.
int16_t *tab5AllocPcm(size_t numSamples);
void tab5PlayPcm(int16_t *samples, size_t numSamples, uint32_t sampleRate);
bool tab5IsPcmPlaying();
void tab5StopPcm();
void tab5SetVolume(int percent);   // 0..99, same meaning as the DS1804 wiper position
