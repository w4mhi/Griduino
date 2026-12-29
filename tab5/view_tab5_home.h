#pragma once   // Please format this file with clang before check-in to GitHub
/*
  File:     view_tab5_home.h

  Purpose:  Home screen of the M5Stack Tab5, in place of ViewGridMain.
            Three views of the same data: Grid, Countdown and Map. The "Mode" button
            goes to the next one, and the choice is remembered.
            This class decides what to show. Tab5Home.cpp does the drawing.

  Next grid: which line we reach first if we keep our present heading and speed.
            When parked there is no heading, so it shows the nearest line instead.
*/

#include "view_tab5_page.h"      // base class
#include "model_breadcrumbs.h"   // breadcrumb trail
#include "save_restore.h"        // Configuration data in nonvolatile RAM
#include <Tab5Map.h>             // map picture from the SD card

// ========== extern ===========================================
extern Breadcrumbs trail;   // model of breadcrumb trail

// ========== class ViewTab5Home ===============================
class ViewTab5Home : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  void startScreen() override {
    if (firstTime) {
      firstTime = false;
      applyBrightness();   // the startup animation has changed it
    }
    tab5ShowHome();
    redraw(true);
    tab5DrawButtons(true, config.mode);
  }
  void redraw(bool force) override {
    mustDraw = mustDraw || force;
    draw();   // only the changed parts are sent to the screen
  }

  int getBrightness() { return config.brightness; }   // 0..2
  void setBrightness(int level) {
    config.brightness = constrain(level, 0, 2);
    applyBrightness();
    saveConfig();
  }

  bool getMap() { return config.map != 0; }
  void setMap(bool on) {
    config.map = on;
    tab5MapEnable(on);
    saveConfig();
  }

  // called on every pass through loop()
  void handleButtons() {
    bool atHome    = (viewMgr.current() == this);
    ViewTab5 *page = find(viewMgr.current());
    if (!page && !tab5IsImageShown()) {
      tab5ShowImage();   // one of the original 320x240 screens was opened
      tab5DrawButtons(false, config.mode);
    }
    if (atHome && config.mode == HOME_MAP && tab5MapVersion() != drawn.mapVersion) {
      redraw(false);   // the map is ready
    }
    if (tab5ButtonsLost()) {   // the screen was turned around
      tab5DrawButtons(atHome, config.mode);
    }

    int tap = tab5TakePageTap();
    if (page && tap) {
      page->handleTap(tap);
      return;
    }

    switch (tab5TakeButton()) {
    case BTN_HOME:
      viewMgr.showView(screenID);
      break;
    case BTN_MODE:
      if (atHome) {
        config.mode = (config.mode + 1) % numHomeModes;
        homeMode    = config.mode;
        logger.log(SCREEN, INFO, "Home view %d", config.mode);
        startScreen();
        saveConfig();
      } else {
        viewMgr.showView(screenID);
      }
      break;
    case BTN_TOOLS:
      viewMgr.showView(TOOLS_VIEW);
      break;
    case BTN_NIGHT:
      config.night = !config.night;
      tab5SetNight(config.night);
      if (page) {
        page->redraw(true);
      }
      tab5DrawButtons(atHome, config.mode);
      saveConfig();
      break;
    default:
      break;
    }
  }

  // ========== load/save config setting =======================
  void loadConfig() override {
    SaveRestore file(HOME_FILE, HOME_VERSION);
    SaveRestore previous(HOME_FILE, "Home v02");   // it was the same, but without the map
    HomeConfig temp;
    if (file.readConfig((byte *)&temp, sizeof(temp)) || previous.readConfig((byte *)&temp, offsetof(HomeConfig, map))) {
      config.mode  = constrain(temp.mode, 0, numHomeModes - 1);
      config.night = (temp.night != 0);
      config.brightness = constrain(temp.brightness, 0, 2);
      config.map        = (temp.map != 0);
    } else {
      saveConfig();
    }
    homeMode = config.mode;
    tab5MapEnable(config.map);
    tab5SetNight(config.night);
    applyBrightness();
  }
  void saveConfig() override {
    SaveRestore file(HOME_FILE, HOME_VERSION);
    file.writeConfig((byte *)&config, sizeof(config));
  }

protected:
  const char *HOME_FILE    = CONFIG_FOLDER "/home.cfg";
  const char *HOME_VERSION = "Home v03";
  struct HomeConfig {
    int mode       = HOME_GRID;
    int night      = 0;
    int brightness = 2;   // 0=low, 1=medium, 2=high
    int map        = 1;   // show the map in the Map view, when the SD card has one
  };
  HomeConfig config;

  bool firstTime = true;

  void applyBrightness() {
    const int levels[3] = {50, 120, 255};
    tab5SetBacklight(levels[config.brightness]);
  }

  static void formatDistance(char *result, int maxlen, float distance) {
    floatToCharArray(result, maxlen, distance, (distance < 2.0) ? 2 : (distance < 99.95) ? 1 : 0);
  }

  void draw() {
    HomeData d = {};
    d.mode     = config.mode;

    const double lat    = model->gLatitude;
    const double lng    = model->gLongitude;
    const bool isMetric = cfgUnits.isMetric;
    const bool never    = (lat == 0.0 && lng == 0.0);
    strcpy(d.unit, isMetric ? "km" : "mi");

    // ----- GPS state
    if (never) {
      d.gps = HOME_NEVER;
    } else if (!model->gHaveGPSfix) {
      d.gps = HOME_LOST;
    } else {
      d.gps = (model->gSpeed >= MOVING_MPH) ? HOME_MOVING : HOME_PARKED;
    }

    // ----- status line
    if (fGetDataSource() == eGPSSIMULATOR) {
      strcpy(d.status, "Simulated trip");
      d.warnStatus = true;
    } else if (d.gps < HOME_PARKED) {
      strcpy(d.status, "Searching for satellites");
      d.warnStatus = true;
    } else {
      snprintf(d.status, sizeof(d.status), "%d satellites", model->gSatellites);
    }
    if (timeStatus() == timeNotSet) {
      strcpy(d.clock, "--:-- UTC");
    } else {
      snprintf(d.clock, sizeof(d.clock), "%02d:%02d UTC", hour(), minute());
    }

    d.sdCard = tab5SdState();

    // ----- track, as positions within the present grid square
    const double north = floor(lat) + 1.0;
    const double west  = floor(lng / 2.0) * 2.0;
    int trackLength    = 0;
    if (!never) {
      static HomeTrackPoint *track = (HomeTrackPoint *)ps_malloc(trail.capacity * sizeof(HomeTrackPoint));
      points                       = track;
      for (Location *mark = trail.begin(); points && mark && trackLength < (int)trail.capacity; mark = trail.next()) {
        if (mark->isGPS() && !(mark->loc.lat == 0.0 && mark->loc.lng == 0.0)) {
          points[trackLength++] = {(float)((mark->loc.lng - west) / gridWidthDegrees), (float)((north - mark->loc.lat) / gridHeightDegrees)};
        }
      }
    }

    // ----- map picture
    if (config.mode == HOME_MAP && !never) {
      tab5MapWant((int)west, (int)north);
      d.mapVersion  = tab5MapVersion();   // first, because it may be finished in the meantime
      d.mapExpected = d.mapVersion || tab5MapExpected();
    }

    // ----- where we are, and the neighbors
    if (never) {
      strcpy(d.grid4, "----");
    } else {
      char grid6[7];
      grid.calcLocator(grid6, lat, lng, 6);
      strlcpy(d.grid4, grid6, sizeof(d.grid4));
      strlcpy(d.grid6, grid6 + 4, sizeof(d.grid6));
      grid.calcLocator(d.name[NORTH], lat + 1.0, lng, 4);
      grid.calcLocator(d.name[SOUTH], lat - 1.0, lng, 4);
      grid.calcLocator(d.name[EAST], lat, lng + 2.0, 4);
      grid.calcLocator(d.name[WEST], lat, lng - 2.0, 4);
      d.x       = (lng - west) / gridWidthDegrees;
      d.y       = (north - lat) / gridHeightDegrees;
      d.heading = model->gAngle;
    }
    if (d.gps == HOME_LOST && year(model->gTimestamp) >= FIRST_RELEASE_YEAR) {
      snprintf(d.lastSeen, sizeof(d.lastSeen), "%02d:%02d UTC", hour(model->gTimestamp), minute(model->gTimestamp));
    }

    // ----- distances, only when they are true
    if (d.gps >= HOME_PARKED) {
      char sLat[12], sLng[12];
      floatToCharArray(sLat, sizeof(sLat), lat, 4);
      floatToCharArray(sLng, sizeof(sLng), lng, 4);
      snprintf(d.position, sizeof(d.position), "%s, %s", sLat, sLng);

      float distance[4];
      distance[NORTH] = grid.calcDistanceLat(lat, north, isMetric);
      distance[SOUTH] = grid.calcDistanceLat(lat, north - 1.0, isMetric);
      distance[EAST]  = grid.calcDistanceLong(lat, lng, west + 2.0, isMetric);
      distance[WEST]  = grid.calcDistanceLong(lat, lng, west, isMetric);
      for (int side = 0; side < 4; side++) {
        formatDistance(d.distance[side], sizeof(d.distance[side]), distance[side]);
        if (distance[side] < distance[d.side]) {
          d.side = side;   // nearest line
        }
      }

      if (d.gps == HOME_MOVING) {
        const float speed   = isMetric ? model->gSpeed / milesPerKm : model->gSpeed;
        const float toNorth = speed * cosf(model->gAngle * radiansPerDegree);
        const float toEast  = speed * sinf(model->gAngle * radiansPerDegree);
        const int sideNS    = (toNorth >= 0) ? NORTH : SOUTH;
        const int sideEW    = (toEast >= 0) ? EAST : WEST;
        const float hoursNS = distance[sideNS] / max(fabsf(toNorth), 0.001f);
        const float hoursEW = distance[sideEW] / max(fabsf(toEast), 0.001f);
        d.side              = (hoursNS <= hoursEW) ? sideNS : sideEW;
        formatEta(d, min(hoursNS, hoursEW));
        snprintf(d.speed, sizeof(d.speed), "%d %s", (int)roundf(speed), isMetric ? "km/h" : "mph");
      }
    }

    // this is called twice a second, but the picture changes less often
    HomeTrackPoint last = (trackLength > 0) ? points[trackLength - 1] : HomeTrackPoint{0, 0};
    if (mustDraw || memcmp(&d, &drawn, sizeof(d)) != 0 || trackLength != drawnLength || last.x != drawnLast.x || last.y != drawnLast.y) {
      tab5DrawHome(d, points, trackLength);
      memcpy(&drawn, &d, sizeof(d));
      drawnLength = trackLength;
      drawnLast   = last;
      mustDraw    = false;
    }
  }

  static void formatEta(HomeData &d, float hours) {
    int minutes = (int)roundf(hours * 60.0);
    strcpy(d.etaUnit, "min");
    if (minutes < 1) {
      strcpy(d.eta, "<1");
    } else if (minutes < 100) {
      snprintf(d.eta, sizeof(d.eta), "%d", minutes);
    } else {
      strcpy(d.etaUnit, "hr");
      floatToCharArray(d.eta, sizeof(d.eta), min(hours, 99.0f), (hours < 9.95) ? 1 : 0);
    }
  }

  HomeTrackPoint *points = nullptr;

  // what is on the screen now
  bool mustDraw            = true;
  HomeData drawn           = {};
  int drawnLength          = 0;
  HomeTrackPoint drawnLast = {0, 0};
};   // end class ViewTab5Home
