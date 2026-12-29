/*
  File:     Tab5SdCard.cpp

  Purpose:  Tells whether a microSD card is inserted.
            The Tab5's card slot has no detect switch, so a background task asks the card
            to identify itself. It never reads or writes files, so any card will do,
            formatted or not.

  Note:     A future program that uses files on the card must share the card with this task.
*/
#include "Tab5.h"
#include <driver/sdmmc_host.h>
#include <esp_log.h>
#include <sd_pwr_ctrl_by_on_chip_ldo.h>
#include <sdmmc_cmd.h>

static const int SD_POWER_CHANNEL = 4;      // the P4's internal regulator for the card's data pins
static const int CHECK_INTERVAL   = 2000;   // msec
static volatile bool cardPresent  = false;

bool tab5IsSdCardIn() { return cardPresent; }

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
    if (cardPresent && sdmmc_get_status(&card) != ESP_OK) {
      sdmmc_host_deinit();
      cardPresent = identifyCard(&card, power);   // removed, or only a bad contact
    } else if (!cardPresent) {
      cardPresent = identifyCard(&card, power);
    }
    delay(CHECK_INTERVAL);
  }
}

void tab5StartSdCardCheck() {
  // an empty slot is normal here, so don't report it as an error every time
  const char *tags[] = {"sdmmc_common", "sdmmc_sd", "sdmmc_cmd", "sdmmc_req", "sdmmc_init", "sdmmc_periph"};
  for (const char *tag : tags) {
    esp_log_level_set(tag, ESP_LOG_NONE);
  }
  xTaskCreatePinnedToCore(sdCardTask, "sdcard", 6144, nullptr, 1, nullptr, 0);
}
