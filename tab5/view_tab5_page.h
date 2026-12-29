#pragma once   // Please format this file with clang before check-in to GitHub
/*
  File:     view_tab5_page.h

  Purpose:  Base class of all full-size screens on the M5Stack Tab5, with the parts
            they have in common: title, buttons, choices, and "are you sure?".
            A derived class describes its page in build(), and responds in tapped().
*/

#include <Tab5Home.h>
#include <Tab5Page.h>
#include <Tab5TrackFile.h>
#include "constants.h"        // Griduino constants and colors
#include "logger.h"           // conditional printing to Serial port
#include "grid_helper.h"      // lat/long conversion routines
#include "model_gps.h"        // Model of a GPS for model-view-controller
#include "cfg_units.h"        // config english/metric
#include "view.h"             // Base class for all views
#include "view_manager.h"     // decides which view to show next

// ========== extern ===========================================
extern Model *model;            // "model" portion of model-view-controller
extern Grids grid;              // grid_helper.h
extern ViewCfgUnits cfgUnits;   // English/Metric
extern int fGetDataSource();    // Griduino.ino

// ========== class ViewTab5 ===================================
class ViewTab5 : public View {
public:
  ViewTab5(Adafruit_ILI9341 *vtft, int vid)   // ctor
      : View{vtft, vid} {
    background = ILI9341_BLACK;
    nextPage   = firstPage;
    firstPage  = this;
  }

  // is this one of the full-size screens? returns nullptr if not
  static ViewTab5 *find(const View *view) {
    for (ViewTab5 *page = firstPage; page; page = page->nextPage) {
      if (page == view) {
        return page;
      }
    }
    return nullptr;
  }

  void startScreen() override {
    question = nullptr;
    tab5ShowHome();
    redraw(true);
    tab5DrawButtons(false, homeMode);
  }
  void updateScreen() override {
    redraw(false);
  }
  bool onTouch(Point touch) override {
    return true;   // never reached: these screens receive tapped() instead
  }

  virtual void redraw(bool force) {
    if (tab5PageBegin()) {
      if (question) {
        buildQuestion();
      } else {
        build();
      }
      tab5PageEnd(force);
    }
  }

  void handleTap(int id) {
    if (question) {
      int answer = (id == ID_YES) ? questionID : 0;
      question   = nullptr;
      if (answer) {
        confirmed(answer);
      }
    } else {
      tapped(id);
    }
    if (viewMgr.current() == this) {
      redraw(false);   // show the result
    }
  }

  static int homeMode;   // shown on the Mode button

protected:
  virtual void build() {}               // describe the page
  virtual void tapped(int id) {}        // a button on this page was tapped
  virtual void confirmed(int id) {}     // the answer to ask() was yes

  // ---------- "are you sure?" ----------
  // The buttons are not where the finger was, so tapping twice does no harm.
  void ask(int id, const char *title, const char *line1, const char *line2, const char *yes) {
    questionID   = id;
    question     = title;
    questionText = line1;
    questionMore = line2;
    questionYes  = yes;
  }

  // ---------- building blocks ----------
  void title(const char *text) {
    tab5PageText(PF_B52, PC_INK, 24, 14, text);
    char clock[12];
    if (timeStatus() == timeNotSet) {
      strcpy(clock, "--:-- UTC");
    } else {
      snprintf(clock, sizeof(clock), "%02d:%02d UTC", hour(), minute());
    }
    tab5PageText(PF_R36, PC_SOFT, 1080, 24, clock, PA_RIGHT);
    const int card = tab5SdState();
    tab5PageText(PF_R36, tab5SdColor(card), 872, 24, tab5SdText(card), PA_RIGHT);
  }

  // a button; the text of a selected one is black on a bright background
  void button(int id, int x, int y, int w, int h, const char *text, bool selected = false, bool enabled = true) {
    tab5PageBox(selected ? PC_KEY : PC_BUTTON, x, y, w, h);
    const bool narrow = (w < 180);
    tab5PageText(narrow ? PF_R36 : PF_R40, selected ? PC_BLACK : enabled ? PC_INK : PC_LINE, x + w / 2, y + h / 2 - (narrow ? 18 : 20), text, PA_CENTER);
    if (enabled) {
      tab5PageTouchArea(id, x, y, w, h);
    }
  }

  // a dial with an arrow; degrees < 0 hides the arrow
  void dial(int x, int y, int radius, float degrees) {
    tab5PageRing(PC_LINE, x, y, radius);
    const char *names[4] = {"N", "E", "S", "W"};
    const int inside     = radius - 34;
    for (int ii = 0; ii < 4; ii++) {
      int xx = x + ((ii == 1) ? inside : (ii == 3) ? -inside : 0);
      int yy = y + ((ii == 2) ? inside : (ii == 0) ? -inside : 0);
      tab5PageText(PF_B40, (ii == 0) ? PC_KEY : PC_SOFT, xx, yy - 20, names[ii], PA_CENTER);
    }
    if (degrees >= 0) {
      float a = degrees * radiansPerDegree;
      float r = radius * 0.62;
      auto px = [&](float u, float v) { return (int)lroundf(x + r * (u * cosf(a) - v * sinf(a))); };
      auto py = [&](float u, float v) { return (int)lroundf(y + r * (u * sinf(a) + v * cosf(a))); };
      tab5PageTriangle(PC_NUMBER, px(0, -1), py(0, -1), px(0.6, 0.85), py(0.6, 0.85), px(0, 0.5), py(0, 0.5));
      tab5PageTriangle(PC_NUMBER, px(0, -1), py(0, -1), px(-0.6, 0.85), py(-0.6, 0.85), px(0, 0.5), py(0, 0.5));
    }
  }

  // ---------- values ----------
  static bool hasFix() { return model->gHaveGPSfix; }
  static bool isMoving() { return hasFix() && model->gSpeed >= MOVING_MPH; }
  static float speed() { return cfgUnits.isMetric ? model->gSpeed / milesPerKm : model->gSpeed; }
  static const char *speedUnit() { return cfgUnits.isMetric ? "km/h" : "mph"; }
  static const char *distanceUnit() { return cfgUnits.isMetric ? "km" : "mi"; }
  static float altitude() { return cfgUnits.isMetric ? model->gAltitude : model->gAltitude * feetPerMeters; }
  static const char *altitudeUnit() { return cfgUnits.isMetric ? "m" : "ft"; }
  static bool hasPosition() { return !(model->gLatitude == 0.0 && model->gLongitude == 0.0); }   // now, or in the past

  static const char *directionName(float degrees) {
    static const char *names[8] = {"north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
    return names[((int)lroundf(degrees / 45.0) % 8 + 8) % 8];
  }

  static constexpr float MOVING_MPH = 3.0;   // slower than this is only GPS noise

private:
  enum { ID_NO  = 9001,
         ID_YES = 9002 };
  static ViewTab5 *firstPage;
  ViewTab5 *nextPage;

  const char *question = nullptr;   // not null=waiting for an answer
  const char *questionText, *questionMore, *questionYes;
  int questionID;

  void buildQuestion() {
    title(question);
    tab5PageText(PF_R52, PC_INK, 48, 190, questionText);
    tab5PageText(PF_R52, PC_SOFT, 48, 270, questionMore);
    button(ID_NO, 48, 420, 480, 140, "Cancel");
    tab5PageBox(PC_WARN, 576, 420, 480, 140);
    tab5PageText(PF_B40, PC_BLACK, 816, 470, questionYes, PA_CENTER);
    tab5PageTouchArea(ID_YES, 576, 420, 480, 140);
  }
};   // end class ViewTab5

ViewTab5 *ViewTab5::firstPage = nullptr;
int ViewTab5::homeMode        = HOME_GRID;
