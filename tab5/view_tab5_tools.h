#pragma once   // Please format this file with clang before check-in to GitHub
/*
  File:     view_tab5_tools.h

  Purpose:  The Tools page of the M5Stack Tab5, and the tools it opens:
            Compass, Time, Satellites, Altitude, Grid size, Ten-mile alert.
*/

#include "view_tab5_page.h"         // base class
#include "view_tab5_track.h"        // save to the SD card
#include "view_sat_count.h"         // history of satellites
#include "view_ten_mile_alert.h"    // starting point
#include "cfg_volume.h"             // volume, for the summary

// ========== extern ===========================================
extern ViewSatCount satCountView;
extern ViewTenMileAlert tenMileAlertView;
extern ViewVolume volumeView;

// The pages use the settings and functions of the original views,
// so both versions of Griduino behave the same and share the same files.
struct Tab5Access {
  static double startLat() { return tenMileAlertView.startLat; }
  static double startLong() { return tenMileAlertView.startLong; }
  static void setStart() { tenMileAlertView.setStartingPoint(); }
  static void loadStart() {   // reading the file is slow, so only once
    static bool loaded = false;
    if (!loaded) {
      loaded = true;
      tenMileAlertView.loadConfig();
    }
  }

  static int volumeLevel() { return volumeView.gVolIndex; }
  static bool isMuted() { return volumeView.gMute; }
  static void volumeUp() { volumeView.volumeUp(); }
  static void volumeDown() { volumeView.volumeDown(); }
  static void toggleMute() { volumeView.volumeMute(); }
  static void saveVolume() { volumeView.saveConfig(); }

  // the rest is in view_tab5_settings.h
  static int announceType();   // 0=Morse, 1=speech, 2=silent
  static void setAnnounceType(int type);
  static void set4Digits(bool on);
  static void setMetric(bool on);
  static void setSimulator(bool on);
  static bool isNmea();
  static void setNmea(bool on);
  static bool isFlipped();
  static void setFlipped(bool on);
  static void clearTrack();
  static void reformat();
};

// distance with a sensible number of digits
static void tab5Distance(char *result, int maxlen, float distance) {
  floatToCharArray(result, maxlen, distance, (distance < 9.995) ? 2 : (distance < 99.95) ? 1 : 0);
}

// ========== class ViewTab5Tools ==============================
class ViewTab5Tools : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  void startScreen() override {
    Tab5Access::loadStart();   // for the ten-mile alert
    ViewTab5::startScreen();
  }

protected:
  void tile(int column, int row, int viewID, const char *name, const char *value, bool live = true) {
    const int w = 341, h = 190, gap = 16;
    int x = 24 + column * (w + gap);
    int y = 96 + row * (h + gap);
    tab5PageBox(PC_BUTTON, x, y, w, h);
    tab5PageText(PF_R40, PC_INK, x + 24, y + 30, name);
    tab5PageText(PF_B52, live ? PC_NUMBER : PC_SOFT, x + 24, y + 98, value);
    tab5PageTouchArea(viewID, x, y, w, h);
  }

  void build() override {
    char s[48], number[12];
    title("Tools");

    if (isMoving()) {
      snprintf(s, sizeof(s), "%d %s", (int)lroundf(speed()), speedUnit());
    } else {
      strcpy(s, hasFix() ? "Parked" : "No position");
    }
    tile(0, 0, COMPASS_VIEW, "Compass", s, hasFix());

    if (timeStatus() == timeNotSet) {
      strcpy(s, "--:--");
    } else {
      time_t local = now() + model->gTimeZone * SECS_PER_HOUR;
      snprintf(s, sizeof(s), "%02d:%02d local", hour(local), minute(local));
    }
    tile(1, 0, TIME_VIEW, "Time", s, timeStatus() != timeNotSet);

    snprintf(s, sizeof(s), "%d in use", model->gSatellites);
    tile(2, 0, SAT_COUNT_VIEW, "Satellites", s, hasFix());

    if (hasFix()) {
      snprintf(s, sizeof(s), "%d %s", (int)lroundf(altitude()), altitudeUnit());
    } else {
      strcpy(s, "No position");
    }
    tile(0, 1, ALTIMETER_VIEW, "Altitude", s, hasFix());

    if (hasPosition()) {
      double north = grid.nextGridLineNorth(model->gLatitude);
      snprintf(s, sizeof(s), "%d x %d %s",
               (int)lround(grid.calcDistanceLong(model->gLatitude, 0.0, gridWidthDegrees, cfgUnits.isMetric)),
               (int)lround(grid.calcDistanceLat(north, north - gridHeightDegrees, cfgUnits.isMetric)), distanceUnit());
    } else {
      strcpy(s, "No position");
    }
    tile(1, 1, STATUS_VIEW, "Grid size", s, hasFix());

    if (hasFix()) {
      tab5Distance(number, sizeof(number), grid.calcDistance(Tab5Access::startLat(), Tab5Access::startLong(), model->gLatitude, model->gLongitude, cfgUnits.isMetric));
      snprintf(s, sizeof(s), "%s %s", number, distanceUnit());
    } else {
      strcpy(s, "No position");
    }
    tile(2, 1, TEN_MILE_ALERT_VIEW, "Ten-mile alert", s, hasFix());

    if (Tab5Access::isMuted()) {
      strcpy(s, "Muted");
    } else {
      snprintf(s, sizeof(s), "Volume %d", Tab5Access::volumeLevel());
    }
#if HAS_BAROMETER
#warning "The Tools page has no room yet for a Barometer tile (BARO_VIEW)"
#endif
    tile(1, 2, CFG_VOLUME, "Settings", s);

    const SdState card = tab5SdState();
    tile(0, 2, TRACK_VIEW, "Save track", ViewTab5Track::summary(s, sizeof(s)), card == SD_IN || card == SD_SAVING);
    tile(2, 2, MAINTENANCE_VIEW, "Maintenance", PROGRAM_VERSION, false);
  }

  void tapped(int id) override {
    viewMgr.showView(id);   // each tile has the ID of its view
  }
};

// ========== class ViewTab5Compass ============================
class ViewTab5Compass : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

protected:
  void build() override {
    char s[48];
    title("Compass");

    if (hasFix()) {
      snprintf(s, sizeof(s), "%d", isMoving() ? (int)lroundf(speed()) : 0);
    } else {
      strcpy(s, "--");
    }
    int used = tab5PageText(PF_B270, hasFix() ? PC_NUMBER : PC_SOFT, 40, 120, s);
    tab5PageText(PF_R52, PC_SOFT, 40 + used + 20, 298, speedUnit());

    if (isMoving()) {
      snprintf(s, sizeof(s), "%d degrees, %s", (int)lroundf(model->gAngle) % 360, directionName(model->gAngle));
    } else {
      strcpy(s, hasFix() ? "Parked" : "Waiting for GPS position");
    }
    tab5PageText(PF_R52, PC_INK, 48, 410, s);
    dial(870, 300, 190, isMoving() ? model->gAngle : -1);

    if (hasPosition()) {
      char grid6[7], sLat[12], sLng[12];
      grid.calcLocator(grid6, model->gLatitude, model->gLongitude, 6);
      tab5PageText(PF_B96, hasFix() ? PC_KEY : PC_SOFT, 48, 560, grid6);
      if (hasFix()) {
        floatToCharArray(sLat, sizeof(sLat), model->gLatitude, 4);
        floatToCharArray(sLng, sizeof(sLng), model->gLongitude, 4);
        snprintf(s, sizeof(s), "%s, %s", sLat, sLng);
        tab5PageText(PF_R40, PC_SOFT, 1056, 602, s, PA_RIGHT);
      }
    }
  }
};

// ========== class ViewTab5Time ===============================
class ViewTab5Time : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  void endScreen() override {
    if (zoneChanged) {
      model->save();   // slow, so not on every tap
      zoneChanged = false;
    }
  }

protected:
  enum { ID_LATER = 1,
         ID_EARLIER };
  bool zoneChanged = false;

  void build() override {
    char s[32];
    bool known = (timeStatus() != timeNotSet);
    title("Time");

    time_t utc = now();
    if (known) {
      snprintf(s, sizeof(s), "%02d:%02d", hour(utc), minute(utc));
    } else {
      strcpy(s, "--:--");
    }
    int used = tab5PageText(PF_B270, known ? PC_NUMBER : PC_SOFT, 40, 110, s);
    if (known) {
      snprintf(s, sizeof(s), "%02d", second(utc));
      tab5PageText(PF_B140, PC_NUMBER, 40 + used + 30, 220, s);
      snprintf(s, sizeof(s), "UTC, %s %d, %d", monthShortStr(month(utc)), day(utc), year(utc));
    } else {
      strcpy(s, "UTC, waiting for GPS");
    }
    tab5PageText(PF_R52, PC_SOFT, 48, 390, s);

    tab5PageLine(PC_LINE, 48, 500, 1056, 500);
    if (known) {
      time_t local = utc + model->gTimeZone * SECS_PER_HOUR;
      snprintf(s, sizeof(s), "%02d:%02d", hour(local), minute(local));
    } else {
      strcpy(s, "--:--");
    }
    tab5PageText(PF_R40, PC_SOFT, 48, 526, "Local time");
    tab5PageText(PF_B96, known ? PC_KEY : PC_SOFT, 48, 584, s);

    snprintf(s, sizeof(s), "UTC%+d", model->gTimeZone);
    button(ID_EARLIER, 560, 550, 130, 130, "");
    tab5PageBox(PC_INK, 600, 611, 50, 8, 0);
    tab5PageText(PF_B52, PC_INK, 808, 590, s, PA_CENTER);
    button(ID_LATER, 926, 550, 130, 130, "");
    tab5PageBox(PC_INK, 966, 611, 50, 8, 0);
    tab5PageBox(PC_INK, 987, 590, 8, 50, 0);
  }

  void tapped(int id) override {
    if (id == ID_LATER) {
      model->timeZonePlus();
    } else {
      model->timeZoneMinus();
    }
    zoneChanged = true;
  }
};

// ========== class ViewTab5Satellites =========================
class ViewTab5Satellites : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

protected:
  static int quality(int numSats) { return (numSats <= 1) ? PC_WARN : (numSats <= 3) ? PC_NUMBER : PC_KEY; }

  void build() override {
    char s[32];
    title("Satellites");
    snprintf(s, sizeof(s), "%d", model->gSatellites);
    int used = tab5PageText(PF_B270, quality(model->gSatellites), 40, 100, s);
    tab5PageText(PF_R52, PC_SOFT, 40 + used + 24, 278, "in use");
    tab5PageText(PF_B52, hasFix() ? PC_KEY : PC_WARN, 1056, 150, hasFix() ? "Position found" : "Searching", PA_RIGHT);
    if (!hasFix()) {
      tab5PageText(PF_R40, PC_SOFT, 1056, 220, "A position needs at least 3", PA_RIGHT);
    }

    // history, oldest at the left
    const int x0 = 48, barStep = 53, bottom = 660, unit = 14;   // unit = height of one satellite
    tab5PageLine(PC_LINE, x0, bottom, 1056, bottom);
    int bar = 0;
    for (auto it = satCountView.cbSats.begin(); it != satCountView.cbSats.end(); ++it, ++bar) {
      satCountItem item = *it;
      int x             = x0 + bar * barStep;
      int height        = min(item.numSats, 14) * unit;
      if (height > 0) {
        tab5PageBox(quality(item.numSats), x + 4, bottom - height, barStep - 8, height, 0);
      }
      snprintf(s, sizeof(s), "%d", item.numSats);
      tab5PageText(PF_R28, PC_INK, x + barStep / 2, bottom - height - 32, s, PA_CENTER);
      if (bar % 3 == 0) {
        snprintf(s, sizeof(s), "%02d:%02d", hour(item.tm), minute(item.tm));
        tab5PageText(PF_R28, PC_SOFT, x, bottom + 14, s);
      }
    }
    if (bar == 0) {
      tab5PageText(PF_R40, PC_SOFT, x0, 560, "A new bar appears every 30 seconds.");
    }
  }
};

// ========== class ViewTab5Altitude ===========================
class ViewTab5Altitude : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

protected:
  void build() override {
    char s[32];
    title("Altitude");
    if (hasFix()) {
      snprintf(s, sizeof(s), "%d", (int)lroundf(altitude()));
      int used = tab5PageText(PF_B270, PC_NUMBER, 40, 170, s);
      tab5PageText(PF_R52, PC_SOFT, 40 + used + 24, 348, altitudeUnit());
      if (cfgUnits.isMetric) {
        snprintf(s, sizeof(s), "%d ft", (int)lroundf(model->gAltitude * feetPerMeters));
      } else {
        snprintf(s, sizeof(s), "%d m", (int)lroundf(model->gAltitude));
      }
      tab5PageText(PF_R52, PC_INK, 48, 460, s);
    } else {
      tab5PageText(PF_B270, PC_SOFT, 40, 170, "--");
      tab5PageText(PF_R52, PC_INK, 48, 460, "Waiting for GPS position");
    }
    tab5PageText(PF_R40, PC_SOFT, 48, 620, "Measured by GPS. No barometer is connected.");
  }
};

// ========== class ViewTab5GridSize ===========================
class ViewTab5GridSize : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

protected:
  void square(int x, int font, const char *name, double degreesWide, double degreesHigh) {
    const int w = 472, h = 320, y = 130;
    const int offset = (font == PF_B140) ? 70 : 48;
    char number[12], s[32];
    tab5PageFrame(PC_LINE, x, y, w, h);
    tab5PageText(font, hasFix() ? PC_KEY : PC_SOFT, x + w / 2, y + h / 2 - offset, name, PA_CENTER);
    tab5Distance(number, sizeof(number), grid.calcDistanceLong(model->gLatitude, 0.0, degreesWide, cfgUnits.isMetric));
    snprintf(s, sizeof(s), "%s %s wide", number, distanceUnit());
    tab5PageText(PF_B52, PC_NUMBER, x, y + h + 40, s);
    tab5Distance(number, sizeof(number), grid.calcDistanceLat(0.0, degreesHigh, cfgUnits.isMetric));
    snprintf(s, sizeof(s), "%s %s high", number, distanceUnit());
    tab5PageText(PF_B52, PC_NUMBER, x, y + h + 110, s);
  }

  void build() override {
    title("Grid size");
    if (!hasPosition()) {
      tab5PageText(PF_R52, PC_INK, 48, 300, "Waiting for the first GPS position");
      return;
    }
    char name[7];
    grid.calcLocator(name, model->gLatitude, model->gLongitude, 4);
    square(48, PF_B140, name, gridWidthDegrees, gridHeightDegrees);
    grid.calcLocator(name, model->gLatitude, model->gLongitude, 6);
    square(584, PF_B96, name, gridWidthDegrees / 24.0, gridHeightDegrees / 24.0);
    tab5PageText(PF_R40, PC_SOFT, 48, 654, "Grids get narrower toward the poles.");
  }
};

// ========== class ViewTab5TenMile ============================
class ViewTab5TenMile : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  void startScreen() override {
    Tab5Access::loadStart();
    ViewTab5::startScreen();
  }

protected:
  enum { ID_SET = 1 };

  void build() override {
    char s[48], grid6[7];
    const double startLat = Tab5Access::startLat(), startLong = Tab5Access::startLong();
    title("Ten-mile alert");

    float degrees = -1;
    if (hasFix()) {
      double distance = grid.calcDistance(startLat, startLong, model->gLatitude, model->gLongitude, cfgUnits.isMetric);
      if (distance > 0.001) {
        double east  = (model->gLongitude - startLong) * cos(model->gLatitude * radiansPerDegree);
        double north = model->gLatitude - startLat;
        degrees      = fmod(atan2(east, north) * degreesPerRadian + 360.0, 360.0);
      }
      tab5Distance(s, sizeof(s), distance);
      int used = tab5PageText(PF_B270, PC_NUMBER, 40, 100, s);
      tab5PageText(PF_R52, PC_SOFT, 40 + used + 16, 278, distanceUnit());
      if (degrees < 0) {
        strcpy(s, "At the starting point");
      } else {
        snprintf(s, sizeof(s), "%s of start", directionName(degrees));
        s[0] = toupper(s[0]);
      }
      tab5PageText(PF_R52, PC_INK, 48, 370, s);
    } else {
      tab5PageText(PF_B270, PC_SOFT, 40, 100, "--");
      tab5PageText(PF_R52, PC_INK, 48, 370, "Waiting for GPS position");
    }
    dial(920, 260, 150, degrees);

    grid.calcLocator(grid6, startLat, startLong, 6);
    tab5PageText(PF_R40, PC_SOFT, 48, 520, "Start");
    tab5PageText(PF_B96, PC_KEY, 48, 576, grid6);
    if (hasFix()) {
      grid.calcLocator(grid6, model->gLatitude, model->gLongitude, 6);
      tab5PageText(PF_R40, PC_SOFT, 480, 520, "Here");
      tab5PageText(PF_B96, PC_KEY, 480, 576, grid6);
    }
    button(ID_SET, 780, 440, 280, 110, "Start here", false, hasFix());
  }

  void tapped(int id) override {
    ask(ID_SET, "Ten-mile alert", "Start measuring from here?", "This replaces the present starting point.", "Start here");
  }
  void confirmed(int id) override {
    Tab5Access::setStart();   // also saves it
  }
};
