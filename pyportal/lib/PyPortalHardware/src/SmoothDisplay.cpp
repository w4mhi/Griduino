#include "SmoothDisplay.h"

static const SmoothFont *const smoothFonts[] = {&smoothSmallest, &smoothSmall, &smoothBig, &smoothGiant,
                                                &smoothTiny};

// ----- remember the filled areas
// Portrait orientation is used because some pages rotate the display to write vertical text
SmoothDisplay::Area SmoothDisplay::toPortrait(int x, int y, int w, int h, uint16_t color) {
  int x2 = x + w, y2 = y + h;
  int px0, py0, px1, py1;
  switch (getRotation()) {
  case 1:
    px0 = _height - y2, px1 = _height - y, py0 = x, py1 = x2;
    break;
  case 2:
    px0 = _width - x2, px1 = _width - x, py0 = _height - y2, py1 = _height - y;
    break;
  case 3:
    px0 = y, px1 = y2, py0 = _width - x2, py1 = _width - x;
    break;
  default:
    px0 = x, px1 = x2, py0 = y, py1 = y2;
    break;
  }
  return Area{(int16_t)px0, (int16_t)py0, (int16_t)px1, (int16_t)py1, color};
}

void SmoothDisplay::remember(int x, int y, int w, int h, uint16_t color) {
  if (w < 16 || h < 12) {
    return;   // too small to have text on it
  }
  Area a = toPortrait(x, y, w, h, color);

  // forget the areas that are now completely covered
  int kept = 0;
  for (int ii = 0; ii < numAreas; ii++) {
    const Area &b = areas[ii];
    if (!(b.x0 >= a.x0 && b.y0 >= a.y0 && b.x1 <= a.x1 && b.y1 <= a.y1)) {
      areas[kept++] = b;
    }
  }
  numAreas = kept;

  // nothing new if it has the same color as what is behind it, for example when text is erased
  for (int ii = numAreas - 1; ii >= 0; ii--) {
    const Area &b = areas[ii];
    if (a.x0 >= b.x0 && a.y0 >= b.y0 && a.x1 <= b.x1 && a.y1 <= b.y1) {
      if (a.color == b.color) {
        return;
      }
      break;
    }
    if (a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1) {
      break;   // it covers a part of another area
    }
  }

  if (numAreas == MAX_AREAS) {   // forget the oldest, but keep the first one: it is the whole screen
    memmove(&areas[1], &areas[2], (MAX_AREAS - 2) * sizeof(Area));
    numAreas--;
  }
  areas[numAreas++] = a;
}

uint16_t SmoothDisplay::colorBehind(int x, int y) {
  Area p = toPortrait(x, y, 1, 1, 0);
  for (int ii = numAreas - 1; ii >= 0; ii--) {
    const Area &b = areas[ii];
    if (p.x0 >= b.x0 && p.x0 < b.x1 && p.y0 >= b.y0 && p.y0 < b.y1) {
      return b.color;
    }
  }
  return ILI9341_BLACK;
}

void SmoothDisplay::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  remember(x, y, w, h, color);
  Adafruit_ILI9341::fillRect(x, y, w, h, shade(color));
}

void SmoothDisplay::writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  remember(x, y, w, h, color);
  Adafruit_ILI9341::writeFillRect(x, y, w, h, shade(color));
}

// ----- night colors
uint16_t SmoothDisplay::shade(uint16_t color) const {
  if (!night) {
    return color;
  }
  // brightness 0..1008, mostly from green and red, so that the blue backgrounds become almost black
  int light = 5 * 2 * (color >> 11) + 9 * ((color >> 5) & 63) + 2 * 2 * (color & 31);
  return (28 * light / 1008) << 11 | (30 * light / 1008) << 5 | (7 * light / 1008);
}

// ----- text
size_t SmoothDisplay::write(uint8_t c) {
  const SmoothFont *font = nullptr;
  for (const SmoothFont *candidate : smoothFonts) {
    if (gfxFont == &candidate->gfx) {
      font = candidate;
    }
  }
  if (!font) {
    return Adafruit_ILI9341::write(c);   // Adafruit's fonts
  }

  if (c == '\n') {
    cursor_x = 0;
    cursor_y += font->gfx.yAdvance;
  } else if (c >= font->gfx.first && c <= font->gfx.last) {
    int index             = c - font->gfx.first;
    const GFXglyph &glyph = font->gfx.glyph[index];
    if (wrap && glyph.width > 0 && cursor_x + glyph.xOffset + glyph.width > _width) {
      cursor_x = 0;
      cursor_y += font->gfx.yAdvance;
    }
    drawLetter(font, index, cursor_x + glyph.xOffset, cursor_y + glyph.yOffset);
    cursor_x += glyph.xAdvance;
  }
  return 1;
}

void SmoothDisplay::drawLetter(const SmoothFont *font, int index, int x, int y) {
  const GFXglyph &glyph = font->gfx.glyph[index];
  const uint8_t *bits   = font->bits + font->offsets[index];
  const int w = glyph.width, h = glyph.height;
  if (w == 0 || h == 0) {
    return;
  }

  // the 16 colors between background and text, in 5-6-5 bit format
  uint16_t back = shade(colorBehind(x + w / 2, y + h / 2)), front = shade(textcolor);
  uint16_t colors[16];
  for (int ii = 0; ii < 16; ii++) {
    int r      = ((front >> 11) * ii + (back >> 11) * (15 - ii) + 7) / 15;
    int g      = (((front >> 5) & 63) * ii + ((back >> 5) & 63) * (15 - ii) + 7) / 15;
    int b      = ((front & 31) * ii + (back & 31) * (15 - ii) + 7) / 15;
    colors[ii] = r << 11 | g << 5 | b;
  }

  // draw only the pixels that belong to the letter, because letters may overlap
  uint16_t line[256];
  startWrite();
  for (int row = 0; row < h; row++) {
    int py = y + row;
    if (py < 0 || py >= _height) {
      continue;
    }
    int count = 0;
    for (int col = 0; col <= w; col++) {
      int level = 0;
      int px    = x + col;
      if (col < w && px >= 0 && px < _width) {
        int position = row * w + col;
        level        = (position & 1) ? bits[position / 2] & 15 : bits[position / 2] >> 4;
      }
      if (level) {
        line[count++] = colors[level];
      } else if (count) {
        setAddrWindow(px - count, py, count, 1);
        writePixels(line, count);
        count = 0;
      }
    }
  }
  endWrite();
}

// ----- screenshot
// Adafruit's spiRead() is too fast for the picture memory, which needs about 0.4 usec per byte
void SmoothDisplay::readRow(int y, uint16_t *pixels, int pinD0, int pinRD) {
  PortGroup &port    = PORT->Group[g_APinDescription[pinD0].ulPort];
  const int shift    = g_APinDescription[pinD0].ulPin;   // D0..D7 are consecutive bits
  const uint32_t bus = 0xFFul << shift;

  auto readByte = [&]() -> uint8_t {
    digitalWrite(pinRD, LOW);
    delayMicroseconds(1);
    uint8_t value = port.IN.reg >> shift;
    digitalWrite(pinRD, HIGH);
    return value;
  };

  startWrite();
  setAddrWindow(0, y, _width, 1);
  writeCommand(0x2E);   // memory read
  port.DIRCLR.reg = bus;
  for (int bit = shift; bit < shift + 8; bit++) {
    port.PINCFG[bit].bit.INEN = 1;
  }
  readByte();   // the first one has no data
  for (int x = 0; x < _width; x++) {
    uint8_t r = readByte(), g = readByte(), b = readByte();
    pixels[x] = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
  }
  port.DIRSET.reg = bus;
  endWrite();
}
