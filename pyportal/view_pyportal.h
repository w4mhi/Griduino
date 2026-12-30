#pragma once
/*
  File:     view_pyportal.h

  Purpose:  Lists of settings for the Adafruit PyPortal. The gear opens them:
              ViewPySettings     every setting by name, with its present value
              ViewPyMaintenance  the settings that are seldom used
              ViewPyGpsTest      which satellites the GPS hears, and how well
            All other pages are the original ones.
*/
#include <algorithm>   // std::sort
#include "view.h"
#include "view_manager.h"
#include "save_restore.h"

// ========== base class =======================================
constexpr uint16_t rgb565(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}

class ViewPyPortal : public View {
public:
  ViewPyPortal(Adafruit_ILI9341 *vtft, int vid) : View{vtft, vid} {
    background = ILI9341_BLACK;
  }

protected:
  // the same colors as on the Tab5
  const uint16_t cText = rgb565(0xFFFFFF), cLine = rgb565(0x4A5A52), cValue = rgb565(0xFFE14A), cButton = rgb565(0x16201B);
  enum { LEFT, CENTER, RIGHT };

  int textWidth(const SmoothFont &font, const char *s) {
    int w = 0;
    for (; *s; s++) {
      if (*s >= font.gfx.first && *s <= font.gfx.last) {
        w += font.gfx.glyph[*s - font.gfx.first].xAdvance;
      }
    }
    return w;
  }
  void text(const SmoothFont &font, uint16_t color, int x, int baseline, const char *s, int align = LEFT) {
    int w = textWidth(font, s);
    tft->setFont(&font.gfx);
    tft->setTextSize(1);
    tft->setTextColor(color);
    tft->setCursor((align == RIGHT) ? x - w : (align == CENTER) ? x - w / 2 : x, baseline);
    tft->print(s);
  }
  void box(const Rect &r) {
    tft->fillRoundRect(r.ul.x, r.ul.y, r.size.x, r.size.y, 8, cButton);
    tft->drawRoundRect(r.ul.x, r.ul.y, r.size.x, r.size.y, 8, cLine);
  }
  void button(const Rect &r, const char *label) {
    box(r);
    text(smoothSmallest, cText, r.ul.x + r.size.x / 2, r.ul.y + r.size.y / 2 + 6, label, CENTER);
  }
};

// ========== GPS test ==========================================
class ViewPyGpsTest : public ViewPyPortal {
public:
  using ViewPyPortal::ViewPyPortal;

  // at startup: this page is the first one, until the GPS has a position
  void showUntilFix() {
    if (GPS.fix || fGetDataSource() == eGPSSIMULATOR) {
      viewMgr.showView(GRID_VIEW);
    } else {
      viewMgr.showView(screenID);
      untilFix = true;
    }
  }
  bool isFinished() {   // true=go to the main screen, a few seconds after the position was found
    if (!untilFix || !GPS.fix) {
      fixTime = millis();
    }
    return untilFix && millis() - fixTime > 4000;
  }
  void endScreen() override { untilFix = false; }

  // loop() gives us every sentence of the GPS, also when this page is not shown
  void sentence(const char *nmea) {
    const char *start = strchr(nmea, '$');
    const char *star  = start ? strchr(start, '*') : nullptr;
    if (!star) {
      return;
    }
    uint8_t checksum = 0;
    for (const char *p = start + 1; p < star; p++) {
      checksum ^= *p;
    }
    if (checksum != strtoul(star + 1, nullptr, 16)) {
      return;
    }
    lastHeard = millis();
    anyHeard  = true;
    messages++;
    if (strncmp(start + 3, "GSV,", 4) == 0) {
      satellitesInView(start[2], start + 7, star);
    }
  }

  void countPass() { passes++; }   // called on every pass of loop()

  void startScreen() override {
    clearScreen(background);
    button(btnBack, "Back");
    text(smoothSmall, cText, 196, 29, "GPS test", CENTER);
    status[0] = summary[0] = place[0] = powerInfo[0] = 0;
    memset(drawn, 0xFF, sizeof(drawn));
    updateScreen();
  }

  void updateScreen() override {
    // ----- forget the satellites that are gone, and put the strongest first
    int kept = 0, heard = 0, good = 0;
    for (int ii = 0; ii < count; ii++) {
      if (millis() - list[ii].time < 6000) {
        list[kept++] = list[ii];
      }
    }
    count = kept;
    std::sort(list, list + count, [](const Satellite &a, const Satellite &b) {
      return (a.signal != b.signal) ? a.signal > b.signal : (a.system != b.system) ? a.system < b.system : a.number < b.number;
    });
    for (int ii = 0; ii < count; ii++) {
      heard += (list[ii].signal > 0);
      good += (list[ii].signal >= GOOD);
      best = max(best, (int)list[ii].signal);
    }

    // ----- what it is doing
    char s[64];
    uint16_t color = cValue;
    if (!anyHeard || millis() - lastHeard > 5000) {
      strcpy(s, "No data from the GPS");
      color = cBad;
    } else if (GPS.fix) {
      snprintf(s, sizeof(s), "Position found, uses %d", (int)GPS.satellites);
      color = cGood;
    } else if (heard == 0) {
      strcpy(s, "Hears no satellites");
      color = cBad;
    } else if (good >= 4) {
      strcpy(s, "Downloading orbits, wait");
      color = cGood;
    } else if (heard >= 4) {
      strcpy(s, "Signals are too weak");
    } else {
      snprintf(s, sizeof(s), "Hears %d, needs 4", heard);
    }
    line(status, s, smoothSmallest, color, 59);

    snprintf(s, sizeof(s), "Heard %d, good %d. Best signal %d dB", heard, good, best);
    line(summary, s, smoothTiny, cText, 77);

    if (GPS.fix) {
      char lat[12], lng[12], name[7];
      floatToCharArray(lat, sizeof(lat), GPS.latitudeDegrees, 4);
      floatToCharArray(lng, sizeof(lng), GPS.longitudeDegrees, 4);
      grid.calcLocator(name, GPS.latitudeDegrees, GPS.longitudeDegrees, 6);
      snprintf(s, sizeof(s), "%s  %s, %s", name, lat, lng);
    } else if (GPS.year == 80 && best == 0 && GPS.hour < 3) {   // its clock starts at 0:00 in 1980, until a satellite tells it the time
      snprintf(s, sizeof(s), "Switched on %d:%02d ago", GPS.hour * 60 + GPS.minute, GPS.seconds);
    } else {
      snprintf(s, sizeof(s), "GPS clock %02d:%02d:%02d GMT", GPS.hour, GPS.minute, GPS.seconds);
    }
    line(place, s, smoothTiny, cText, 94);

    const int supply = pyportalSupplyMillivolts();
    if (supply > 0) {   // 0=could not be measured
      lowest = min(lowest, supply);
    }
    if (millis() - speedTime >= 1000) {   // how fast is the main loop?
      speed     = passes * 1000 / (millis() - speedTime);
      speedTime = millis();
      passes    = 0;
    }
    snprintf(s, sizeof(s), "%d.%02d V, USB %s, loop %lu%s, GPS %d, touch %d/%d", lowest / 1000, lowest % 1000 / 10,
             USBDevice.configured() ? "on" : "off", (speed < 1000) ? speed : speed / 1000, (speed < 1000) ? "" : "k",
             messages % 10000, (int)tsn.getPoint().z, taps);
    if (strcmp(wdt.getBootCauseName(), "Watchdog") == 0) {   // the last run stopped, so show where
      snprintf(s, sizeof(s), "Restart %lu, stopped in %s", (unsigned long)wdt.getBootCount(), wdt.getBootCheckpointName());
    }
    line(powerInfo, s, smoothTiny, cText, 233);

    // ----- one bar per satellite
    for (int ii = 0; ii < CELLS; ii++) {
      Satellite now = (ii < count) ? list[ii] : Satellite{0, 0, 0, 0};
      now.time      = 0;
      if (now.system == drawn[ii].system && now.number == drawn[ii].number && now.signal == drawn[ii].signal) {
        continue;
      }
      drawn[ii]   = now;
      const int x = (ii % 2) * 160 + 4, y = 102 + (ii / 2) * 19;
      tft->fillRect(x, y, 156, 18, background);
      if (now.system) {
        snprintf(s, sizeof(s), "%c%d", now.system, now.number);
        text(smoothTiny, cText, x, y + 14, s);
        strcpy(s, "--");
        if (now.signal) {
          snprintf(s, sizeof(s), "%d", now.signal);
        }
        text(smoothTiny, cText, x + 54, y + 14, s, RIGHT);
        tft->drawRect(x + 60, y + 3, 92, 12, cLine);
        tft->fillRect(x + 61, y + 4, min(90, now.signal * 90 / 50), 10, (now.signal >= GOOD) ? cGood : cValue);
      }
    }
  }

  bool onTouch(Point touch) override {
    taps++;
    if (touch.y < 41 && touch.x < 120) {
      viewMgr.showView(untilFix ? GRID_VIEW : SETTINGS_VIEW);
    }
    return true;
  }

  void showExample() {   // to test the layout without satellites, it lasts for a few seconds
    const char a[] = "2,1,05,07,40,100,41,09,30,050,33,12,,,28,30,10,200,*", b[] = "1,1,02,70,20,120,17,81,55,010,30*";
    satellitesInView('P', a, strchr(a, '*'));
    satellitesInView('L', b, strchr(b, '*'));
  }

protected:
  struct Satellite {
    char system;       // G=GPS, R=GLONASS, E=Galileo, 0=empty
    uint8_t number;
    uint8_t signal;    // dB, 0=not heard
    uint32_t time;     // millis() of its last report
  };
  static const int GOOD  = 30;   // dB, enough to download the orbit of a satellite
  static const int CELLS = 12;
  static const int MAX   = 32;
  Satellite list[MAX], drawn[CELLS];
  int count          = 0;
  int best           = 0;
  int taps           = 0;
  uint32_t passes = 0, speed = 0, speedTime = 0;
  int messages       = 0;      // from the GPS
  int lowest         = 9999;   // supply voltage, mV
  bool anyHeard      = false;
  bool untilFix      = false;   // true=opened at startup
  uint32_t fixTime   = 0;
  uint32_t lastHeard = 0;
  char status[48], summary[48], place[48], powerInfo[64];   // what is on the screen now

  const uint16_t cGood = rgb565(0x19E34A), cBad = rgb565(0xFF4538);
  const Rect btnBack   = {{4, 3}, {76, 36}};

  void line(char *old, const char *now, const SmoothFont &font, uint16_t color, int baseline) {
    if (strcmp(old, now) != 0) {
      tft->fillRect(0, baseline - 14, 320, 18, background);
      text(font, color, 8, baseline, now);
      strcpy(old, now);
    }
  }

  // number of messages, message, satellites in view, then for each satellite: number, elevation, azimuth, signal
  void satellitesInView(char talker, const char *p, const char *end) {
    int value[20], fields = 0;
    while (p < end && fields < 20) {
      value[fields++] = atoi(p);   // an empty field is 0
      while (p < end && *p != ',') {
        p++;
      }
      p++;
    }
    const char system = (talker == 'P') ? 'G' : (talker == 'L') ? 'R' : (talker == 'A') ? 'E' : talker;
    for (int ii = 3; ii + 2 < fields; ii += 4) {
      const int signal = (ii + 3 < fields) ? value[ii + 3] : 0;   // the last field may be empty
      if (value[ii] == 0) {
        continue;
      }
      int at = 0;
      while (at < count && !(list[at].system == system && list[at].number == value[ii])) {
        at++;
      }
      if (at < MAX) {
        list[at] = Satellite{system, (uint8_t)value[ii], (uint8_t)signal, millis()};
        count    = max(count, at + 1);
      }
    }
  }
};

// ========== menus ============================================
class ViewPyMenu : public ViewPyPortal {
public:
  using ViewPyPortal::ViewPyPortal;

  void startScreen() override {
    clearScreen(background);
    button(btnBack, "Back");
    text(smoothSmall, cText, 196, 29, title(), CENTER);
    numTiles = 0;
    build();
  }

  bool onTouch(Point touch) override {
    if (touch.y < 41) {
      if (touch.x < 120) {
        viewMgr.showView(parentView());
      }
      return true;
    }
    int index = (touch.y - 41) / 49 * 2 + (touch.x >= 160 ? 1 : 0);
    if (index < numTiles) {
      tapped(tileID[index]);
    }
    return true;
  }

protected:
  static const int MAX_TILES = 8;
  const Rect btnBack = {{4, 3}, {76, 36}};
  int tileID[MAX_TILES];
  int numTiles = 0;

  virtual const char *title() = 0;
  virtual void build()        = 0;
  virtual int parentView() { return GRID_VIEW; }
  virtual void tapped(int id) { viewMgr.showView(id); }

  void tile(int id, const char *name, const char *detail) {
    if (numTiles < MAX_TILES) {
      Rect r           = {{4 + (numTiles % 2) * 158, 43 + (numTiles / 2) * 49}, {154, 46}};
      tileID[numTiles] = id;
      numTiles++;
      box(r);
      text(smoothSmallest, cText, r.ul.x + 10, r.ul.y + 21, name);
      text(smoothTiny, cValue, r.ul.x + 10, r.ul.y + 39, detail);
    }
  }
};

extern void adjustBrightness();        // Griduino.ino
extern int gCurrentBrightnessIndex;    // Griduino.ino, 0=high

class ViewPySettings : public ViewPyMenu {
public:
  using ViewPyMenu::ViewPyMenu;

  void loadConfig() override {
    SaveRestore file(NIGHT_FILE, NIGHT_VERSION);
    int32_t value;
    if (file.readConfig((byte *)&value, sizeof(value))) {
      ::tft.night = (value != 0);
    }
  }
  void saveConfig() override {
    SaveRestore file(NIGHT_FILE, NIGHT_VERSION);
    int32_t value = ::tft.night;
    file.writeConfig((byte *)&value, sizeof(value));
  }

protected:
  const char *NIGHT_FILE    = CONFIG_FOLDER "/night.cfg";
  const char *NIGHT_VERSION = "PyPortal Night v01";
  enum { BRIGHTNESS = -1, NIGHT = -2 };
  const char *title() override { return "Settings"; }
  void build() override {
    char s[16] = "Muted";
    if (!volumeView.gMute) {
      snprintf(s, sizeof(s), "%d of 10", volumeView.gVolIndex);
    }
    const int audio                = cfgAudioType.selectedAudio;
    const char *const brightness[] = {"High", "Medium", "Low"};
    tile(CFG_VOLUME, "Volume", s);
    tile(CFG_AUDIO_TYPE, "Sound", (audio == ViewCfgAudioType::MORSE) ? "Morse code" : (audio == ViewCfgAudioType::SPEECH) ? "Speech" : "No audio");
    tile(CFG_ANNOUNCEMENTS, "Announce", model->compare4digits ? "4-digit grids" : "6-digit grids");
    tile(CFG_UNITS, "Units", cfgUnits.isMetric ? "Kilometers, meters" : "Miles, feet");
    tile(BRIGHTNESS, "Brightness", brightness[gCurrentBrightnessIndex]);
    tile(GPS_TEST_VIEW, "GPS test", "Signal strength");
    tile(NIGHT, "Night colors", ::tft.night ? "On" : "Off");
    tile(MAINTENANCE_VIEW, "Maintenance", "Restart, reset, erase");
  }
  void tapped(int id) override {
    if (id == BRIGHTNESS) {
      adjustBrightness();
      startScreen();
    } else if (id == NIGHT) {
      ::tft.night = !::tft.night;
      startScreen();
      saveConfig();
    } else {
      viewMgr.showView(id);
    }
  }
};

class ViewPyMaintenance : public ViewPyMenu {
public:
  using ViewPyMenu::ViewPyMenu;

protected:
  const char *title() override { return "Maintenance"; }
  int parentView() override { return SETTINGS_VIEW; }
  void build() override {
    tile(CFG_NMEA, "USB data", (cfgNMEA.selectedOption == ViewCfgNMEA::SEND_NMEA) ? "NMEA on" : "Off");
    tile(CFG_ROTATION, "Flip screen", "Upside down");
    tile(CFG_GPS_RESET, "GPS reset", "Factory settings");
    tile(CFG_WATCHDOG, "Watchdog", "Restart if stuck");
    tile(CFG_REBOOT, "Restart", "Asks first");
    tile(CFG_REFORMAT, "Erase storage", "Asks first");
    tile(CFG_GPS, "Position", (fGetDataSource() == eGPSSIMULATOR) ? "Simulator" : "GPS");
  }
};
