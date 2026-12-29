# Q5 digest (web researcher, accessed 2026-12-29; sources = GitHub repos at HEAD, Espressif docs, M5Stack docs)
Core: arduino-esp32 4.0.0 (2026-11-19, IDF 6.1), 3.3.13 (2026-11-17); board m5stack_tab5; M5Stack package M5Tab5 3.2.0..3.3.10-a. Chip variant <v3.00 = esp32p4_es 360MHz. pioarduino 61.04.00 / 55.03.313 has m5stack-tab5-p4.json; official espressif32 9.0.0 no tab5 board file.
WiFi via ESP-Hosted; open issue M5Tab5-UserDemo#20 (WiFi stops until reboot).
M5GFX/M5Unified 0.3.2 (2026-12-23). Native 720x1280 portrait. Needs PSRAM. API near Adafruit_GFX; no getTextBounds, GFXcanvas, drawRGBBitmap. Sprites pushRotateZoom. Speaker playRaw/tone/playWav/setVolume. Rtc, Power.
Issues: flicker core >=3.3.6 (M5GFX#185, arduino-esp32#12417) no confirmed fix; ghost touch on ST7121 (M5GFX#418) open.
P4: no DAC; esp_task_wdt; esp_reset_reason; RTC_NOINIT_ATTR; LittleFS/FFat; SD_MMC.
Libs: ILI9341 not applicable; Audio_QSPI hard DAC0; Resistive_Touch_Screen not applicable; SleepyDog esp32 ok; SPIFlash FAT partition; GPS, BMP3XX, elapsedMillis, TimeLib arch * no limit found; none declares P4. sha204_i2c not found.
