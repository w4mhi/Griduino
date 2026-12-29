#pragma once
/*
  File:     Adafruit_ILI9341.h (Tab5 replacement)

  Purpose:  Same drawing interface as the Adafruit TFT library, but it draws into a
            320x240 image in memory. Tab5.cpp shows that image at 3x (960x720).
*/
#include <Adafruit_GFX.h>
#include <atomic>

#define ILI9341_TFTWIDTH  240
#define ILI9341_TFTHEIGHT 320

#define ILI9341_BLACK       0x0000
#define ILI9341_NAVY        0x000F
#define ILI9341_DARKGREEN   0x03E0
#define ILI9341_DARKCYAN    0x03EF
#define ILI9341_MAROON      0x7800
#define ILI9341_PURPLE      0x780F
#define ILI9341_OLIVE       0x7BE0
#define ILI9341_LIGHTGREY   0xC618
#define ILI9341_DARKGREY    0x7BEF
#define ILI9341_BLUE        0x001F
#define ILI9341_GREEN       0x07E0
#define ILI9341_CYAN        0x07FF
#define ILI9341_RED         0xF800
#define ILI9341_MAGENTA     0xF81F
#define ILI9341_YELLOW      0xFFE0
#define ILI9341_WHITE       0xFFFF
#define ILI9341_ORANGE      0xFD20
#define ILI9341_GREENYELLOW 0xAFE5
#define ILI9341_PINK        0xFC18

class Adafruit_ILI9341 : public Adafruit_GFX {
public:
  static const int IMAGE_W = 320;   // the image is always stored as unflipped landscape
  static const int IMAGE_H = 240;

  Adafruit_ILI9341(int8_t cs, int8_t dc, int8_t rst = -1)
      : Adafruit_GFX(ILI9341_TFTWIDTH, ILI9341_TFTHEIGHT) {}

  void begin(uint32_t freq = 0);
  void setRotation(uint8_t r) override;
  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override { fillRect(x, y, w, 1, color); }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override { fillRect(x, y, 1, h, color); }
  void fillScreen(uint16_t color) override { fillRect(0, 0, width(), height(), color); }

  // used by Tab5.cpp
  uint16_t *image = nullptr;
  std::atomic<bool> dirty[IMAGE_H];   // rows changed since they were last shown

private:
  void toImage(int &x, int &y) const;
};
