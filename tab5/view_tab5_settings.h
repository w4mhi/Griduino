#pragma once   // Please format this file with clang before check-in to GitHub
/*
  File:     view_tab5_settings.h

  Purpose:  All settings of the M5Stack Tab5 on one page, and a separate page
            for maintenance. Everything that cannot be undone asks first.
*/

#include "view_tab5_home.h"      // brightness is saved with the home screen settings
#include "view_tab5_tools.h"     // Tab5Access
#include "cfg_audio_type.h"      // announcements
#include "cfg_crossing.h"        // 4 or 6 digits
#include "cfg_gps.h"             // GPS or simulator
#include "cfg_nmea.h"            // GPS data to the USB port
#include "cfg_reformat.h"        // erase everything
#include "cfg_rotation.h"        // screen orientation
#include "model_watchdog.h"      // reason of the last restart

// ========== extern ===========================================
extern ViewCfgAudioType cfgAudioType;
extern ViewCfgCrossing cfgAnnouncements;
extern ViewCfgGPS cfgGPS;
extern ViewCfgNMEA cfgNMEA;
extern ViewCfgReformat cfgReformat;
extern ViewCfgRotation cfgRotation;
extern ViewTab5Home homeView;
extern WatchdogTimer wdt;

// ========== the original settings ============================
int Tab5Access::announceType() { return cfgAudioType.selectedAudio; }
void Tab5Access::setAnnounceType(int type) {
  switch (type) {
  case ViewCfgAudioType::MORSE: cfgAudioType.setMorse(); break;     // plays an example
  case ViewCfgAudioType::SPEECH: cfgAudioType.setSpeech(); break;   // same
  default: cfgAudioType.setNone(); break;
  }
  cfgAudioType.saveConfig();
}
void Tab5Access::set4Digits(bool on) {
  if (on) {
    cfgAnnouncements.f4Digit();   // plays an example
  } else {
    cfgAnnouncements.f6Digit();
  }
  cfgAnnouncements.saveConfig();
}
void Tab5Access::setMetric(bool on) {
  cfgUnits.isMetric = on;
  cfgUnits.saveConfig();
}
void Tab5Access::setSimulator(bool on) {
  // these settings are stored in the model, but should not change when we switch models
  const bool digits4 = model->compare4digits;
  const int timeZone = model->gTimeZone;
  if (on) {
    cfgGPS.fSimulated();
  } else {
    cfgGPS.fReceiver();
  }
  model->compare4digits = digits4;
  model->gTimeZone      = timeZone;
}
bool Tab5Access::isNmea() { return cfgNMEA.selectedOption == ViewCfgNMEA::SEND_NMEA; }
void Tab5Access::setNmea(bool on) {
  if (on) {
    cfgNMEA.fStartNMEA();
  } else {
    cfgNMEA.fStopNMEA();
  }
  cfgNMEA.saveConfig();
}
bool Tab5Access::isFlipped() { return cfgRotation.screenRotation != LANDSCAPE; }
void Tab5Access::setFlipped(bool on) {
  if (on != isFlipped()) {
    cfgRotation.fRotateScreen();
    cfgRotation.saveConfig();
  }
}
void Tab5Access::clearTrack() { cfgGPS.fClear(); }
void Tab5Access::reformat() { cfgReformat.reformatFlash(); }

// ========== class ViewTab5Settings ===========================
class ViewTab5Settings : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  void endScreen() override {
    if (volumeChanged) {
      Tab5Access::saveVolume();   // slow, so not on every tap
      volumeChanged = false;
    }
  }

protected:
  enum { ID_VOLUME_DOWN = 1,
         ID_VOLUME_UP,
         ID_MUTE,
         ID_MAINTENANCE,
         ID_ANNOUNCE   = 10,   // the first choice is +0, the next is +1, ...
         ID_DIGITS     = 20,
         ID_BRIGHTNESS = 30,
         ID_UNITS      = 40,
         ID_SOURCE     = 50,
         ID_NMEA       = 60,
         ID_FLIP       = 70,
         ID_MAP        = 80 };
  bool volumeChanged = false;

  static const int LEFT = 24, RIGHT_COLUMN = 564, WIDTH = 516, HALF = 246, HEIGHT = 92;
  static int rowTop(int row) { return 92 + row * 156; }

  void choice(int id, int x, int row, const char *name, int selected, const char *first, const char *second, const char *third = nullptr, int width = WIDTH) {
    const char *names[3] = {first, second, third};
    const int count      = third ? 3 : 2;
    const int w          = (width - (count - 1) * 8) / count;
    tab5PageText(PF_R36, PC_SOFT, x, rowTop(row), name);
    for (int ii = 0; ii < count; ii++) {
      button(id + ii, x + ii * (w + 8), rowTop(row) + 46, w, HEIGHT, names[ii], ii == selected);
    }
  }

  void build() override {
    title("Settings");

    // volume
    const int y = rowTop(0) + 46;
    char s[8];
    snprintf(s, sizeof(s), "%d", Tab5Access::volumeLevel());
    tab5PageText(PF_R36, PC_SOFT, LEFT, rowTop(0), "Volume");
    button(ID_VOLUME_DOWN, LEFT, y, 120, HEIGHT, "");
    tab5PageBox(PC_INK, LEFT + 38, y + 42, 44, 8, 0);
    tab5PageText(PF_B52, Tab5Access::isMuted() ? PC_LINE : PC_NUMBER, LEFT + 180, y + 20, s, PA_CENTER);
    button(ID_VOLUME_UP, LEFT + 240, y, 120, HEIGHT, "");
    tab5PageBox(PC_INK, LEFT + 278, y + 42, 44, 8, 0);
    tab5PageBox(PC_INK, LEFT + 296, y + 24, 8, 44, 0);
    button(ID_MUTE, LEFT + 376, y, 140, HEIGHT, "Mute", Tab5Access::isMuted());

    choice(ID_ANNOUNCE, LEFT, 1, "Announce a new grid", Tab5Access::announceType(), "Morse", "Speech", "Silent");
    choice(ID_DIGITS, LEFT, 2, "Which grids", model->compare4digits ? 0 : 1, "4 digits", "6 digits");
    choice(ID_BRIGHTNESS, LEFT, 3, "Brightness", homeView.getBrightness(), "Low", "Medium", "High");
    choice(ID_UNITS, RIGHT_COLUMN, 0, "Units", cfgUnits.isMetric ? 1 : 0, "Miles", "Kilometers");
    choice(ID_SOURCE, RIGHT_COLUMN, 1, "Position from", (fGetDataSource() == eGPSSIMULATOR) ? 1 : 0, "GPS", "Simulator");
    choice(ID_NMEA, RIGHT_COLUMN, 2, "USB data", Tab5Access::isNmea() ? 1 : 0, "Off", "On", nullptr, HALF);
    choice(ID_MAP, RIGHT_COLUMN + WIDTH - HALF, 2, "Map", homeView.getMap() ? 1 : 0, "Off", "On", nullptr, HALF);
    choice(ID_FLIP, RIGHT_COLUMN, 3, "Screen", Tab5Access::isFlipped() ? 1 : 0, "Normal", "Flipped");
  }

  void tapped(int id) override {
    switch (id) {
    case ID_VOLUME_DOWN:
    case ID_VOLUME_UP:
    case ID_MUTE:
      if (id == ID_VOLUME_DOWN) {
        Tab5Access::volumeDown();
      } else if (id == ID_VOLUME_UP) {
        Tab5Access::volumeUp();
      } else {
        Tab5Access::toggleMute();
      }
      volumeChanged = true;
      if (!Tab5Access::isMuted()) {
        // audible example: speech says the new volume
        announceGrid((Tab5Access::announceType() == ViewCfgAudioType::SPEECH) ? String(Tab5Access::volumeLevel()) : String("hi"), 4);
      }
      break;
    case ID_ANNOUNCE:
    case ID_ANNOUNCE + 1:
    case ID_ANNOUNCE + 2: Tab5Access::setAnnounceType(id - ID_ANNOUNCE); break;
    case ID_DIGITS: Tab5Access::set4Digits(true); break;
    case ID_DIGITS + 1: Tab5Access::set4Digits(false); break;
    case ID_BRIGHTNESS:
    case ID_BRIGHTNESS + 1:
    case ID_BRIGHTNESS + 2: homeView.setBrightness(id - ID_BRIGHTNESS); break;
    case ID_UNITS: Tab5Access::setMetric(false); break;
    case ID_UNITS + 1: Tab5Access::setMetric(true); break;
    case ID_SOURCE: Tab5Access::setSimulator(false); break;
    case ID_SOURCE + 1: Tab5Access::setSimulator(true); break;
    case ID_NMEA: Tab5Access::setNmea(false); break;
    case ID_NMEA + 1: Tab5Access::setNmea(true); break;
    case ID_MAP: homeView.setMap(false); break;
    case ID_MAP + 1: homeView.setMap(true); break;
    case ID_FLIP:
    case ID_FLIP + 1:
      Tab5Access::setFlipped(id != ID_FLIP);
      startScreen();   // turning around has erased the screen
      break;
    }
  }
};

// ========== class ViewTab5Maintenance ========================
class ViewTab5Maintenance : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

protected:
  enum { ID_CLEAR = 1,
         ID_COLD_START,
         ID_RESTART,
         ID_REFORMAT };
  uint32_t coldStartTime = 0;   // millis(), 0=not started

  void row(int y, int id, const char *name, const char *detail, const char *label) {
    tab5PageText(PF_B40, PC_INK, 24, y + 6, name);
    tab5PageText(PF_R36, PC_SOFT, 24, y + 56, detail);
    button(id, 800, y, 280, 100, label);
  }

  void build() override {
    char s[56];
    title("Maintenance");
    snprintf(s, sizeof(s), "%d of %d points", trail.getHistoryCount(), (int)trail.capacity);
    row(96, ID_CLEAR, "Track history", s, "Clear");

    if (coldStartTime && millis() - coldStartTime < 60000) {
      strcpy(s, "Started. The first position can take a while.");
    } else {
      snprintf(s, sizeof(s), "If it finds nothing for hours. Now: %d satellites", model->gSatellites);
    }
    row(216, ID_COLD_START, "GPS cold start", s, "Start");

    snprintf(s, sizeof(s), "Last reason: %s", wdt.getBootCauseName());
    row(336, ID_RESTART, "Restart Griduino", s, "Restart");
    snprintf(s, sizeof(s), "Restarts: %d. Last activity: %s", (int)wdt.getBootCount(), wdt.getBootCheckpointName());
    tab5PageText(PF_R28, PC_SOFT, 24, 446, s);

    tab5PageLine(PC_LINE, 24, 510, 1080, 510);
    row(540, ID_REFORMAT, "Reformat", "Erases settings, track and voice files", "Reformat");
    tab5PageText(PF_R28, PC_SOFT, 24, 676, PROGRAM_TITLE " " PROGRAM_VERDATE);
  }

  void tapped(int id) override {
    switch (id) {
    case ID_CLEAR: ask(id, "Track history", "Clear the whole track?", "This cannot be undone.", "Clear track"); break;
    case ID_COLD_START: ask(id, "GPS cold start", "Make the GPS forget its satellites?", "It will need longer to find a position.", "Cold start"); break;
    case ID_RESTART: ask(id, "Restart Griduino", "Restart now?", "Settings and track are kept.", "Restart"); break;
    case ID_REFORMAT: ask(id, "Reformat", "Erase settings, track and voice files?", "This cannot be undone.", "Erase all"); break;
    }
  }

  void confirmed(int id) override {
    switch (id) {
    case ID_CLEAR:
      Tab5Access::clearTrack();
      break;
    case ID_COLD_START:
      logger.log(GPS_SETUP, WARNING, "GPS cold start");
      GPS.sendCommand("$PMTK103*30");   // forget time, position, almanac and ephemeris, but keep the baud rate
      coldStartTime = max(millis(), 1UL);
      break;
    case ID_RESTART:
      logger.log(CONFIG, WARNING, "Restart requested");
      delay(100);   // allow time for Serial to send message
      ESP.restart();
      break;
    case ID_REFORMAT:
      viewMgr.showView(CFG_REFORMAT);   // the original screen shows the progress
      tab5ShowImage();
      Tab5Access::reformat();
      break;
    }
  }
};
