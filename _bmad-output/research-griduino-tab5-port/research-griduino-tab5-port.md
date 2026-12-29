---
title: 'Recon: Griduino firmware and M5Stack Tab5'
topic: Griduino firmware and M5Stack Tab5
sources: [codebase, web]
repository: Griduino
branch: feat/m5
commit: a858e2f6360c31686fba3f6dff7d0a6586b189b3
ask: Can Griduino be adapted for the M5Stack Tab5?
status: complete
validation: normal
claims:
  disputed: 3
  unverified: 1
  verified: 39
created: '2026-12-29'
updated: '2026-12-29'
---

# Recon: Griduino firmware and M5Stack Tab5

## Questions

1. Which code depends on Feather M4 (SAMD51) hardware or its peripherals, and which code does not?
2. How do the views depend on display size, touch type and the drawing library?
3. What did the `rp2040` and `stm32` branches change relative to `master`?
4. What hardware does the M5Stack Tab5 provide?
5. What is the support status of the Arduino core, M5Unified/M5GFX and Griduino's libraries on the Tab5?
6. Which GPS and barometer modules connect to the Tab5, and over which pins?

Nothing was compiled and no hardware was tested. The branch history (question 3) was researched by the lead, then checked by a separate verifier.

## 1. Hardware dependencies

Two files contain an explicit `#error` for any chip other than the SAMD51: `morse_dac.cpp:329-331 (DACMorseSender) @ a858e2f` and `model_watchdog.h:70-75 (WatchdogTimer) @ a858e2f`. Other SAMD51-only code has no such check. The display, SD and barometer pins exist only for `SAMD_SERIES`: `hardware.h:58-73 (SAMD_SERIES) @ a858e2f`.

| Area | What the code uses | Evidence |
|---|---|---|
| Display | Concrete `Adafruit_ILI9341` type in the base class and all views | `view.h:30 (View) @ a858e2f`, `TextField.cpp:18 (tft) @ a858e2f` |
| Touch | One read in the main loop; views receive screen coordinates only | `Griduino.ino:848-856 (newScreenTap) @ a858e2f` |
| Morse audio | Timer TC4 and DAC registers, 16 kHz interrupt | `morse_dac.cpp:368-421 (initTimer) @ a858e2f`, `morse_dac.cpp:459-500 (TC4_Handler) @ a858e2f` |
| Speech | `AudioQSPI` playing `/audio/*.wav` | `Griduino.ino:451-459 (sayGrid) @ a858e2f` |
| Storage | Two source files open the flash chip: settings and data files through a fixed QSPI transport, and the reformat code through `flash_config.h` | `save_restore.cpp:42-44 (gFlash) @ a858e2f`, `ff_SdFat_format.cpp:41-43 (flash) @ a858e2f` |
| Reboot to bootloader | Writes a magic value to SAMD51 RAM, then resets the chip | `cfg_reboot.h:165-166 (NVIC_SystemReset) @ a858e2f` |
| Saved settings | Raw bytes after a filename and version header; two files contain whole C++ objects | `save_restore.cpp:153-163 (writeConfig) @ a858e2f`, `model_gps.h:171 (save) @ a858e2f`, `view_ten_mile_alert.h:407 (saveConfig) @ a858e2f` |
| GPS | MTK-specific setup commands; library fields read directly by views | `model_gps.h:104-157 (begin) @ a858e2f`, `view_time.h:138-140 (updateScreen) @ a858e2f` |
| Barometer | BMP3XX driver, SPI first, then I2C | `model_baro.h:111-117 (begin) @ a858e2f` |
| Watchdog record | SAMD51 backup RAM at a fixed address | `model_watchdog.h:120-131 (BKUPRAM_ADDR) @ a858e2f` |

The grid math, date helpers, breadcrumb trail, view manager and Morse code table contain no direct SAMD51 register use. The barometer history record contains a `time_t`, so its size depends on the platform: `constants.h:159-163 (BaroReading) @ a858e2f`.

## 2. Screens

There are 25 view objects, 11 of them settings screens: `view_order.h:33-57 (viewTable) @ a858e2f`. Screen size is a fixed 320x240 definition: `constants.h:20-23 (gScreenWidth) @ a858e2f`. Many coordinates are literals, for example the barometer graph: `view_baro.h:144-162 (ViewBaro) @ a858e2f`.

Drawing is immediate-mode in RGB565, through 26 distinct Adafruit-style methods. A search for canvas or sprite classes and for pixel read-back found no matches.

Four views change the screen rotation briefly to draw vertical text: `view_altimeter.h:347-354 (setRotation) @ a858e2f`, `view_events.h:374-381 (setRotation) @ a858e2f`, `view_sat_count.h:228-249 (setRotation) @ a858e2f` and `view_ten_mile_alert.h:350-357 (setRotation) @ a858e2f`.

A 320x240 image enlarged three times measures 960x720, which matches the Tab5's 720-pixel short side.

## 3. Earlier ports

Neither branch holds a commit that is missing from `a858e2f`. The tips are `19be12d "changed all PROGRAM_VERSION to v1.12"` and `c2a5511 "add example storing serial number using crypto chip"`.

The RP2040 board was shelved in `7e62db8 "version 1.13: snapshot code as we shelve our rp2040 version"`. Its pins left `hardware.h` in `9134b9f "removed RP2040"` and `456e2a6 "restore #define BATTERY_ADC so it can compile again"`.

RP2040 guards in `Griduino.ino` skip creating the volume, Morse and speech objects: `Griduino.ino:199-224 (ARDUINO_ADAFRUIT_FEATHER_RP2040) @ a858e2f`. Later uses are unguarded: `Griduino.ino:386-387 (dacMorse) @ a858e2f`. An ESP32 flash branch is also present, but only the reformat code uses it: `flash_config.h:35-38 (ARDUINO_ARCH_ESP32) @ a858e2f`. Settings storage does not: `save_restore.cpp:42 (flTransport) @ a858e2f`.

## 4. Tab5 hardware

- **Processor:** dual-core ESP32-P4 at up to 360 MHz, 16 MB flash, 32 MB PSRAM [1]. A separate Tab5X uses newer silicon at 400 MHz [2].
- **Display and touch:** 5-inch 1280x720 MIPI-DSI, in three revisions: ILI9881C with GT911, ST7123 and ST7121 [1]. The panel is natively portrait [3].
- **Audio:** ES8388 codec, amplifier and 1 W speaker [1].
- **Storage and clock:** microSD slot and an RX8130CE clock backed by a supercapacitor [1].
- **Power:** the kit's 2000 mAh battery runs for about 6 hours at 50% brightness with Wi-Fi on (medium confidence, vendor figure). The device charges only while powered on [1].
- **Radios:** Wi-Fi goes through a separate ESP32-C6 [1].

The pages read gave no brightness in nits and no sunlight-readability figure.

## 5. Software support

**Core and board libraries.** Arduino core 4.0.0 was released on 2026-11-19 and 3.3.13 on 2026-11-17 [4]. The core has an `m5stack_tab5` board entry [5]. M5GFX and M5Unified are both at 0.3.2, dated 2026-12-23 [6][7].

**Drawing.** M5GFX has Adafruit-style primitives, `setFont`, bundled FreeSans fonts and sprites with `pushRotateZoom`. It has no `getTextBounds` [3].

**Audio.** The ESP32-P4 has no DAC [8]. M5Unified plays raw samples, tones and WAV data, and sets the volume [9].

**Watchdog.** The ESP32-P4 supports reset reasons [10] and `RTC_NOINIT_ATTR` memory [11].

| Library | Finding |
|---|---|
| Adafruit_ILI9341, Resistive_Touch_Screen | Written for parts the Tab5 does not have [1] |
| Audio_QSPI | Writes directly to `DAC0` [12] |
| Adafruit_GPS | No architecture limit found; ESP32-P4 is not named (medium confidence) [13] |
| Adafruit_BMP3XX | No architecture limit found; ESP32-P4 is not named (medium confidence) [14] |

**Reported problems.**
- Flicker is reported from core 3.3.6 onward; the same code worked on 3.3.5 [15]. One user says M5GFX 0.2.20 or later fixed it on an ST7123 unit [16]. No maintainer confirmation was found (low confidence).
- False touches are reported on one ST7121 unit in an open issue. The reporter traced a recurring group of them to a background task in their own firmware and stopped that group by moving the task. Another user saw none on one ST7121 and one ST7123 unit [17].
- Wi-Fi can stop until reboot when internal memory runs short, according to an open report. A contributor suggested newer Wi-Fi firmware, but no test of it is reported (medium confidence) [18].

## 6. GPS and barometer

| Option | GPS | Barometer | Connection |
|---|---|---|---|
| Module GNSS | NEO-M9N, 38400 baud | BMP280 at 0x76 | M5-Bus [19] |
| Unit GPS v1.1 | AT6668, 115200 baud, up to 10 Hz | None | 4-wire connector [20] |
| Adafruit BMP390 | None | BMP390, 0x77 or 0x76 | I2C [21] |

The NEO-M9N sends GGA, GLL, GSA, GSV, RMC, VTG and TXT sentences by default [22]. The Module GNSS barometer is a BMP280; Griduino's driver is for the BMP3XX family.

Port A provides G53, G54 and 5 V. The M5-Bus I2C pins, G31 and G32, are the Tab5's internal bus, which already has a BMI270 at 0x68 [1]. Module GNSS also has a BMI270 at 0x68, with a switch to 0x69 [19].

Comparing the two pin lists, the module's transmit line can reach G16, G7, G48 or G51, and its receive line G6, G2, G47 or G35 (medium confidence) [1][19]. The Arduino core's Tab5 pin file marks G35 as a boot-mode pin [23]. None of the GPS product pages read mention the Tab5.

## Open questions

- Is the Tab5 screen readable in direct sunlight?
- Does Module GNSS fit and work on the Tab5's M5-Bus?
- Which pin does each Module GNSS switch position select on the Tab5?
- Does flicker occur with M5GFX 0.3.2 and current Arduino cores?
- Do M5GFX text baselines match Adafruit_GFX for the existing layouts?
- Do Adafruit_GPS and Adafruit_BMP3XX compile and run on the ESP32-P4?
- How long does the clock keep time with the battery removed?

## Source appendix

| [n] | supports | publisher | pub date | accessed | confidence |
|---|---|---|---|---|---|
| [1] | Tab5 hardware and pins | [M5Stack](https://docs.m5stack.com/en/core/Tab5) | 2026-04-28 | 2026-12-29 | high |
| [2] | Tab5X | [M5Stack](https://github.com/m5stack/M5Tab5-UserDemo) | unknown | 2026-12-29 | medium |
| [3] | M5GFX API and panel | [M5Stack](https://github.com/m5stack/M5GFX) | 2026-12-23 | 2026-12-29 | high |
| [4] | Arduino core releases | [Espressif](https://github.com/espressif/arduino-esp32/releases) | 2026-11-19 | 2026-12-29 | high |
| [5] | Tab5 board entry | [Espressif](https://github.com/espressif/arduino-esp32/blob/master/boards.txt) | 2026-12-23 | 2026-12-29 | high |
| [6] | M5GFX version | [M5Stack](https://github.com/m5stack/M5GFX/releases) | 2026-12-23 | 2026-12-29 | high |
| [7] | M5Unified version | [M5Stack](https://github.com/m5stack/M5Unified/releases) | 2026-12-23 | 2026-12-29 | high |
| [8] | No DAC | [Espressif](https://raw.githubusercontent.com/espressif/esp-idf/v5.5.5/components/soc/esp32p4/include/soc/soc_caps.h) | unknown | 2026-12-29 | high |
| [9] | Speaker API | [M5Stack](https://github.com/m5stack/M5Unified/blob/master/src/utility/Speaker_Class.hpp) | 2026-12-23 | 2026-12-29 | high |
| [10] | Reset reasons | [Espressif](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/system/misc_system_api.html) | unknown | 2026-12-29 | high |
| [11] | RTC_NOINIT_ATTR | [Espressif](https://raw.githubusercontent.com/espressif/esp-idf/master/components/esp_common/include/esp_attr.h) | unknown | 2026-12-29 | high |
| [12] | Audio_QSPI and DAC0 | [barry-ha](https://github.com/barry-ha/Audio_QSPI) | 2024-01-27 | 2026-12-29 | high |
| [13] | GPS library | [Adafruit](https://github.com/adafruit/Adafruit_GPS) | 2026-09-16 | 2026-12-29 | medium |
| [14] | Barometer library | [Adafruit](https://github.com/adafruit/Adafruit_BMP3XX) | 2025-02-12 | 2026-12-29 | medium |
| [15] | Flicker report | [M5GFX issue](https://github.com/m5stack/M5GFX/issues/185) | 2026-04 | 2026-12-29 | low |
| [16] | Flicker fix report | [M5GFX issue](https://github.com/m5stack/M5GFX/issues/197) | 2026-05-19 | 2026-12-29 | low |
| [17] | False touches | [M5GFX issue](https://github.com/m5stack/M5GFX/issues/418) | 2026-12-29 | 2026-12-29 | medium |
| [18] | Wi-Fi stops | [M5Tab5-UserDemo issue](https://github.com/m5stack/M5Tab5-UserDemo/issues/20) | 2026-10-26 | 2026-12-29 | medium |
| [19] | Module GNSS | [M5Stack](https://docs.m5stack.com/en/module/Module_GNSS) | unknown | 2026-12-29 | high |
| [20] | Unit GPS v1.1 | [M5Stack](https://docs.m5stack.com/en/unit/Unit-GPS%20v1.1) | unknown | 2026-12-29 | high |
| [21] | BMP390 addresses | [Adafruit](https://learn.adafruit.com/adafruit-bmp388-bmp390-bmp3xx/pinouts) | unknown | 2026-12-29 | high |
| [22] | NEO-M9N defaults | [u-blox (SparkFun copy)](https://cdn.sparkfun.com/assets/5/d/7/8/3/NEO-M9N_Integrationmanual__UBX-19014286_.pdf) | unknown | 2026-12-29 | high |
| [23] | Boot-mode pin | [Espressif](https://github.com/espressif/arduino-esp32/blob/master/variants/m5stack_tab5/pins_arduino.h) | 2026-12-23 | 2026-12-29 | high |

## Staleness map

| Claims | Class | Re-check by |
|---|---|---|
| Arduino core, M5GFX and M5Unified versions | versions | 2027-03-01 |
| Flicker reports | empirical | 2027-05-01 |
| False-touch report | empirical | 2027-12-01 |
| Hardware, API and pin claims | structural | 2029-12-01 |
