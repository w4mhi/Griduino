#pragma once   // Please format this file with clang before check-in to GitHub
/*
  File:     view_tab5_baro.h

  Purpose:  Barometer and altitude pages of the M5Stack Tab5.
            They use the readings, history and settings of the original views.
            Without a barometer, the altitude comes from the GPS only.
*/

#include "view_tab5_tools.h"
#include "model_baro.h"
#include "view_altimeter.h"

extern BarometerModel baroModel;
extern ViewAltimeter altimeterView;

// the original altimeter's setting and functions
struct Tab5Altimeter {
  static float seaLevel() { return altimeterView.sealevelPa; }
  static void lower() { altimeterView.decreaseSeaLevelPressure(); }
  static void higher() { altimeterView.increaseSeaLevelPressure(); }
  static void matchGPS() { altimeterView.syncBarometerToGPS(); }
};

// ========== class ViewTab5Baro ===============================
class ViewTab5Baro : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  static bool connected() { return baroModel.baro.isConnected(); }

  // "29.92 inHg"
  static void pressureText(char *result, int maxlen, float pascals, bool withUnit) {
    char number[12];
    floatToCharArray(number, sizeof(number), toUnit(pascals), cfgUnits.isMetric ? 1 : 2);
    snprintf(result, maxlen, withUnit ? "%s %s" : "%s", number, unit());
  }
  static const char *unit() { return cfgUnits.isMetric ? "hPa" : "inHg"; }

protected:
  static float toUnit(float pascals) { return cfgUnits.isMetric ? pascals * HPA_PER_PASCAL : pascals * INCHES_MERCURY_PER_PASCAL; }

  static const int LEFT = 110, RIGHT_SIDE = 1072, TOP = 316, BOTTOM = 640;   // graph

  void build() override {
    char s[48];
    title("Barometer");
    if (connected()) {
      const float pascals = baroModel.getBaroPressure();
      pressureText(s, sizeof(s), pascals, false);
      int used = tab5PageText(PF_B140, PC_NUMBER, 40, 104, s);
      tab5PageText(PF_R52, PC_SOFT, 40 + used + 20, 176, unit());

      showTrend(pascals);
      const float celsius = baroModel.getTemperature();
      snprintf(s, sizeof(s), "Sensor %d %s", (int)lroundf(cfgUnits.isMetric ? celsius : celsius * 9 / 5 + 32), cfgUnits.isMetric ? "C" : "F");
      tab5PageText(PF_R36, PC_SOFT, 1080, 220, s, PA_RIGHT);
    } else {
      tab5PageText(PF_B52, PC_WARN, 48, 120, "No barometer found");
      tab5PageText(PF_R36, PC_SOFT, 48, 190, "Connect it to ExtPort1: 3V3, GND, SDA to G0, SCL to G1");
    }
    showGraph();
  }

  void showTrend(float pascals) {
    // compare with the reading that is closest to 3 hours old
    const long HOURS3 = 3 * SECS_PER_HOUR;
    long best         = SECS_PER_HOUR / 2;
    float before      = 0;
    for (int ii = 0; ii < maxReadings && timeStatus() != timeNotSet; ii++) {
      const BaroReading &item = baroModel.pressureStack[ii];
      long off                = labs((long)(now() - item.time) - HOURS3);
      if (item.pressure > 0 && off < best) {
        best   = off;
        before = item.pressure;
      }
    }
    if (before == 0) {
      tab5PageText(PF_R40, PC_SOFT, 1080, 104, "Trend: needs 3 hours", PA_RIGHT);
      return;
    }
    const float change = pascals - before;
    const char *name   = (change > 160) ? "Rising fast" : (change > 50) ? "Rising" : (change < -160) ? "Falling fast" : (change < -50) ? "Falling" : "Steady";
    char s[48], number[12];
    floatToCharArray(number, sizeof(number), toUnit(change), cfgUnits.isMetric ? 1 : 2);
    snprintf(s, sizeof(s), "%s%s in 3 hours", (change > 0) ? "+" : "", number);
    tab5PageText(PF_B52, PC_KEY, 1080, 100, name, PA_RIGHT);
    tab5PageText(PF_R36, PC_INK, 1080, 166, s, PA_RIGHT);
  }

  void showGraph() {
    if (timeStatus() == timeNotSet) {
      tab5PageText(PF_R40, PC_SOFT, 48, 440, "The graph appears when the GPS knows the time.");
      return;
    }
    // three days in local time; the right edge is next midnight
    const time_t offset = model->gTimeZone * SECS_PER_HOUR;
    const time_t end    = nextMidnight(now() + offset) - offset;
    const time_t start  = end - 3 * SECS_PER_DAY;

    // vertical scale: whole steps around all readings
    float low = 0, high = 0;
    int count = 0;
    for (int ii = 0; ii < maxReadings; ii++) {
      const BaroReading &item = baroModel.pressureStack[ii];
      if (item.pressure > 0 && item.time >= start && item.time <= end) {
        const float value = toUnit(item.pressure);
        low               = count ? min(low, value) : value;
        high              = count ? max(high, value) : value;
        count++;
      }
    }
    if (count == 0) {
      low = high = toUnit(connected() ? baroModel.getBaroPressure() : DEFAULT_SEALEVEL_PASCALS);
    }
    const float unitStep = cfgUnits.isMetric ? 5.0 : 0.1;
    float step           = unitStep;
    float bottom         = floorf(low / step) * step;
    while (bottom + 3 * step < high) {
      step += unitStep;
      bottom = floorf(low / step) * step;
    }

    char s[24];
    for (int ii = 0; ii <= 3; ii++) {
      const int y = BOTTOM - (BOTTOM - TOP) * ii / 3;
      tab5PageLine(PC_LINE, LEFT, y, RIGHT_SIDE, y, 2);
      floatToCharArray(s, sizeof(s), bottom + ii * step, cfgUnits.isMetric ? 0 : 1);
      tab5PageText(PF_R28, PC_SOFT, LEFT - 12, y - 14, s, PA_RIGHT);
    }
    const int dayWidth = (RIGHT_SIDE - LEFT) / 3;
    for (int ii = 0; ii <= 3; ii++) {
      const int x = LEFT + (RIGHT_SIDE - LEFT) * ii / 3;
      tab5PageLine(PC_LINE, x, TOP, x, BOTTOM, 2);
      if (ii < 3) {
        const time_t day = start + offset + ii * SECS_PER_DAY;
        snprintf(s, sizeof(s), "%s %d", monthShortStr(::month(day)), ::day(day));
        tab5PageText(PF_R28, (ii == 2) ? PC_INK : PC_SOFT, x + dayWidth / 2, BOTTOM + 14, (ii == 2) ? "Today" : s, PA_CENTER);
      }
    }

    int lastX = 0, lastY = 0;
    time_t lastTime = 0;
    for (int ii = 0; ii < maxReadings; ii++) {
      const BaroReading &item = baroModel.pressureStack[ii];
      if (item.pressure <= 0 || item.time < start || item.time > end) {
        continue;
      }
      const int x = LEFT + (int)((float)(item.time - start) / (end - start) * (RIGHT_SIDE - LEFT));
      const int y = BOTTOM - (int)lroundf((toUnit(item.pressure) - bottom) / (3 * step) * (BOTTOM - TOP));
      if (lastTime && item.time > lastTime && item.time - lastTime <= SECS_PER_HOUR) {
        tab5PageLine(PC_KEY, lastX, lastY, x, y, 5);
      } else {
        tab5PageDisc(PC_KEY, x, y, 4);   // the first one after it was switched off
      }
      lastX    = x;
      lastY    = y;
      lastTime = item.time;
    }
    tab5PageText(PF_R28, PC_SOFT, LEFT, 268, "Saved every 15 minutes. Driving uphill lowers it.");
  }
};

// ========== class ViewTab5Altimeter ==========================
class ViewTab5Altimeter : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  void startScreen() override {
    load();
    ViewTab5::startScreen();
  }
  void endScreen() override {
    if (changed) {
      altimeterView.saveConfig();   // slow, so not on every tap
      changed = false;
    }
  }

  static void load() {   // reading the file is slow, so only once
    static bool loaded = false;
    if (!loaded) {
      loaded = true;
      altimeterView.loadConfig();
    }
  }
  static int inUnit(float meters) { return (int)lroundf(cfgUnits.isMetric ? meters : meters * feetPerMeters); }
  static float altitudeMeters() { return baroModel.getAltitude(Tab5Altimeter::seaLevel()); }

protected:
  enum { ID_LOWER = 1,
         ID_HIGHER,
         ID_MATCH };
  bool changed = false;

  void build() override {
    char s[48];
    title("Altitude");
    const bool baro = ViewTab5Baro::connected();

    // ----- the best one we have, large
    const bool known = baro || hasFix();
    if (known) {
      snprintf(s, sizeof(s), "%d", inUnit(baro ? altitudeMeters() : model->gAltitude));
    } else {
      strcpy(s, "--");
    }
    tab5PageText(PF_R40, PC_SOFT, 48, 92, baro ? "Barometer" : "GPS");
    int used = tab5PageText(PF_B270, known ? PC_NUMBER : PC_SOFT, 40, 122, s);
    tab5PageText(PF_R52, PC_SOFT, 40 + used + 24, 300, altitudeUnit());

    if (!baro) {
      tab5PageText(PF_R52, PC_INK, 48, 430, hasFix() ? "" : "Waiting for GPS position");
      tab5PageText(PF_R40, PC_SOFT, 48, 620, "Measured by GPS. No barometer found.");
      return;
    }

    // ----- GPS, to compare
    tab5PageText(PF_R40, PC_SOFT, 48, 394, "GPS");
    if (hasFix()) {
      snprintf(s, sizeof(s), "%d", inUnit(model->gAltitude));
    } else {
      strcpy(s, "--");
    }
    used = tab5PageText(PF_B96, hasFix() ? PC_KEY : PC_SOFT, 48, 440, s);
    tab5PageText(PF_R40, PC_SOFT, 48 + used + 16, 484, altitudeUnit());
    button(ID_MATCH, 640, 420, 440, 110, "Match GPS", false, hasFix());

    // ----- the setting that makes it accurate
    tab5PageLine(PC_LINE, 24, 556, 1080, 556);
    tab5PageText(PF_R36, PC_SOFT, 48, 580, "Pressure at sea level");
    tab5PageText(PF_R28, PC_SOFT, 48, 632, "Changes with the weather");
    button(ID_LOWER, 500, 580, 120, 110, "");
    tab5PageBox(PC_INK, 538, 631, 44, 8, 0);
    ViewTab5Baro::pressureText(s, sizeof(s), Tab5Altimeter::seaLevel(), true);
    tab5PageText(PF_B52, PC_INK, 790, 609, s, PA_CENTER);
    button(ID_HIGHER, 960, 580, 120, 110, "");
    tab5PageBox(PC_INK, 998, 631, 44, 8, 0);
    tab5PageBox(PC_INK, 1016, 613, 8, 44, 0);
  }

  void tapped(int id) override {
    switch (id) {
    case ID_LOWER: Tab5Altimeter::lower(); break;
    case ID_HIGHER: Tab5Altimeter::higher(); break;
    case ID_MATCH: Tab5Altimeter::matchGPS(); break;
    }
    changed = true;
  }
};

// ========== for the Tools page ===============================
bool tab5AltitudeSummary(char *result, int maxlen) {
  const bool baro = ViewTab5Baro::connected();
  if (!baro && !model->gHaveGPSfix) {
    strlcpy(result, "No position", maxlen);
    return false;
  }
  ViewTab5Altimeter::load();
  snprintf(result, maxlen, "%d %s", ViewTab5Altimeter::inUnit(baro ? ViewTab5Altimeter::altitudeMeters() : model->gAltitude), cfgUnits.isMetric ? "m" : "ft");
  return true;
}
bool tab5BaroSummary(char *result, int maxlen) {
  if (!ViewTab5Baro::connected()) {
    strlcpy(result, "Not found", maxlen);
    return false;
  }
  ViewTab5Baro::pressureText(result, maxlen, baroModel.getBaroPressure(), true);
  return true;
}
