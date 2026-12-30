#pragma once   // Please format this file with clang before check-in to GitHub

// ---------- Hardware Wiring ----------
/*                                Arduino       Adafruit
  ___Label__Description______________Mega_______Feather M4__________Resource____
TFT Power:
   GND  - Ground                  - ground      - Gnd  (J2 Pin 13)
   VIN  - VCC                     - 5v          - Vusb (J5 Pin 10)
TFT SPI:
   SCK  - SPI Serial Clock        - Digital 52  - SCK (J2 Pin 6)  - uses hardware SPI
   MISO - SPI Master In Slave Out - Digital 50  - MI  (J2 Pin 4)  - uses hardware SPI
   MOSI - SPI Master Out Slave In - Digital 51  - MO  (J2 Pin 5)  - uses hardware SPI
   CS   - SPI Chip Select         - Digital 10  - D5  (Pin 3 J5)
   D/C  - SPI Data/Command        - Digital  9  - D12 (Pin 8 J5)
TFT MicroSD:
   CD   - SD Card Detection       - Digital  8  - D10 (Pin 6 J5)
   CCS  - SD Card Chip Select     - Digital  7  - D11 (Pin 7 J5)
TFT Backlight:
   BL   - Backlight               - Digital 12  - D4  (J2 Pin 1)  - uses hardware PWM
TFT Resistive touch:
   X+   - Touch Horizontal axis   - Digital  4  - A3  (Pin 4 J5)
   X-   - Touch Horizontal        - Analog  A3  - A4  (J2 Pin 8)  - uses analog A/D
   Y+   - Touch Vertical axis     - Analog  A2  - A5  (J2 Pin 7)  - uses analog A/D
   Y-   - Touch Vertical          - Digital  5  - D9  (Pin 5 J5)
TFT No connection:
   3.3  - 3.3v output             - n/c         - n/c
   RST  - Reset                   - n/c         - n/c
   IM0/3- Interface Control Pins  - n/c         - n/c
GPS:
   VIN  - VCC                     - 5v          - Vin
   GND  - Ground                  - ground      - ground
   >RX  - data into GPS           - TX1 pin 18  - TX  (J2 Pin 2)  - uses hardware UART
   <TX  - data out of GPS         - RX1 pin 19  - RX  (J2 Pin 3)  - uses hardware UART
BMP388/BMP390:
   CS   - barometer chip select   - Digital 13  - D13             - shared with onboard LED
Audio Out:
   DAC0 - audio signal            - n/a         - A0  (J2 Pin 12) - uses onboard digital-analog converter
Digital potentiometer:
   VINC - volume increment        - n/a         - D6
   VUD  - volume up/down          - n/a         - A2
   CS   - volume chip select      - n/a         - A1
On-board lights:
   LED  - red activity led        - Digital 13  - D13             - reserved for onboard LED
   NP   - NeoPixel                - n/a         - D8              - reserved for onboard NeoPixel
*/

/* "Ultimate GPS" pin wiring is connected to a dedicated hardware serial port
    available on an Arduino Mega, Arduino Feather and others.

    The "Ultimate GPS" LED indicates status:
        1-sec blink = searching for satellites
        15-sec blink = position fix found
*/

// TFT display and SD card share the hardware SPI interface, and have
// separate 'select' pins to identify the active device on the bus.

#if defined(GRIDUINO_PYPORTAL)
// Adafruit PyPortal pin definitions, the display has an 8-bit parallel connection
// https://learn.adafruit.com/adafruit-pyportal/pinouts
#define TFT_D0  34   // TFT first of 8 data pins
#define TFT_WR  26   // TFT write strobe
#define TFT_RD  9    // TFT read strobe
#define TFT_RST 24   // TFT reset
#define TFT_BL  25   // TFT backlight
#define TFT_CS  11   // TFT chip select pin
#define TFT_DC  10   // TFT display/command pin
#define BMP_CS  -1   // the optional barometer uses I2C

#define SD_CD  33   // SD card detect pin
#define SD_CCS 32   // SD card select pin

#define SPEAKER_ENABLE 50   // HIGH = turn on the speaker amplifier

#elif defined(SAMD_SERIES)
// Adafruit Feather M4 Express pin definitions
// To compile for Feather M0/M4, install "additional boards manager"
// https://learn.adafruit.com/adafruit-feather-m4-express-atsamd51/setup

#define TFT_BL 4    // TFT backlight
#define TFT_CS 5    // TFT chip select pin
#define TFT_DC 12   // TFT display/command pin
#define BMP_CS 13   // BMP388 sensor, chip select

#define SD_CD  10   // SD card detect pin - Feather
#define SD_CCS 11   // SD card select pin - Feather

#elif defined(GRIDUINO_TAB5)
// M5Stack Tab5: the display, touch and audio are handled by tab5/lib/Tab5Hardware,
// so these pin numbers are only placeholders for the constructors
#define TFT_BL -1
#define TFT_CS -1
#define TFT_DC -1
#define BMP_CS -1

#else
#warning You need to define pins for your SPI bus hardware
#endif

// ------- Barometer
#define HAS_BAROMETER 1   // on the Tab5 and PyPortal it is optional

// ------- TFT backlight, 0..255
#if defined(GRIDUINO_TAB5)
#include <Tab5.h>
inline void setBacklight(int brightness) { tab5SetBacklight(brightness); }
#else
inline void setBacklight(int brightness) { analogWrite(TFT_BL, brightness); }
#endif

// ------- display class
#if defined(GRIDUINO_PYPORTAL)
#include <SmoothDisplay.h>
typedef SmoothDisplay TftDisplay;   // Adafruit_ILI9341 with smooth text
#else
#include <Adafruit_ILI9341.h>
typedef Adafruit_ILI9341 TftDisplay;
#endif

// ------- speaker volume, for hardware without a volume chip
// input and output: audio sample as distance from the DAC's midpoint
#if defined(GRIDUINO_PYPORTAL)
#include <PyPortal.h>
inline int applyVolume(int sample) { return pyportalScale(sample); }
#else
inline int applyVolume(int sample) { return sample; }
#endif

// ------- TFT 4-Wire Resistive Touch Screen configuration parameters
#define XP_XM_OHMS 0   // Set to zero to receive raw pressure measurements

#define START_TOUCH_PRESSURE 200   // Minimum pressure threshold considered start of "press"
#define END_TOUCH_PRESSURE   50    // Maximum pressure threshold required before end of "press"

#if defined(GRIDUINO_PYPORTAL)
#define X_MIN_OHMS 170   // measured by tapping the four corners
#define X_MAX_OHMS 880
#define Y_MIN_OHMS 80
#define Y_MAX_OHMS 905
#else
#define X_MIN_OHMS 100   // Expected range on touchscreen's X-axis readings
#define X_MAX_OHMS 900
#define Y_MIN_OHMS 100   // Expected range on touchscreen's Y-axis readings
#define Y_MAX_OHMS 900
#endif

#if defined(GRIDUINO_TAB5)
#define PIN_XP       -1
#define PIN_XM       -1
#define PIN_YP       -1
#define PIN_YM       -1
#define PIN_NEOPIXEL -1
#define NUMPIXELS    0
#define PIN_VCS      0
#define PIN_VUD      0
#define PIN_VINC     0
#elif defined(GRIDUINO_PYPORTAL)
// ---------- Touch Screen pins - PyPortal
// Griduino's X axis is the short side of the screen, and Y is the long side
#define PIN_XP A5   // Adafruit "XL"
#define PIN_XM A7   // Adafruit "XR"
#define PIN_YP A6   // Adafruit "YU"
#define PIN_YM A4   // Adafruit "YD"

#define DAC_PIN     DAC0   // onboard DAC0 == pin A0
#define PIN_SPEAKER DAC0   // uses DAC
#define RED_LED     13     // diagnostics RED LED

#define NUMPIXELS 1
#define PIN_NEOPIXEL 2

// there is no volume chip, see DS1804.h in pyportal/lib
#define PIN_VCS  0
#define PIN_VUD  0
#define PIN_VINC 0
#else
// ---------- Touch Screen pins - Feather M4
#define PIN_XP      A3     // Touchscreen X+ can be a digital pin
#define PIN_XM      A4     // Touchscreen X- must be an analog pin, use "An" notation
#define PIN_YP      A5     // Touchscreen Y+ must be an analog pin, use "An" notation
#define PIN_YM      9      // Touchscreen Y- can be a digital pin

// ---------- Audio output pins
#define DAC_PIN     DAC0   // onboard DAC0 == pin A0
#define PIN_SPEAKER DAC0   // uses DAC

// ---------- Coin battery voltage sensor
#define BATTERY_ADC A2     // PCB v4 has no battery voltage sensor, PCB v7+ has it

// ---------- Feather M4 onboard lights
#define RED_LED 13   // diagnostics RED LED

// ---------- neopixel
#define NUMPIXELS 1   // Feather M4 has one NeoPixel on board
// define PIN_NEOPIXEL 8     // already defined in Feather's board variant.h

// ---------- Digital potentiometer
// Adafruit Feather M4 Express pin definitions
#define PIN_VCS A1   // volume chip select
#define PIN_VUD A2   // volume up/down
#define PIN_VINC 6   // volume increment, Feather M4 Express
#endif
