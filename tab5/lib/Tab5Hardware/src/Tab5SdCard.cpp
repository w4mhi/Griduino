/*
  File:     Tab5SdCard.cpp

  Purpose:  Tells whether a microSD card is inserted.
            The Tab5's card slot has no detect switch, so a background task asks the card
            to identify itself. For this, any card will do, formatted or not.
            The same task saves the track and reads the map. The card's file system is only open meanwhile,
            so the card can be removed at any other time.
*/
#include "Tab5.h"
#include "Tab5Map.h"
#include "Tab5TrackFile.h"
#include <diskio_impl.h>
#include <diskio_sdmmc.h>
#include <driver/sdmmc_host.h>
#include <esp_log.h>
#include <esp_vfs_fat.h>
#include <sd_pwr_ctrl_by_on_chip_ldo.h>
#include <sdmmc_cmd.h>
#include <sys/time.h>

static const int SD_POWER_CHANNEL = 4;      // the P4's internal regulator for the card's data pins
static const int CHECK_INTERVAL   = 2000;   // msec
static volatile bool cardPresent  = false;

// one save at a time: the main program fills in the job, then "saving" hands it over to the task
static struct {
  TrackPoint *points;
  int count;
  int timeZone;
  uint32_t timeNow;
} job;
static volatile bool saving      = false;
static volatile bool reading     = false;
static volatile uint32_t savedTo = 0;
static TaskHandle_t task         = nullptr;
static TrackStatus status        = {};
static portMUX_TYPE statusLock   = portMUX_INITIALIZER_UNLOCKED;

static void setStatus(const TrackStatus &latest) {
  portENTER_CRITICAL(&statusLock);
  status = latest;
  portEXIT_CRITICAL(&statusLock);
}
TrackStatus tab5TrackStatus() {
  portENTER_CRITICAL(&statusLock);
  TrackStatus result = status;
  portEXIT_CRITICAL(&statusLock);
  return result;
}
uint32_t tab5TrackSavedUpTo() { return savedTo; }

SdState tab5SdState() {
  if (saving) {
    return SD_SAVING;
  }
  if (!cardPresent) {
    return SD_NONE;
  }
  if (reading) {
    return SD_READING;
  }
  return (tab5TrackStatus().result >= TRACK_NOT_FAT32) ? SD_FAILED : SD_IN;
}

bool tab5SaveTrack(TrackPoint *points, int count, int timeZone, uint32_t timeNow) {
  if (saving || !cardPresent || !task) {
    free(points);
    return false;
  }
  job    = {points, count, timeZone, timeNow};
  saving = true;
  xTaskNotifyGive(task);
  return true;
}

// opens the card's file system, only while "work" is running
static const char *ROOT = "/sdcard";
template <typename Work> static FRESULT withFiles(sdmmc_card_t *card, Work work) {
  FRESULT mounted = FR_NOT_READY;
  BYTE number     = 0xFF;
  if (ff_diskio_get_drive(&number) == ESP_OK) {
    ff_diskio_register_sdmmc(number, card);
    char drive[3]             = {(char)('0' + number), ':', 0};
    esp_vfs_fat_conf_t config = {};
    config.base_path          = ROOT;
    config.fat_drive          = drive;
    config.max_files          = 3;
    FATFS *files              = nullptr;
    if (esp_vfs_fat_register_cfg(&config, &files) == ESP_OK) {
      mounted = f_mount(files, drive, 1);
      if (mounted == FR_OK) {
        work(drive);
      }
      f_mount(nullptr, drive, 0);
      esp_vfs_fat_unregister_path(ROOT);
    }
    ff_diskio_unregister(number);
  }
  return mounted;
}

static void saveJob(sdmmc_card_t *card) {
  TrackStatus latest = {};
  latest.result      = TRACK_WRITE_ERROR;
  latest.savedAt     = job.timeNow;

  // the date of the files is taken from the system clock; people expect local time there
  timeval clock = {(time_t)job.timeNow + job.timeZone * 3600, 0};
  settimeofday(&clock, nullptr);

  FRESULT mounted = withFiles(card, [&](const char *) {
    latest.result = tab5WriteTrackFiles(ROOT, job.points, job.count, job.timeZone, &latest);
  });
  if (mounted == FR_NO_FILESYSTEM) {
    latest.result = TRACK_NOT_FAT32;
  }
  if (latest.result == TRACK_SAVED) {
    savedTo = job.points[job.count - 1].time;
  }
  free(job.points);
  setStatus(latest);
}


// start from the beginning each time, because it may be another card
static bool identifyCard(sdmmc_card_t *card, sd_pwr_ctrl_handle_t power) {
  sdmmc_host_t host    = SDMMC_HOST_DEFAULT();
  host.slot            = SDMMC_HOST_SLOT_0;
  host.flags           = SDMMC_HOST_FLAG_1BIT;
  host.pwr_ctrl_handle = power;

  sdmmc_slot_config_t slot = {};   // slot 0 has fixed pins: G43 clock, G44 command, G39 data
  slot.cd                  = SDMMC_SLOT_NO_CD;
  slot.wp                  = SDMMC_SLOT_NO_WP;
  slot.width               = 1;

  if (sdmmc_host_init() != ESP_OK) {
    return false;
  }
  if (sdmmc_host_init_slot(host.slot, &slot) == ESP_OK && sdmmc_card_init(&host, card) == ESP_OK) {
    return true;   // leave it running for sdmmc_get_status()
  }
  sdmmc_host_deinit();
  return false;
}

static void sdCardTask(void *) {
  static sdmmc_card_t card;
  sd_pwr_ctrl_handle_t power       = nullptr;
  sd_pwr_ctrl_ldo_config_t channel = {};
  channel.ldo_chan_id              = SD_POWER_CHANNEL;
  if (sd_pwr_ctrl_new_on_chip_ldo(&channel, &power) != ESP_OK) {
    vTaskDelete(nullptr);   // shows "NO SD"
  }

  while (true) {
    const bool wasPresent = cardPresent;
    if (cardPresent && sdmmc_get_status(&card) != ESP_OK) {
      sdmmc_host_deinit();
      cardPresent = identifyCard(&card, power);   // removed, or only a bad contact
    } else if (!cardPresent) {
      cardPresent = identifyCard(&card, power);
    }
    if (!cardPresent && wasPresent) {   // the next card may be another one
      savedTo = 0;
      setStatus(TrackStatus{});
    }
    if (cardPresent && !wasPresent) {
      tab5MapNewCard();
    }
    if (saving) {
      if (cardPresent) {
        saveJob(&card);
      } else {
        free(job.points);
      }
      saving = false;
    }
    if (cardPresent && tab5MapNeeded()) {
      reading = true;
      withFiles(&card, tab5MapLoad);
      reading = false;
    }
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(CHECK_INTERVAL));   // sooner when there is something to save
  }
}

void tab5WakeSdCardTask() {
  if (task) {
    xTaskNotifyGive(task);
  }
}

void tab5StartSdCardCheck() {
  // an empty slot is normal here, so don't report it as an error every time
  const char *tags[] = {"sdmmc_common", "sdmmc_sd", "sdmmc_cmd", "sdmmc_req", "sdmmc_init", "sdmmc_periph"};
  for (const char *tag : tags) {
    esp_log_level_set(tag, ESP_LOG_NONE);
  }
  xTaskCreatePinnedToCore(sdCardTask, "sdcard", 12288, nullptr, 1, &task, 0);
}
