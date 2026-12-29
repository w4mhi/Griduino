// See Tab5Home.h
#include "Tab5Home.h"
#include "Tab5Map.h"
#include "Tab5Page.h"
#include "Tab5.h"
#include "Tab5Private.h"
#include "Tab5TrackFile.h"
#include <M5Unified.h>

// ========== fonts, made by tab5/fonts/make_fonts.py ==========
#define FONT_FILE(name) extern const uint8_t name##_data[] asm("_binary_fonts_" #name "_vlw_start");
FONT_FILE(r28) FONT_FILE(r36) FONT_FILE(r40) FONT_FILE(r52)
FONT_FILE(b40) FONT_FILE(b52) FONT_FILE(b96) FONT_FILE(b140) FONT_FILE(b270)

struct HomeFont {
  const uint8_t *data;
  int size;
  lgfx::PointerWrapper reader;
  lgfx::VLWfont font;
  HomeFont(const uint8_t *d, int s) : data(d), size(s) {}
  void load() {
    reader.set(data);
    font.loadFont(&reader);
  }
};
static HomeFont R28(r28_data, 28), R36(r36_data, 36), R40(r40_data, 40), R52(r52_data, 52);
static HomeFont B40(b40_data, 40), B52(b52_data, 52), B96(b96_data, 96), B140(b140_data, 140), B270(b270_data, 270);

// ========== colors ===========================================
struct Palette {
  uint32_t ink, soft, line, key, number, track, button, warn, alert, border;
};
static const Palette DAY   = {0xFFFFFF, 0xA9B8B0, 0x4A5A52, 0x19E34A, 0xFFE14A, 0x28D7E6, 0x16201B, 0xFF9D2E, 0xFF4538, 0xE4ECE6};
static const Palette NIGHT = {0xC4683A, 0x87462A, 0x4A2415, 0xE07A3C, 0xE07A3C, 0x8A4526, 0x170A05, 0xE07A3C, 0xB02A18, 0x6E3820};
static const Palette *color = &DAY;

// ========== canvas ===========================================
// Everything is drawn in memory first. Only rows that differ from
// the previous picture are sent, so nothing blinks.
static M5Canvas canvas(&M5.Display);
static uint16_t *shown = nullptr;   // copy of what is on the screen now
static bool showAll    = true;

static bool prepare() {
  if (shown) {
    return true;
  }
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(SCREEN_W, SCREEN_H)) {
    Serial.println("Error, not enough memory for the Home screen");
    return false;
  }
  shown = (uint16_t *)heap_caps_malloc(SCREEN_W * SCREEN_H * 2, MALLOC_CAP_SPIRAM);
  if (!shown) {
    canvas.deleteSprite();
    return false;
  }
  for (HomeFont *f : {&R28, &R36, &R40, &R52, &B40, &B52, &B96, &B140, &B270}) {
    f->load();
  }
  return true;
}

// copy the changed part of columns x..x+w to the screen
static void present(int x, int w) {
  // sending from internal memory is several times faster than from the canvas in PSRAM
  static const int ROWS   = 16;
  static uint16_t *buffer = (uint16_t *)heap_caps_malloc(BUTTONS_X * ROWS * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buffer) {
    return;
  }
  const uint16_t *now = (const uint16_t *)canvas.getBuffer();
  tab5Lock();
  M5.Display.startWrite();
  int row = 0;
  while (row < SCREEN_H) {
    int count = 0;
    while (count < ROWS && row + count < SCREEN_H) {
      const uint16_t *in = &now[(row + count) * SCREEN_W + x];
      uint16_t *old      = &shown[(row + count) * SCREEN_W + x];
      if (!showAll && memcmp(in, old, w * 2) == 0) {
        break;
      }
      memcpy(old, in, w * 2);
      memcpy(&buffer[count * w], in, w * 2);
      count++;
    }
    if (count > 0) {
      M5.Display.pushImage(x, row, w, count, (const lgfx::swap565_t *)buffer);   // canvas byte order
      row += count;
    } else {
      row++;
    }
  }
  M5.Display.endWrite();
  tab5Unlock();
}

// ========== drawing helpers ==================================
// y = top of the text line, as in the design sketch. Returns the width.
static int text(HomeFont &f, uint32_t c, int x, int y, const char *s, textdatum_t align = textdatum_t::baseline_left) {
  canvas.setFont(&f.font);
  canvas.setTextColor(canvas.color888(c >> 16, (c >> 8) & 255, c & 255));
  canvas.setTextDatum(align);
  canvas.drawString(s, x, y + (int)(f.size * 0.85f));
  return canvas.textWidth(s);
}
static const textdatum_t CENTER = textdatum_t::baseline_center;
static const textdatum_t RIGHT  = textdatum_t::baseline_right;

static uint32_t pageColor(int c);
static uint32_t rgb(uint32_t c) { return canvas.color888(c >> 16, (c >> 8) & 255, c & 255); }

// "CN88 17.0", centered
static void nameAndDistance(const HomeData &d, int side, int xCenter, int y, uint32_t cName, uint32_t cNumber) {
  canvas.setFont(&B52.font);
  int gap   = d.distance[side][0] ? 16 : 0;
  int wName = canvas.textWidth(d.name[side]);
  int x     = xCenter - (wName + gap + canvas.textWidth(d.distance[side])) / 2;
  text(B52, cName, x, y, d.name[side]);
  text(B52, cNumber, x + wName + gap, y, d.distance[side]);
}

static void drawMarker(const HomeData &d, int x, int y) {
  if (d.gps == HOME_PARKED) {
    canvas.fillSmoothCircle(x, y, 19, TFT_BLACK);
    canvas.fillSmoothCircle(x, y, 14, rgb(color->ink));
    return;
  }
  // arrow pointing where we are going, with a black edge to separate it from text
  float a = d.heading * DEG_TO_RAD;
  for (int pass = 0; pass < 2; pass++) {
    float k    = pass ? 1.0f : 1.35f;
    uint32_t c = pass ? rgb(color->ink) : TFT_BLACK;
    auto px    = [&](float u, float v) { return (int)lroundf(x + k * (u * cosf(a) - v * sinf(a))); };
    auto py    = [&](float u, float v) { return (int)lroundf(y + k * (u * sinf(a) + v * cosf(a))); };
    canvas.fillTriangle(px(0, -30), py(0, -30), px(22, 24), py(22, 24), px(0, 11), py(0, 11), c);
    canvas.fillTriangle(px(0, -30), py(0, -30), px(-22, 24), py(-22, 24), px(0, 11), py(0, 11), c);
  }
}

static void drawBox(const HomeData &d, int x, int y, int w, int h, bool map = false) {
  for (int ii = 0; ii < 4; ii++) {
    canvas.drawRect(x - ii, y - ii, w + 2 * ii, h + 2 * ii, rgb(map ? color->border : color->line));
  }
  if (d.gps == HOME_MOVING) {   // the line we will cross next
    uint32_t c = rgb(color->number);
    switch (d.side) {
    case NORTH: canvas.fillRect(x - 4, y - 8, w + 8, 10, c); break;
    case SOUTH: canvas.fillRect(x - 4, y + h - 2, w + 8, 10, c); break;
    case EAST: canvas.fillRect(x + w - 2, y - 4, 10, h + 8, c); break;
    case WEST: canvas.fillRect(x - 8, y - 4, 10, h + 8, c); break;
    }
  }
}

static void drawTrack(const HomeTrackPoint *track, int length, int x, int y, int w, int h, bool neighbors = false) {
  uint32_t c = rgb(color->track);
  // the part to draw: only the present grid square, or also the adjacent ones
  const int left = neighbors ? 0 : x + 2, right = neighbors ? BUTTONS_X : x + w - 2;
  const int top = neighbors ? 60 : y + 2, bottom = neighbors ? SCREEN_H : y + h - 2;
  canvas.setClipRect(left, top, right - left, bottom - top);
  int qx = 0, qy = 0;   // previous point that was drawn
  for (int ii = 0; ii < length; ii++) {
    int px = x + lroundf(track[ii].x * w);
    int py = y + lroundf(track[ii].y * h);
    if (px < left - 9 || px > right + 9 || py < top - 9 || py > bottom + 9) {
      continue;
    }
    // join neighboring points, but not across a gap in reception
    bool joined = ii > 0 && fabsf(track[ii].x - track[ii - 1].x) < 0.05f && fabsf(track[ii].y - track[ii - 1].y) < 0.05f;
    if (joined && abs(px - qx) < 3 && abs(py - qy) < 3 && ii < length - 1) {
      continue;   // too close to see, and a long track has thousands of these
    }
    if (joined && abs(px - qx) < w / 8 && abs(py - qy) < h / 8) {
      for (int offset = -2; offset <= 2; offset++) {   // 5 pixels wide
        canvas.drawLine(qx + offset, qy, px + offset, py, c);
        canvas.drawLine(qx, qy + offset, px, py + offset, c);
      }
    } else {
      canvas.fillCircle(px, py, 3, c);
    }
    qx = px;
    qy = py;
  }
  canvas.clearClipRect();
}

// neighbor name above its distance, at the left or right of the box
static void sideLabel(const HomeData &d, int side, int x, int y, uint32_t cName, uint32_t cNumber) {
  text(B40, cName, x, y, d.name[side]);
  text(B40, cNumber, x, y + 44, d.distance[side]);
}

static const char *sideName(int side) {
  static const char *names[4] = {"north", "east", "south", "west"};
  return names[side & 3];
}

// ========== the three views ==================================
static void drawGridView(const HomeData &d, const HomeTrackPoint *track, int length) {
  const int x = 126, y = 150, w = 544, h = 420;
  bool live     = d.gps >= HOME_PARKED;
  uint32_t cKey = live ? color->key : color->soft;
  uint32_t cNum = color->number;

  drawBox(d, x, y, w, h);
  drawTrack(track, length, x, y, w, h);
  text(B140, cKey, x + w / 2, 244, d.grid4, CENTER);
  text(B96, cKey, x + w / 2, 400, d.grid6, CENTER);
  if (live) {
    drawMarker(d, x + lroundf(d.x * w), y + lroundf(d.y * h));
  }
  nameAndDistance(d, NORTH, x + w / 2, 82, cKey, cNum);
  nameAndDistance(d, SOUTH, x + w / 2, 590, cKey, cNum);
  sideLabel(d, WEST, 8, 318, cKey, cNum);
  sideLabel(d, EAST, x + w + 14, 318, cKey, cNum);
  text(R40, color->soft, x + w / 2, 656, live ? d.position : "", CENTER);

  const int px = 836;
  char line[32];
  if (d.gps == HOME_NEVER) {
    text(R40, color->soft, px, 170, "Waiting for");
    text(R40, color->soft, px, 220, "first position");
  } else if (d.gps == HOME_LOST) {
    text(R40, color->soft, px, 170, "Last known");
    text(R40, color->soft, px, 220, d.lastSeen[0] ? "grid, from" : "grid");
    text(R40, color->soft, px, 270, d.lastSeen);
  } else if (d.gps == HOME_PARKED) {
    text(R40, color->soft, px, 110, "Nearest grid");
    text(B96, cKey, px, 160, d.name[d.side]);
    text(B96, cNum, px, 300, d.distance[d.side]);
    snprintf(line, sizeof(line), "%s %s", d.unit, sideName(d.side));
    text(R40, color->soft, px, 412, line);
    text(R40, color->soft, px, 530, "Parked");
  } else {
    text(R40, color->soft, px, 110, "Next grid");
    text(B96, cKey, px, 160, d.name[d.side]);
    int used = text(B140, cNum, px, 296, d.eta);
    text(R40, color->soft, px + used + 10, 382, d.etaUnit);
    snprintf(line, sizeof(line), "%s %s", d.distance[d.side], d.unit);
    text(B52, cNum, px, 452, line);
    snprintf(line, sizeof(line), "%s, %s", sideName(d.side), d.speed);
    text(R36, color->soft, px, 530, line);
  }
}

static void drawCountdownView(const HomeData &d) {
  char line[64], full[8];
  snprintf(full, sizeof(full), "%s%s", d.grid4, d.grid6);
  if (d.gps < HOME_PARKED) {
    text(R52, color->soft, 60, 170, d.gps == HOME_LOST ? "Last known grid" : "No position yet");
    text(B140, color->soft, 56, 270, full);
    text(R40, color->soft, 60, 540, "Distances appear when GPS has a position.");
    return;
  }
  bool moving = (d.gps == HOME_MOVING);
  snprintf(line, sizeof(line), moving ? "Next grid, %s" : "Nearest grid, %s", sideName(d.side));
  text(R52, color->soft, 60, 110, line);
  text(B140, color->key, 56, 172, d.name[d.side]);
  int used = text(B270, color->number, 48, 330, moving ? d.eta : d.distance[d.side]);
  text(R52, color->soft, 48 + used + 20, 508, moving ? d.etaUnit : d.unit);
  if (moving) {
    snprintf(line, sizeof(line), "%s %s", d.distance[d.side], d.unit);
    text(B52, color->number, 1064, 190, line, RIGHT);
  }
  text(R40, color->soft, 1064, 270, "You are in", RIGHT);
  text(B96, color->key, 1064, 316, full, RIGHT);

  const char initial[4] = {'N', 'E', 'S', 'W'};
  int x                 = 60;
  for (int side = 0; side < 4; side++) {
    if (side != d.side) {
      snprintf(line, sizeof(line), "%c %s", initial[side], d.distance[side]);
      x += text(R52, color->soft, x, 632, line) + 48;
    }
  }
}

// text on the map: with a dark edge, and transparent, so the map stays visible
static void mapText(HomeFont &f, uint32_t c, int x, int y, const char *s, int percent) {
  canvas.setFont(&f.font);
  const int left = max(x - 4, 0), right = min(x + (int)canvas.textWidth(s) + 6, BUTTONS_X);
  const int top = max(y - 4, 0), bottom = min(y + f.size + 14, SCREEN_H);
  static uint16_t *before = (uint16_t *)ps_malloc(BUTTONS_X * 80 * 2);
  uint16_t *pixels        = (uint16_t *)canvas.getBuffer();
  const int w = right - left, h = min(bottom - top, 80);
  if (!before || w <= 0) {
    return;
  }
  for (int row = 0; row < h; row++) {
    memcpy(&before[row * w], &pixels[(top + row) * SCREEN_W + left], w * 2);
  }
  for (int n = 0; n < 4; n++) {
    text(f, 0x000000, x + (n & 1) * 4 - 2, y + (n & 2) * 2 - 2, s);
  }
  text(f, c, x, y, s);
  const uint32_t MASK = 0x07E0F81F;   // green apart from red and blue, to mix them all at once
  const uint32_t k    = percent * 32 / 100;
  for (int row = 0; row < h; row++) {
    uint16_t *p = &pixels[(top + row) * SCREEN_W + left];
    for (int col = 0; col < w; col++) {
      const uint16_t raw = before[row * w + col];
      if (p[col] != raw) {
        uint32_t a = __builtin_bswap16(raw), b = __builtin_bswap16(p[col]);
        a      = (a | (a << 16)) & MASK;
        b      = (b | (b << 16)) & MASK;
        a      = ((a * (32 - k) + b * k) >> 5) & MASK;
        p[col] = __builtin_bswap16((uint16_t)(a | (a >> 16)));
      }
    }
  }
}
static int widthOf(HomeFont &f, const char *s) {
  canvas.setFont(&f.font);
  return canvas.textWidth(s);
}

static void drawMapView(const HomeData &d, const HomeTrackPoint *track, int length) {
  const bool map = d.mapExpected;   // without a map, the grid square is larger
  const int x = map ? GRID_X : 142, y = map ? GRID_Y : 130, w = map ? GRID_W : 812, h = map ? GRID_H : 500;
  bool live     = d.gps >= HOME_PARKED;
  uint32_t cKey = live ? color->key : color->soft;
  char line[48], name[8];

  snprintf(name, sizeof(name), "%s%s", d.grid4, d.grid6);
  switch (d.gps) {
  case HOME_NEVER: strcpy(line, "No position yet"); break;
  case HOME_LOST: snprintf(line, sizeof(line), map ? "Last seen  %s" : "Last known grid  %s", d.lastSeen); break;
  case HOME_PARKED: strcpy(line, "Parked"); break;
  default: snprintf(line, sizeof(line), "%s in %s %s", d.name[d.side], d.eta, d.etaUnit); break;
  }
  HomeFont &lineFont = live ? B52 : R52;

  if (map) {
    for (int edge : {x - 2, x + w}) {   // borders of the adjacent grids
      canvas.fillRect(edge, 0, 2, SCREEN_H, rgb(color->border));
    }
    for (int edge : {y - 2, y + h}) {
      canvas.fillRect(0, edge, BUTTONS_X, 2, rgb(color->border));
    }
    // the top line is easier to read on a darker map
    uint16_t *pixels = (uint16_t *)canvas.getBuffer();
    for (int row = 0; row < 58; row++) {
      for (int col = 0; col < BUTTONS_X; col++) {
        uint16_t &p = pixels[row * SCREEN_W + col];
        p           = __builtin_bswap16((__builtin_bswap16(p) >> 2) & 0x39E7);   // a quarter of each color
      }
    }
  } else {
    text(B140, cKey, x + 36, y + 24, name);
  }
  drawBox(d, x, y, w, h, map);
  drawTrack(track, length, x, y, w, h, map);
  if (!map) {
    text(lineFont, live ? color->number : color->soft, x + 36, y + h - 84, line);
  } else {
    const int DIM = 65;   // percent
    mapText(B52, cKey, x + 16, y + 8, name, DIM + 15);
    mapText(B40, live ? color->number : color->soft, x + 16, y + h - 52, line, DIM + 15);
    for (int side : {NORTH, SOUTH}) {
      const int wide = widthOf(B40, d.name[side]), gap = d.distance[side][0] ? 12 : 0;
      const int left = x + (w - wide - gap - widthOf(B40, d.distance[side])) / 2, top = (side == NORTH) ? y - 52 : y + h + 10;
      mapText(B40, cKey, left, top, d.name[side], DIM);
      mapText(B40, color->number, left + wide + gap, top, d.distance[side], DIM);
    }
    for (int side : {WEST, EAST}) {
      const int left = (side == WEST) ? 14 : x + w + 16;
      mapText(B40, cKey, left, y + h / 2 - 44, d.name[side], DIM);
      mapText(B40, color->number, left, y + h / 2, d.distance[side], DIM);
    }
  }
  if (live) {
    drawMarker(d, x + lroundf(d.x * w), y + lroundf(d.y * h));
  }
  if (!map) {
    nameAndDistance(d, NORTH, x + w / 2, 66, cKey, color->number);
    nameAndDistance(d, SOUTH, x + w / 2, 648, cKey, color->number);
    sideLabel(d, WEST, 16, 318, cKey, color->number);
    sideLabel(d, EAST, x + w + 16, 318, cKey, color->number);
  }
}

void tab5DrawHome(const HomeData &d, const HomeTrackPoint *track, int trackLength) {
  if (tab5ImageVisible || !prepare()) {
    return;
  }
  const bool mapShown = d.mode == HOME_MAP && d.mapVersion && tab5MapCopy((uint16_t *)canvas.getBuffer(), SCREEN_W, tab5Night);
  if (!mapShown) {
    canvas.fillRect(0, 0, BUTTONS_X, SCREEN_H, TFT_BLACK);
  }
  if (d.mode == HOME_MAP) {
    drawMapView(d, track, trackLength);   // the texts below go on top of it
  }
  text(R36, d.warnStatus ? color->warn : color->soft, 32, 14, d.status);
  text(R36, color->soft, BUTTONS_X - 32, 14, d.clock, RIGHT);
  text(R36, pageColor(tab5SdColor(d.sdCard)), BUTTONS_X - 240, 14, tab5SdText(d.sdCard), RIGHT);
  switch (d.mode) {
  case HOME_COUNTDOWN: drawCountdownView(d); break;
  case HOME_MAP: break;
  default: drawGridView(d, track, trackLength); break;
  }
  present(0, BUTTONS_X);
}

// ========== pages ============================================
// A page is a list of simple drawing steps. If the list is the same
// as last time, then the screen is already right and nothing is drawn.
struct PageStep {
  uint8_t type, font, color, align;
  int16_t a, b, c, d, e, f;
  char text[56];
};
enum { STEP_TEXT,
       STEP_BOX,
       STEP_FRAME,
       STEP_LINE,
       STEP_RING,
       STEP_DISC,
       STEP_TRIANGLE };
struct PageButton {
  int16_t id, x, y, w, h;
};
const char *tab5SdText(int state) {
  switch (state) {
  case SD_IN: return "SD IN";
  case SD_SAVING: return "SAVING";
  case SD_FAILED: return "SD ERR";
  case SD_READING: return "READING";
  default: return "NO SD";
  }
}
int tab5SdColor(int state) {
  return (state == SD_IN) ? PC_KEY : (state == SD_SAVING || state == SD_READING) ? PC_WARN : PC_ALERT;
}

static const int MAX_STEPS = 450, MAX_BUTTONS = 32;
static PageStep *steps = nullptr, *drawnSteps = nullptr;
static int numSteps = 0, numDrawnSteps = -1;
static PageButton pageButtons[MAX_BUTTONS];
static int numPageButtons = 0, tappedPageButton = 0;

static HomeFont &pageFont(int font) {
  static HomeFont *fonts[] = {&R28, &R36, &R40, &R52, &B40, &B52, &B96, &B140, &B270};
  return *fonts[font];
}
static uint32_t pageColor(int c) {
  switch (c) {
  case PC_INK: return color->ink;
  case PC_SOFT: return color->soft;
  case PC_LINE: return color->line;
  case PC_KEY: return color->key;
  case PC_NUMBER: return color->number;
  case PC_TRACK: return color->track;
  case PC_BUTTON: return color->button;
  case PC_WARN: return color->warn;
  case PC_ALERT: return color->alert;
  default: return 0;
  }
}
static PageStep *newStep(int type, int c, int a = 0, int b = 0, int cc = 0, int d = 0, int e = 0, int f = 0) {
  static PageStep spare;
  if (numSteps >= MAX_STEPS) {
    Serial.println("Error, page has too many drawing steps");
  }
  PageStep *s = (numSteps < MAX_STEPS) ? &steps[numSteps++] : &spare;
  memset(s, 0, sizeof(*s));
  s->type  = type;
  s->color = c;
  s->a = a, s->b = b, s->c = cc, s->d = d, s->e = e, s->f = f;
  return s;
}

bool tab5PageBegin() {
  if (!prepare()) {
    return false;
  }
  if (!steps) {
    steps      = (PageStep *)heap_caps_malloc(MAX_STEPS * sizeof(PageStep), MALLOC_CAP_SPIRAM);
    drawnSteps = (PageStep *)heap_caps_malloc(MAX_STEPS * sizeof(PageStep), MALLOC_CAP_SPIRAM);
  }
  numSteps = numPageButtons = 0;
  return steps && drawnSteps;
}

int tab5PageText(int font, int c, int x, int y, const char *s, int align) {
  PageStep *step = newStep(STEP_TEXT, c, x, y);
  step->font     = font;
  step->align    = align;
  strlcpy(step->text, s, sizeof(step->text));
  canvas.setFont(&pageFont(font).font);
  return canvas.textWidth(step->text);
}
void tab5PageBox(int c, int x, int y, int w, int h, int radius) { newStep(STEP_BOX, c, x, y, w, h, radius); }
void tab5PageFrame(int c, int x, int y, int w, int h, int thick) { newStep(STEP_FRAME, c, x, y, w, h, thick); }
void tab5PageLine(int c, int x0, int y0, int x1, int y1, int thick) { newStep(STEP_LINE, c, x0, y0, x1, y1, thick); }
void tab5PageRing(int c, int x, int y, int radius, int thick) { newStep(STEP_RING, c, x, y, radius, thick); }
void tab5PageDisc(int c, int x, int y, int radius) { newStep(STEP_DISC, c, x, y, radius); }
void tab5PageTriangle(int c, int x0, int y0, int x1, int y1, int x2, int y2) { newStep(STEP_TRIANGLE, c, x0, y0, x1, y1, x2, y2); }

void tab5PageTouchArea(int id, int x, int y, int w, int h) {
  if (numPageButtons < MAX_BUTTONS) {
    pageButtons[numPageButtons++] = {(int16_t)id, (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
  }
}

void tab5PageEnd(bool force) {
  if (tab5ImageVisible || (!force && numSteps == numDrawnSteps && memcmp(steps, drawnSteps, numSteps * sizeof(PageStep)) == 0)) {
    return;
  }
  canvas.fillRect(0, 0, BUTTONS_X, SCREEN_H, TFT_BLACK);
  for (int ii = 0; ii < numSteps; ii++) {
    const PageStep &s = steps[ii];
    uint32_t c        = rgb(pageColor(s.color));
    switch (s.type) {
    case STEP_TEXT:
      text(pageFont(s.font), pageColor(s.color), s.a, s.b, s.text, (s.align == PA_CENTER) ? CENTER : (s.align == PA_RIGHT) ? RIGHT : textdatum_t::baseline_left);
      break;
    case STEP_BOX: canvas.fillSmoothRoundRect(s.a, s.b, s.c, s.d, s.e, c); break;
    case STEP_FRAME:
      for (int n = 0; n < s.e; n++) {
        canvas.drawRect(s.a + n, s.b + n, s.c - 2 * n, s.d - 2 * n, c);
      }
      break;
    case STEP_LINE: canvas.drawWideLine(s.a, s.b, s.c, s.d, s.e / 2.0f, c); break;
    case STEP_RING:
      canvas.fillSmoothCircle(s.a, s.b, s.c, c);
      canvas.fillSmoothCircle(s.a, s.b, s.c - s.d, TFT_BLACK);
      break;
    case STEP_DISC: canvas.fillSmoothCircle(s.a, s.b, s.c, c); break;
    case STEP_TRIANGLE: canvas.fillTriangle(s.a, s.b, s.c, s.d, s.e, s.f, c); break;
    }
  }
  memcpy(drawnSteps, steps, numSteps * sizeof(PageStep));
  numDrawnSteps = numSteps;
  present(0, BUTTONS_X);
}

void tab5PageTouched(int x, int y) {
  for (int ii = 0; ii < numPageButtons; ii++) {
    const PageButton &b = pageButtons[ii];
    if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
      tappedPageButton = b.id;
      return;
    }
  }
}
int tab5TakePageTap() {
  int id           = tappedPageButton;
  tappedPageButton = 0;
  return id;
}

// ========== button column ====================================
void tab5DrawButtons(bool homeActive, int mode) {
  if (!prepare()) {
    return;
  }
  static const char *modeNames[numHomeModes] = {"Grid", "Countdown", "Map"};
  const int w = SCREEN_W - BUTTONS_X, h = SCREEN_H / 4, xCenter = BUTTONS_X + w / 2;
  const char *labels[4] = {"Home", "Mode", "Tools", tab5Night ? "Day" : "Night"};
  canvas.fillRect(BUTTONS_X, 0, w, SCREEN_H, TFT_BLACK);
  for (int ii = 0; ii < 4; ii++) {
    bool active = (ii == BTN_HOME && homeActive) || (ii == BTN_TOOLS && !homeActive);
    int y       = ii * h;
    canvas.fillRect(BUTTONS_X, y + 2, w, h - 4, rgb(color->button));
    if (active) {
      canvas.fillRect(BUTTONS_X, y + 2, 8, h - 4, rgb(color->key));
    }
    text(R36, active ? color->ink : color->soft, xCenter, y + h / 2 - (ii == BTN_MODE ? 40 : 18), labels[ii], CENTER);
    if (ii == BTN_MODE) {
      text(R28, color->key, xCenter, y + h / 2 + 10, modeNames[mode], CENTER);
    }
  }
  present(BUTTONS_X, w);
  tab5ButtonsReady = true;
  showAll          = false;
}

// ========== switching ========================================
void tab5HomeInvalidate() { showAll = true; }
bool tab5ButtonsLost() { return showAll && tab5ButtonsReady; }

void tab5ShowHome() {
  tab5Lock();
  tab5ImageVisible = false;
  tab5Unlock();
  numPageButtons = tappedPageButton = 0;
  showAll = true;
}

bool tab5IsImageShown() { return tab5ImageVisible; }

void tab5ShowImage() {
  tab5Lock();
  tab5ClearAroundImage();
  tab5ImageVisible = true;
  tab5Unlock();
}

void tab5SetNight(bool night) {
  tab5Night = night;
  color     = night ? &NIGHT : &DAY;
  tab5SetBacklight(-1);   // the night limit is applied there
  tab5Lock();
  if (tab5ImageVisible) {
    tab5ClearAroundImage();   // redraw the older screen in the new colors
  }
  tab5Unlock();
}

// ========== startup animation ================================
static void pushArea(int x, int y, int w, int h) {   // from the canvas to the screen
  int right  = min(x + w, SCREEN_W);
  int bottom = min(y + h, SCREEN_H);
  x          = max(x, 0);
  y          = max(y, 0);
  if (x >= right || y >= bottom) {
    return;
  }
  M5.Display.setClipRect(x, y, right - x, bottom - y);
  canvas.pushSprite(0, 0);
  M5.Display.clearClipRect();
}

// One piece of a thick line with smooth edges. The library's own version rounds to whole pixels,
// which makes a curve of many short pieces look bumpy. "ink" remembers how much each pixel is
// covered (0..255), so that overlapping pieces don't build up at the edges.
static void penStroke(uint8_t *ink, float x0, float y0, float x1, float y1, float radius, uint32_t c) {
  const int left = max(0, (int)(min(x0, x1) - radius - 1)), right = min(SCREEN_W - 1, (int)(max(x0, x1) + radius + 2));
  const int top = max(0, (int)(min(y0, y1) - radius - 1)), bottom = min(SCREEN_H - 1, (int)(max(y0, y1) + radius + 2));
  const float dx = x1 - x0, dy = y1 - y0, length2 = dx * dx + dy * dy;
  for (int y = top; y <= bottom; y++) {
    for (int x = left; x <= right; x++) {
      float along   = (length2 > 0) ? constrain(((x - x0) * dx + (y - y0) * dy) / length2, 0.0f, 1.0f) : 0.0f;
      float ex      = x - x0 - along * dx;
      float ey      = y - y0 - along * dy;
      int covered   = (int)(255.0f * constrain(radius + 0.5f - sqrtf(ex * ex + ey * ey), 0.0f, 1.0f));
      uint8_t &have = ink[y * SCREEN_W + x];
      if (covered > have) {
        // the part that was still free is now covered for this fraction
        float k   = (float)(covered - have) / (255 - have);
        auto old  = canvas.readPixelRGB(x, y);
        auto part = [&](int from, int to) { return (int)lroundf(from + k * (to - from)); };
        canvas.drawPixel(x, y, canvas.color888(part(old.R8(), c >> 16), part(old.G8(), (c >> 8) & 255), part(old.B8(), c & 255)));
        have = covered;
      }
    }
  }
}

// The pen draws in the canvas, which is copied to the screen around the pen.
// The bright dot is only on the screen, so the next copy removes it.
void tab5PlayBoot(const HomeTrackPoint *path, const int *strokeLengths, int numStrokes, const char *title, const char *version) {
  uint8_t *ink = prepare() ? (uint8_t *)heap_caps_calloc(SCREEN_W, SCREEN_H, MALLOC_CAP_SPIRAM) : nullptr;
  if (!ink) {
    return;
  }
  const int LEFT = 340, RIGHT_SIDE = 940, TOP = 108, BOTTOM = 612;   // grid square, as in the original logo
  const int PEN = 13, DOT = 19;
  bool skip     = false;
  auto pause    = [&](int msec) {
    for (uint32_t start = millis(); !skip && millis() - start < (uint32_t)msec; delay(2)) {
      M5.update();
      skip = (M5.Touch.getCount() > 0);   // a tap shows the finished picture
    }
  };

  tab5Lock();
  canvas.fillScreen(TFT_BLACK);
  M5.Display.fillScreen(TFT_BLACK);

  // ----- grid lines grow from the middle
  const int FRAMES = 24;
  for (int ii = 1; ii <= FRAMES; ii++) {
    float k = 1.0f - powf(1.0f - (float)ii / FRAMES, 3);   // fast start, soft landing
    int dx = (int)(426 * k), dy = (int)(318 * k);
    for (int y : {TOP, BOTTOM}) {
      canvas.fillRect(640 - dx, y - 2, 2 * dx, 4, rgb(color->line));
      if (!skip) {
        M5.Display.fillRect(640 - dx, y - 2, 2 * dx, 4, rgb(color->line));
      }
    }
    for (int x : {LEFT, RIGHT_SIDE}) {
      canvas.fillRect(x - 2, 360 - dy, 4, 2 * dy, rgb(color->line));
      if (!skip) {
        M5.Display.fillRect(x - 2, 360 - dy, 4, 2 * dy, rgb(color->line));
      }
    }
    pause(12);
  }

  // ----- the road that forms a letter G
  const int EDGE  = DOT + 4;
  int count       = 0;
  float previousX = path[0].x, previousY = path[0].y;
  for (int stroke = 0; stroke < numStrokes; stroke++) {
    for (int ii = 0; ii < strokeLengths[stroke]; ii++, path++) {
      penStroke(ink, previousX, previousY, path->x, path->y, PEN, color->key);
      if (!skip) {
        int x = min(previousX, path->x) - EDGE, y = min(previousY, path->y) - EDGE;
        pushArea(x, y, fabsf(path->x - previousX) + 2 * EDGE + 1, fabsf(path->y - previousY) + 2 * EDGE + 1);
        M5.Display.fillSmoothCircle(path->x, path->y, DOT, rgb(color->ink));
      }
      previousX = path->x;
      previousY = path->y;
      if (++count % 2 == 0) {
        pause(10);
      }
    }
    pause(60);
  }

  pushArea(previousX - EDGE, previousY - EDGE, 2 * EDGE + 1, 2 * EDGE + 1);   // the dot has left the screen
  int width = max(text(B52, color->ink, LEFT + 32, 34, title), text(R36, color->soft, LEFT + 32, 638, version));
  if (skip) {
    pushArea(0, 0, SCREEN_W, SCREEN_H);
  } else {
    pushArea(LEFT + 32, 24, width + 8, 72);   // sending only the text is much faster
    pushArea(LEFT + 32, 628, width + 8, 60);
  }
  tab5Unlock();
  free(ink);
  pause(300);   // it also stays on the screen while setup() continues
  showAll = true;   // the next page replaces everything
}
