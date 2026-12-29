#pragma once
/*
  File:     Tab5Home.h

  Purpose:  Draws the full-size Home screen (Grid, Countdown and Map views) and the
            button column that is always visible at the right.
            This file knows nothing about GPS or settings: view_tab5_home.h decides
            what to show, and passes it here as ready-made text.
*/
#include <Arduino.h>

enum HomeMode { HOME_GRID = 0,
                HOME_COUNTDOWN,
                HOME_MAP,
                numHomeModes };
enum HomeGps { HOME_NEVER = 0,   // no position has ever been received
               HOME_LOST,        // showing the last known position
               HOME_PARKED,
               HOME_MOVING };
enum HomeSide { NORTH = 0,
                EAST,
                SOUTH,
                WEST };
enum HomeButton { BTN_NONE = -1,
                  BTN_HOME,
                  BTN_MODE,
                  BTN_TOOLS,
                  BTN_NIGHT };

struct HomeTrackPoint {
  float x, y;   // position in the grid square, 0..1 from its upper left corner
};

struct HomeData {
  int mode;               // HomeMode
  int gps;                // HomeGps
  char status[32];        // "9 satellites"
  bool warnStatus;        // show it in the warning color
  char clock[12];         // "17:24 UTC"
  int sdCard;             // SdState
  char grid4[5];          // "CN87"
  char grid6[3];          // "us"
  char position[28];      // "47.7530, -122.2800"
  char lastSeen[12];      // "16:51 UTC", or empty
  char name[4][5];        // neighbor grids, by HomeSide
  char distance[4][8];    // distance to each grid line, by HomeSide
  char unit[4];           // "mi" or "km"
  char speed[12];         // "55 mph"
  int side;               // the line that is next (or nearest, when parked)
  char eta[8], etaUnit[4];   // "19" "min"
  float x, y;             // our position in the grid square, 0..1
  float heading;          // degrees
  bool mapExpected;       // make room for the map picture
  int mapVersion;         // changes when there is another one, 0=none
};

void tab5SetBacklight(int brightness);   // Tab5.cpp
void tab5SetNight(bool night);   // colors for Home, buttons and the older screens
void tab5PlayBoot(const HomeTrackPoint *path, const int *strokeLengths, int numStrokes, const char *title, const char *version);   // path in pixels
void tab5ShowHome();             // Home takes over the screen
bool tab5IsImageShown();
void tab5ShowImage();            // the older 320x240 screens take over
void tab5DrawHome(const HomeData &data, const HomeTrackPoint *track, int trackLength);
void tab5DrawButtons(bool homeActive, int mode);
bool tab5ButtonsLost();   // true=the screen was erased, so draw them again
int tab5TakeButton();   // returns HomeButton that was tapped, once
