#pragma once
/*
  File:     Tab5TrackFile.h

  Purpose:  Saves the track to the microSD card as KML files, which Google Earth can open.
            There is one file for each day: /Griduino/2026-12-29.kml
            New points are added to it. Files that were not made by Griduino are left alone.
            All work is done by the background task in Tab5SdCard.cpp.
*/
#include <Arduino.h>

struct TrackPoint {
  uint32_t time;   // UTC, seconds since 1970
  double lat, lng;
  float speed;       // mph
  float direction;   // degrees
  float altitude;    // meters
  uint8_t satellites;
  bool newLine;   // don't draw a line from the previous point: power or signal was lost
  char grid6[7];
};

enum SdState { SD_NONE = 0,
               SD_IN,        // safe to remove
               SD_SAVING,    // not safe to remove
               SD_FAILED,    // the last save has failed
               SD_READING };  // reading the map, not safe to remove

enum TrackResult { TRACK_NOT_YET = 0,   // nothing was saved since startup, or since the card was inserted
                   TRACK_SAVED,
                   TRACK_NO_CARD,
                   TRACK_NOT_FAT32,      // the card has another format, or none
                   TRACK_WRITE_ERROR };  // card is full, write-protected, defective or was removed

struct TrackStatus {
  TrackResult result;
  uint32_t savedAt;     // UTC
  int added;            // number of points in the last save
  char filename[32];    // "2026-12-29.kml"
};

SdState tab5SdState();
TrackStatus tab5TrackStatus();
uint32_t tab5TrackSavedUpTo();   // time of the newest point on this card, 0=unknown

// Returns immediately. Takes ownership of points, which must come from ps_malloc().
// false=still busy, or no card; then the points are released and should be offered again later
bool tab5SaveTrack(TrackPoint *points, int count, int timeZone, uint32_t timeNow);

// for Tab5SdCard.cpp only: the card must be ready for use at this folder
TrackResult tab5WriteTrackFiles(const char *root, const TrackPoint *points, int count, int timeZone, TrackStatus *status);
