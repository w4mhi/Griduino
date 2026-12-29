# Q4/Q6 digest (web researcher, accessed 2026-12-29)
T5 docs.m5stack.com/en/core/Tab5 | NX nuttx.incubator.apache.org .../esp32p4-tab5 | EB espboards.dev/esp32/m5stack-tab5 | GN en/module/Module_GNSS | PC en/guide/module_gnss/pins_change | G21 en/module/Module_GPS_v2.1 | UG en/unit/Unit-GPS%20v1.1 | E4 en/unit/Unit_ENV-IV | E3 en/unit/Unit_ENV-III | A1/A2 learn.adafruit.com/adafruit-bmp388-bmp390-bmp3xx/{overview,pinouts}
Tab5: P4 360MHz dual, 16MB flash, 32MB PSRAM; silicon v1.0 [NX]; C6 over SDIO; 5" 1280x720 MIPI-DSI; panels ILI9881C+GT911 (2025-05-09), ST7123 (2025-10-14), ST7121 (2026-04-28), needs M5Unified>=0.2.23 M5GFX>=0.2.30.
Audio ES8388/ES7210/NS4150B 1W. microSD SDIO G39-44. RTC RX8130CE 0x32 supercap. BMI270 0x68. NP-F550 2000mAh, ~6h at 50% + WiFi; charges only while powered on; <6V protection. 128x80x12mm. Price $60 typical [EB, low].
Port A: yellow G53 white G54, 5V. M5-Bus: G16 G17 G45 G52 G37 G38 G6 G7 G2 G3 G4 G47 G48 G35(boot) G51 G5 G18 G19, internal I2C G31/G32. EXT5V_EN on expander 0x43 P2. Internal I2C addrs 0x10 0x14/0x55 0x32 0x40 0x41 0x43 0x44 0x68.
Module GNSS M135: NEO-M9N 38400 8N1 25Hz PPS + BMP280 0x76 + BMI270 0x68/0x69 + BMM150. Module TXD can land on G16,G7,G48,G51; RXD G6,G2,G47,G35 (cross-match, medium). BMI270 0x68 collides with Tab5's; 0x69 free.
Unit GPS v1.1 AT6668 115200 10Hz NMEA, Port C, no PPS. Module GPS v2.1 AT6668 PPS. ENV IV BMP280 0x76 +-1hPa; ENV III QMP6988 0x70; BMP390 0x77/0x76.
No GNSS page mentions Tab5. Gaps: nits, sunlight readability, RTC retention, Ext.Port official pinout, live price.
