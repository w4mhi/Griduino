#pragma once
/*
  File:     SmoothDisplay.h

  Purpose:  The PyPortal's display, with smooth (anti-aliased) text.
            It is used exactly like Adafruit_ILI9341. Select a smooth font with setFont(&smoothSmall.gfx).

  The edge of a smooth letter is a mix of the text color and the color behind it. The display cannot tell
  us what is behind the text, so this class remembers the most recently filled areas (screen, buttons...).
*/
#include <Adafruit_ILI9341.h>

struct SmoothFont {
  GFXfont gfx;               // sizes of the letters, for getTextBounds(). It has no bitmap. Must be the first member
  const uint8_t *bits;       // 4 bits per pixel, 0=background, 15=text color
  const uint32_t *offsets;   // where each letter starts in 'bits'
};
extern const SmoothFont smoothSmallest, smoothSmall, smoothBig, smoothGiant;   // SmoothFonts.cpp

class SmoothDisplay : public Adafruit_ILI9341 {
public:
  using Adafruit_ILI9341::Adafruit_ILI9341;
  using Print::write;
  size_t write(uint8_t c) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
  void writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;   // used by fillRoundRect()

private:
  struct Area {
    int16_t x0, y0, x1, y1;   // corners in portrait orientation, x1,y1 are outside of the area
    uint16_t color;
  };
  static const int MAX_AREAS = 24;
  Area areas[MAX_AREAS];   // oldest first
  int numAreas = 0;

  Area toPortrait(int x, int y, int w, int h, uint16_t color);
  void remember(int x, int y, int w, int h, uint16_t color);
  uint16_t colorBehind(int x, int y);
  void drawLetter(const SmoothFont *font, int index, int x, int y);
};
