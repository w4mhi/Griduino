#pragma once   // Please format this file with clang before check-in to GitHub
/*
  File:     view_tab5_boot.h

  Purpose:  Startup animation of the M5Stack Tab5, in place of ViewScreen1.
            It draws the same logo, a letter G within a grid square, from the same points,
            but smooth and in the colors of the Home screen. Tab5Home.cpp does the drawing.
*/

#include "view_tab5_page.h"
#include "view_screen1.h"   // the strokes of the letter G

class ViewTab5Boot : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  void startScreen() override {
    updates = 0;
    tab5ShowHome();

    // The strokes are stored from the end to the beginning.
    // Join those without a sharp corner, so they can be smoothed together.
    int count = 0;
    int lengths[3];
    add(stroke7, elements7, count);
    add(stroke6, elements6, count);
    add(stroke5, elements5, count);
    add(stroke4, elements4, count);
    add(stroke3, elements3, count);
    lengths[0] = count;
    add(stroke2, elements2, count);
    lengths[1] = count - lengths[0];
    add(stroke1, elements1, count);
    lengths[2] = count - lengths[0] - lengths[1];

    HomeTrackPoint smooth[MAX_POINTS];
    int first = 0;
    for (int length : lengths) {
      for (int ii = 0; ii < length; ii++) {
        int reach = min(4, min(ii, length - 1 - ii));   // average of the neighbors, but keep both ends
        float x = 0, y = 0;
        for (int jj = ii - reach; jj <= ii + reach; jj++) {
          x += points[first + jj].x;
          y += points[first + jj].y;
        }
        smooth[first + ii] = {x / (2 * reach + 1), y / (2 * reach + 1)};
      }
      first += length;
    }
    tab5PlayBoot(smooth, lengths, 3, PROGRAM_TITLE, PROGRAM_VERSION);
  }

  void updateScreen() override {
    // At startup, setup() opens the Home screen when it is ready.
    // When started by a USB command, we do that here.
    if (++updates > 1) {
      viewMgr.showView(GRID_VIEW);
    }
  }
  void redraw(bool force) override {}

protected:
  static const int MAX_POINTS = elements1 + elements2 + elements3 + elements4 + elements5 + elements6 + elements7;
  HomeTrackPoint points[MAX_POINTS];
  int updates = 0;

  void add(const Route stroke[], int length, int &count) {
    for (int ii = length - 1; ii >= 0; ii--) {
      points[count++] = {160.0f + 3.0f * stroke[ii].x, 3.0f * stroke[ii].y};   // 320x240 to 1280x720
    }
  }
};
