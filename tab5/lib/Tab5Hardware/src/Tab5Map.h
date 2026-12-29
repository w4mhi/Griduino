#pragma once
/*
  File:     Tab5Map.h

  Purpose:  Map picture for the background of the Map view, drawn from a PMTiles file
            in the folder /maps of the SD card. It holds vector tiles in the OpenMapTiles layout.
            The present grid square is in the middle, with parts of the adjacent ones around it.

  How:      The view says which grid it wants. The background task in Tab5SdCard.cpp reads the tiles,
            then another task draws them. The picture stays in memory, so the card may be removed.
*/
#include <Arduino.h>

static const int MAP_W = 1104, MAP_H = 720;                                  // the whole picture
static const int GRID_X = 232, GRID_Y = 172, GRID_W = 640, GRID_H = 394;   // the present grid square within it

void tab5MapEnable(bool on);
void tab5MapWant(int west, int north);           // upper left corner of the grid square, degrees
bool tab5MapExpected();                          // we have it, or it is being made
int tab5MapVersion();                            // changes with each new picture, 0=not available
bool tab5MapCopy(uint16_t *pixels, int pixelsPerRow, bool night);   // false=not available

// for Tab5SdCard.cpp only
bool tab5MapNeeded();
void tab5MapLoad(const char *drive);   // the card must be mounted at this FatFs drive, such as "0:"
void tab5MapNewCard();                 // try again, it may have a map
void tab5WakeSdCardTask();             // in Tab5SdCard.cpp
