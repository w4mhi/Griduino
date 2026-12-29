#pragma once   // Please format this file with clang before check-in to GitHub
/*
  File:     view_tab5_track.h

  Purpose:  Saves the track to the microSD card, as files for Google Earth.
            tab5AutoSaveTrack() is called when we enter a new grid.
            The page shows what was saved, and has a "Save now" button.
            Writing the files is done in the background, by Tab5TrackFile.cpp.
*/

#include "view_tab5_page.h"
#include "model_breadcrumbs.h"

extern Breadcrumbs trail;

// Offer all points that are not on the card yet. Returns false if saving was not started.
bool tab5AutoSaveTrack() {
  if (tab5SdState() == SD_NONE || tab5SdState() == SD_SAVING || timeStatus() == timeNotSet) {
    return false;
  }
  if (fGetDataSource() == eGPSSIMULATOR) {
    return false;   // these are not real trips
  }
  TrackPoint *points = (TrackPoint *)ps_malloc(trail.capacity * sizeof(TrackPoint));
  if (!points) {
    return false;
  }

  const uint32_t savedTo = tab5TrackSavedUpTo();
  uint32_t newest        = savedTo;
  bool newLine           = true;
  int count              = 0;
  for (Location *mark = trail.begin(); mark && count < (int)trail.capacity; mark = trail.next()) {
    if (!mark->isGPS()) {
      newLine = true;   // power up, or signal lost or found
      continue;
    }
    if (mark->loc.lat == 0.0 && mark->loc.lng == 0.0) {
      continue;
    }
    const uint32_t time = (uint32_t)mark->timestamp;
    if (time > newest) {
      TrackPoint &p = points[count++];
      p             = {time, mark->loc.lat, mark->loc.lng, mark->speed, mark->direction, mark->altitude, mark->numSatellites, newLine, ""};
      grid.calcLocator(p.grid6, p.lat, p.lng, 6);
      newest = time;
    }
    newLine = false;
  }
  if (count == 0) {
    free(points);
    return false;
  }
  logger.log(FILES, INFO, "Saving %d track points to the SD card", count);
  return tab5SaveTrack(points, count, model->gTimeZone, (uint32_t)now());
}

// ========== class ViewTab5Track ==============================
class ViewTab5Track : public ViewTab5 {
public:
  using ViewTab5::ViewTab5;

  // short text for the Tools page
  static const char *summary(char *result, size_t size) {
    const SdState state      = tab5SdState();
    const TrackStatus status = tab5TrackStatus();
    if (state == SD_NONE) {
      strlcpy(result, "No card", size);
    } else if (state == SD_SAVING) {
      strlcpy(result, "Saving", size);
    } else if (state == SD_FAILED) {
      strlcpy(result, "Failed", size);
    } else if (status.result == TRACK_SAVED) {
      time_t local = status.savedAt + model->gTimeZone * SECS_PER_HOUR;
      snprintf(result, size, "Saved %02d:%02d", hour(local), minute(local));
    } else {
      strlcpy(result, "Not saved yet", size);
    }
    return result;
  }

protected:
  enum { ID_SAVE = 1 };

  void build() override {
    char s[64];
    const SdState state      = tab5SdState();
    const TrackStatus status = tab5TrackStatus();
    const bool simulated     = (fGetDataSource() == eGPSSIMULATOR);
    title("Save track");

    const char *line1 = "", *line2 = "";
    int color = PC_NUMBER;
    if (state == SD_NONE) {
      strcpy(s, "No SD card");
      line1 = "Insert a microSD card to save your track.";
      color = PC_ALERT;
    } else if (simulated) {
      strcpy(s, "Simulated trip");
      line1 = "Only real trips are saved. See Position in Settings.";
      color = PC_WARN;
    } else if (state == SD_SAVING) {
      strcpy(s, "Saving");
      line1 = "Please leave the card in.";
      color = PC_WARN;
    } else if (status.result == TRACK_NOT_FAT32) {
      strcpy(s, "Can't use this card");
      line1 = "It must be formatted as FAT32.";
      line2 = "You can do that on a computer. It erases the card.";
      color = PC_ALERT;
    } else if (status.result == TRACK_WRITE_ERROR) {
      strcpy(s, "Could not save");
      line1 = "The card may be full or damaged.";
      line2 = "Your track is still in Griduino.";
      color = PC_ALERT;
    } else {
      summary(s, sizeof(s));
      line1 = (state == SD_READING) ? "Reading the map. Please leave the card in." : "The card can be removed safely.";
    }
    tab5PageText(PF_B52, color, 48, 120, s);
    tab5PageText(PF_R40, PC_INK, 48, 200, line1);
    tab5PageText(PF_R40, PC_INK, 48, 256, line2);

    if (state != SD_NONE && status.result == TRACK_SAVED) {
      snprintf(s, sizeof(s), "Griduino / %s", status.filename);
      tab5PageText(PF_R40, PC_KEY, 48, 256, s);
      snprintf(s, sizeof(s), "%d new %s in the last save", status.added, (status.added == 1) ? "point" : "points");
      tab5PageText(PF_R36, PC_SOFT, 48, 312, s);
    }

    button(ID_SAVE, 48, 400, 480, 140, "Save now", false, state != SD_NONE && state != SD_SAVING && !simulated && timeStatus() != timeNotSet);

    tab5PageText(PF_R36, PC_SOFT, 48, 590, "Also saved each time you enter a new grid.");
    tab5PageText(PF_R36, PC_SOFT, 48, 640, "One file for each day. Open it with Google Earth.");
  }

  void tapped(int id) override {
    if (model->gHaveGPSfix) {   // include the present position
      Location whereAmI;
      model->makeLocation(&whereAmI);
      trail.rememberGPS(whereAmI);
      trail.saveGPSBreadcrumbTrail();
    }
    tab5AutoSaveTrack();
  }
};
