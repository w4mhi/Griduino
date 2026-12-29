/*
  File:     Tab5.cpp

  Purpose:  Screen, touch, speaker, watchdog and GPS port of the M5Stack Tab5,
            behind the interfaces of the Feather libraries that Griduino uses.

  Screen:   Griduino draws in a 320x240 image and marks the rows it changed.
            The main loop shows changed rows between its steps, so half-drawn text
            is not seen. During long blocking work (eg, the startup animation) a
            background task shows them instead.
*/
#include "Tab5.h"
#include "Tab5Home.h"
#include "Tab5Private.h"
#include <M5Unified.h>
#include <LittleFS.h>
#include <esp_task_wdt.h>
#include "Adafruit_ILI9341.h"
#include "Resistive_Touch_Screen.h"
#include "Audio_QSPI.h"
#include "Adafruit_SleepyDog.h"

// ----- GPS on ExtPort1
static const int GPS_RX_PIN = 49;   // from GPS "TX"
static const int GPS_TX_PIN = 50;   // to GPS "RX"

// ----- screen layout
static const int SCALE    = 3;
static const int IMAGE_W  = Adafruit_ILI9341::IMAGE_W;
static const int IMAGE_H  = Adafruit_ILI9341::IMAGE_H;
static const int MARGIN_X = (BUTTONS_X - IMAGE_W * SCALE) / 2;   // = 72, left of the buttons
static const int BAND     = 8;                              // most image rows to send at once

static const uint32_t FLUSH_INTERVAL = 30;    // msec between screen updates from the main loop
static const uint32_t FLUSH_OVERDUE  = 100;   // msec until the background task takes over
static const uint32_t TOUCH_INTERVAL = 10;    // msec between reading the touch panel

static Adafruit_ILI9341 *panel = nullptr;
static uint16_t *band          = nullptr;
static SemaphoreHandle_t flushMutex;
static int tappedButton        = BTN_NONE;

// M5GFX puts each smooth letter on the stack while drawing it: about 30 KB for the
// largest digits of the Home screen. The default of 8 KB crashes.
SET_LOOP_TASK_STACK_SIZE(64 * 1024);

bool tab5Night        = false;
bool tab5ImageVisible = true;
bool tab5ButtonsReady = false;
static volatile uint32_t lastFlush = 0;

// ========== startup ==========================================
void tab5Begin() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(3);
  M5.Display.fillScreen(TFT_BLACK);
  auto speaker          = M5.Speaker.config();
  speaker.magnification = 8;   // full volume = full signal; the library's own setting reaches only half
  M5.Speaker.config(speaker);
  M5.Speaker.begin();
  flushMutex = xSemaphoreCreateMutex();

  Serial1.setRxBufferSize(4096);   // must be large enough to cover slow screen updates
  Serial1.setPins(GPS_RX_PIN, GPS_TX_PIN);

  tab5StartSdCardCheck();
}

void tab5Lock() { xSemaphoreTake(flushMutex, portMAX_DELAY); }
void tab5Unlock() { xSemaphoreGive(flushMutex); }

void tab5SetBacklight(int brightness) {
  static int latest = 255;
  if (brightness < 0) {
    brightness = latest;   // day/night has changed
  }
  latest = brightness = constrain(brightness, 0, 255);
  M5.Display.setBrightness(tab5Night ? brightness * 90 / 255 : brightness);
}

// ========== screen ===========================================
static void flushTask(void *) {
  while (true) {
    delay(20);
    if (millis() - lastFlush > FLUSH_OVERDUE) {
      tab5Flush();
    }
  }
}

void Adafruit_ILI9341::begin(uint32_t) {
  image = (uint16_t *)heap_caps_calloc(IMAGE_W * IMAGE_H, sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  band  = (uint16_t *)heap_caps_malloc(IMAGE_W * SCALE * BAND * SCALE * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!image || !band) {
    Serial.println("Error, not enough memory for the screen");
    image = nullptr;
    return;
  }
  for (auto &row : dirty) {
    row = true;
  }
  panel = this;
  xTaskCreatePinnedToCore(flushTask, "flush", 8192, nullptr, 1, nullptr, 0);
}

// Convert from Griduino's current rotation to a position in the stored image.
// Rotations 2 and 3 are the same as 0 and 1 here, because setRotation() turns the whole screen.
void Adafruit_ILI9341::toImage(int &x, int &y) const {
  int x0 = x, y0 = y;
  if (rotation == 0 || rotation == 2) {   // used briefly by some screens, to draw sideways text
    x = y0;
    y = IMAGE_H - 1 - x0;
  }
}

void Adafruit_ILI9341::setRotation(uint8_t r) {
  Adafruit_GFX::setRotation(r);
  uint8_t wanted = (rotation >= 2) ? 1 : 3;   // M5GFX: 3 = landscape, 1 = the other way up
  if (M5.Display.getRotation() == wanted) {
    return;
  }
  tab5Lock();
  M5.Display.setRotation(wanted);
  M5.Display.fillScreen(TFT_BLACK);
  for (auto &row : dirty) {
    row = true;
  }
  tab5HomeInvalidate();
  tab5Unlock();
}

void Adafruit_ILI9341::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if (!image || x < 0 || y < 0 || x >= width() || y >= height()) {
    return;
  }
  int ix = x, iy = y;
  toImage(ix, iy);
  image[iy * IMAGE_W + ix] = color;
  dirty[iy]                = true;   // after the pixel, so the change is never missed
}

void Adafruit_ILI9341::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  // like the TFT library, a negative size extends left or up
  int x1 = (w < 0) ? x + w + 1 : x;
  int y1 = (h < 0) ? y + h + 1 : y;
  int x2 = min(x1 + abs(w), (int)width()) - 1;
  int y2 = min(y1 + abs(h), (int)height()) - 1;
  x1     = max(x1, 0);
  y1     = max(y1, 0);
  if (!image || x1 > x2 || y1 > y2) {
    return;
  }
  toImage(x1, y1);
  toImage(x2, y2);
  if (x1 > x2) {
    std::swap(x1, x2);
  }
  if (y1 > y2) {
    std::swap(y1, y2);
  }
  for (int row = y1; row <= y2; row++) {
    uint16_t *line = &image[row * IMAGE_W];
    std::fill(line + x1, line + x2 + 1, color);
    dirty[row] = true;
  }
}

// call only while locked
void tab5ClearAroundImage() {
  M5.Display.fillRect(0, 0, MARGIN_X, SCREEN_H, TFT_BLACK);
  M5.Display.fillRect(MARGIN_X + IMAGE_W * SCALE, 0, BUTTONS_X - MARGIN_X - IMAGE_W * SCALE, SCREEN_H, TFT_BLACK);
  if (panel) {
    for (auto &row : panel->dirty) {
      row = true;
    }
  }
}

// night colors for the older screens: keep the brightness, but in dim amber
static uint16_t nightColor(uint16_t c) {
  uint32_t light = 2 * (c >> 11) + 2 * ((c >> 5) & 63) + (c & 31);   // 0..219
  uint32_t red   = light * 27 / 219;
  uint32_t green = light * 30 / 219;
  uint32_t blue  = light * 7 / 219;
  return (red << 11) | (green << 5) | blue;
}

void tab5Flush() {
  if (!panel) {
    return;
  }
  tab5Lock();
  if (!tab5ImageVisible) {
    lastFlush = millis();
    tab5Unlock();
    return;
  }
  M5.Display.startWrite();
  int row = 0;
  while (row < IMAGE_H) {
    // gather a band of neighboring changed rows
    int count = 0;
    while (count < BAND && row + count < IMAGE_H && panel->dirty[row + count].exchange(false)) {
      const uint16_t *in = &panel->image[(row + count) * IMAGE_W];
      uint16_t *out      = &band[count * SCALE * IMAGE_W * SCALE];
      for (int x = 0; x < IMAGE_W; x++) {
        uint16_t c = tab5Night ? nightColor(in[x]) : in[x];
        out[3 * x] = out[3 * x + 1] = out[3 * x + 2] = c;
      }
      memcpy(out + IMAGE_W * SCALE, out, IMAGE_W * SCALE * sizeof(uint16_t));
      memcpy(out + 2 * IMAGE_W * SCALE, out, IMAGE_W * SCALE * sizeof(uint16_t));
      count++;
    }
    if (count > 0) {
      M5.Display.pushImage(MARGIN_X, row * SCALE, IMAGE_W * SCALE, count * SCALE, (const lgfx::rgb565_t *)band);
      row += count;
    } else {
      row++;
    }
  }
  M5.Display.endWrite();
  lastFlush = millis();
  tab5Unlock();
}

// ========== touch ============================================
bool Resistive_Touch_Screen::newScreenTap(ScreenPoint *pPoint, int orientation) {
  // Griduino calls this on nearly every pass of its main loop, which makes
  // it a good moment to show finished drawing
  if (millis() - lastFlush >= FLUSH_INTERVAL) {
    tab5Flush();
  }

  static uint32_t lastTouch = 0;
  if (millis() - lastTouch < TOUCH_INTERVAL) {
    return false;
  }
  lastTouch = millis();

  M5.update();
  if (M5.Touch.getCount() == 0) {
    return false;
  }
  auto touch = M5.Touch.getDetail(0);
  if (!touch.wasPressed()) {
    return false;
  }
  if (touch.x >= BUTTONS_X) {
    if (tab5ButtonsReady) {
      tappedButton = constrain(touch.y / (SCREEN_H / 4), 0, 3);
    }
    return false;
  }
  if (!tab5ImageVisible) {
    tab5PageTouched(touch.x, touch.y);
    return false;
  }
  if (touch.x < MARGIN_X || touch.x >= MARGIN_X + IMAGE_W * SCALE) {
    return false;   // black margin
  }
  int x = (touch.x - MARGIN_X) / SCALE;
  int y = constrain(touch.y / SCALE, 0, IMAGE_H - 1);
  pPoint->x = x;
  pPoint->y = y;
  return true;
}

int tab5TakeButton() {
  int button   = tappedButton;
  tappedButton = BTN_NONE;
  return button;
}

// ========== audio ============================================
static const int PCM_CHANNEL = 0;

int16_t *tab5AllocPcm(size_t numSamples) {
  return (int16_t *)heap_caps_malloc(numSamples * sizeof(int16_t), MALLOC_CAP_SPIRAM);
}

void tab5PlayPcm(int16_t *samples, size_t numSamples, uint32_t sampleRate) {
  // The speaker task may read a stopped sound for a moment longer,
  // so keep a few old buffers before releasing them
  static int16_t *recent[3] = {};
  static int next           = 0;
  M5.Speaker.playRaw(samples, numSamples, sampleRate, false, 1, PCM_CHANNEL, true);
  free(recent[next]);
  recent[next] = samples;
  next         = (next + 1) % 3;
}

bool tab5IsPcmPlaying() { return M5.Speaker.isPlaying((uint8_t)PCM_CHANNEL) > 0; }
void tab5StopPcm() { M5.Speaker.stop((uint8_t)PCM_CHANNEL); }

void tab5SetVolume(int percent) {
  // The wiper positions are 4 dB apart, which is too quiet at the low end for this small speaker,
  // so use 2 dB steps: signal = sqrt(position). The library squares its volume, hence the 4th root.
  M5.Speaker.setVolume((uint8_t)(255.0f * powf(constrain(percent, 0, 99) / 99.0f, 0.25f)));
}

// open a WAV file and leave the file position at the first sample
static fs::File openWave(WaveInfo *pInfo, const char *filename) {
  memset(pInfo, 0, sizeof(*pInfo));
  strlcpy(pInfo->filename, filename, sizeof(pInfo->filename));
  if (!LittleFS.exists(filename)) {
    return fs::File();
  }
  fs::File file   = LittleFS.open(filename, "r");
  pInfo->filesize = file.size();
  char id[4];
  uint32_t size;
  uint8_t format[16];
  file.seek(12);   // skip "RIFF" size "WAVE"
  while (file.read((uint8_t *)id, 4) == 4 && file.read((uint8_t *)&size, 4) == 4) {
    uint32_t start = file.position();
    if (memcmp(id, "fmt ", 4) == 0 && file.read(format, sizeof(format)) == sizeof(format)) {
      memcpy(&pInfo->samplesPerSec, &format[4], 4);
      pInfo->bytesPerSample = format[14] / 8;
    } else if (memcmp(id, "data", 4) == 0) {
      if (pInfo->bytesPerSample != 2 || pInfo->samplesPerSec <= 0) {
        break;   // only 16-bit audio is supported
      }
      pInfo->numSamples = min(size, (uint32_t)file.available()) / 2;
      pInfo->holdtime   = 1000000 / pInfo->samplesPerSec;
      return file;
    }
    file.seek(start + size + (size & 1));
  }
  return fs::File();
}

bool AudioQSPI::getInfo(WaveInfo *pInfo, const char *filename) {
  return (bool)openWave(pInfo, filename);
}

bool AudioQSPI::say(const char *text) {
  const int rate = 16000;             // all voice files have the same rate
  const int gap  = rate * 120 / 1000;   // silence after each letter
  char filename[32];
  WaveInfo info;

  size_t total = 0;
  for (const char *p = text; *p; p++) {
    snprintf(filename, sizeof(filename), "/audio/%c.wav", tolower(*p));
    if (!openWave(&info, filename) || info.numSamples <= 0 || info.samplesPerSec != rate) {
      return false;
    }
    total += info.numSamples + gap;
  }
  int16_t *samples = total ? tab5AllocPcm(total) : nullptr;
  if (!samples) {
    return false;
  }
  memset(samples, 0, total * sizeof(int16_t));
  size_t used = 0;
  for (const char *p = text; *p; p++) {
    snprintf(filename, sizeof(filename), "/audio/%c.wav", tolower(*p));
    fs::File file = openWave(&info, filename);
    if (!file || used + info.numSamples + gap > total) {
      free(samples);
      return false;
    }
    file.read((uint8_t *)&samples[used], info.numSamples * sizeof(int16_t));
    used += info.numSamples + gap;
  }
  tab5PlayPcm(samples, total, rate);   // replaces Morse code or speech that is still playing
  return true;
}
bool AudioQSPI::play(const char *filename) {
  WaveInfo info;
  fs::File file = openWave(&info, filename);
  if (!file || info.numSamples <= 0) {
    return false;
  }
  int16_t *samples = tab5AllocPcm(info.numSamples);
  if (!samples) {
    return false;
  }
  file.read((uint8_t *)samples, info.numSamples * 2);
  tab5PlayPcm(samples, info.numSamples, info.samplesPerSec);

  uint32_t limit = info.numSamples * 1000UL / info.samplesPerSec + 500;
  for (uint32_t start = millis(); tab5IsPcmPlaying() && millis() - start < limit;) {
    delay(5);
  }
  return true;
}

// ========== watchdog =========================================
Tab5Watchdog Watchdog;
RTC_NOINIT_ATTR uint32_t tab5BackupRam[8];

int Tab5Watchdog::enable(int periodMs) {
  esp_task_wdt_config_t config = {};
  config.timeout_ms            = periodMs;
  config.idle_core_mask        = 0;   // watch only Griduino's main loop
  config.trigger_panic         = true;
  if (esp_task_wdt_reconfigure(&config) != ESP_OK && esp_task_wdt_init(&config) != ESP_OK) {
    return 0;
  }
  if (esp_task_wdt_status(NULL) != ESP_OK && esp_task_wdt_add(NULL) != ESP_OK) {
    return 0;
  }
  running = true;
  return periodMs;
}

void Tab5Watchdog::disable() {
  if (esp_task_wdt_delete(NULL) == ESP_OK) {
    running = false;
  }
}

void Tab5Watchdog::reset() { esp_task_wdt_reset(); }

uint8_t Tab5Watchdog::resetCause() {
  switch (esp_reset_reason()) {
  case ESP_RST_POWERON:
    return 0x01;   // POR
  case ESP_RST_BROWNOUT:
    return 0x04;   // BO_VDD
  case ESP_RST_PANIC:
    return 0x08;   // reported as "Program crash", see model_watchdog.h
  case ESP_RST_INT_WDT:
  case ESP_RST_TASK_WDT:
  case ESP_RST_WDT:
    return 0x20;   // WDT
  case ESP_RST_SW:
    return 0x40;   // SYST
  case ESP_RST_DEEPSLEEP:
    return 0x80;   // BACKUP
  default:
    return 0x10;   // EXT, includes USB reset
  }
}
