// See Tab5Map.h
// File formats:  https://github.com/protomaps/PMTiles/blob/main/spec/v3/spec.md
//                https://github.com/mapbox/vector-tile-spec/tree/master/2.1
#include "Tab5Map.h"
#include "Tab5TrackFile.h"
#include <M5Unified.h>
#include <algorithm>
#include <ff.h>
#include <miniz.h>
#include <vector>

static const int MAX_TILES         = 9;
static const uint32_t MAX_PACKED   = 4 * 1024 * 1024;    // larger ones must be a mistake
static const uint32_t MAX_UNPACKED = 12 * 1024 * 1024;

// ========== what is wanted, and what we have =================
static volatile bool enabled   = true;
static volatile int wantedKey  = -1;   // the grid square, see makeKey()
static volatile int triedKey   = -1;   // don't try the same one twice on this card
static volatile int pictureKey = -1;
static volatile int version    = 0;
static volatile bool busy      = false;   // loading or drawing
static SemaphoreHandle_t pictureLock;

struct Picture {
  uint16_t *day, *night;
};
static Picture shown = {}, next = {};   // draw in "next", then swap

static int makeKey(int west, int north) { return (west + 180) * 1000 + north + 90; }

void tab5MapEnable(bool on) {
  enabled = on;
  tab5WakeSdCardTask();
}
void tab5MapWant(int west, int north) {
  const int key = makeKey(west, north);
  if (key != wantedKey) {
    wantedKey = key;
    tab5WakeSdCardTask();
  }
}
int tab5MapVersion() { return (enabled && pictureKey >= 0 && pictureKey == wantedKey) ? version : 0; }
bool tab5MapExpected() { return tab5MapVersion() || (enabled && wantedKey >= 0 && tab5SdState() != SD_NONE && (busy || wantedKey != triedKey)); }
void tab5MapNewCard() { triedKey = -1; }
bool tab5MapNeeded() { return enabled && !busy && wantedKey >= 0 && wantedKey != pictureKey && wantedKey != triedKey; }

bool tab5MapCopy(uint16_t *pixels, int pixelsPerRow, bool night) {
  if (!tab5MapVersion()) {
    return false;
  }
  xSemaphoreTake(pictureLock, portMAX_DELAY);
  const uint16_t *from = night ? shown.night : shown.day;
  for (int y = 0; y < MAP_H; y++) {
    memcpy(&pixels[y * pixelsPerRow], &from[y * MAP_W], MAP_W * 2);
  }
  xSemaphoreGive(pictureLock);
  return true;
}

// ========== PMTiles ==========================================
struct Tile {
  int z, x, y;       // x may be outside the world, when we are near the date line
  uint8_t *data;     // first as it is in the file, later unpacked
  uint32_t length;
};
static Tile tiles[MAX_TILES];
static int numTiles = 0;
static int mapWest, mapNorth, mapKey;
static uint32_t readTime;

static void freeTiles() {
  for (int ii = 0; ii < numTiles; ii++) {
    free(tiles[ii].data);
  }
  numTiles = 0;
}

static uint8_t *readFile(FIL *file, uint64_t offset, uint32_t length) {
  if (length == 0 || length > MAX_PACKED || offset + length > f_size(file) || f_lseek(file, offset) != FR_OK) {
    return nullptr;
  }
  const uint32_t CHUNK = 32768;   // the card needs internal memory
  uint8_t *result      = (uint8_t *)ps_malloc(length);
  uint8_t *chunk       = (uint8_t *)heap_caps_malloc(CHUNK, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
  bool good            = result && chunk;
  for (uint32_t done = 0; good && done < length;) {
    UINT got  = 0;
    UINT want = min(CHUNK, length - done);
    good      = f_read(file, chunk, want, &got) == FR_OK && got == want;
    if (good) {
      memcpy(&result[done], chunk, got);
      done += got;
    }
  }
  free(chunk);
  if (!good) {
    free(result);
    return nullptr;
  }
  return result;
}

// replaces data by its unpacked contents; data without gzip header stays as it is
static bool unpack(uint8_t *&data, uint32_t &length) {
  if (!data || length < 18 || data[0] != 0x1f || data[1] != 0x8b) {
    return data != nullptr;
  }
  uint32_t start  = 10;
  const int flags = data[3];
  if (flags & 4) {
    start += 2 + data[10] + data[11] * 256;
  }
  for (int bit : {8, 16}) {   // file name, comment
    if (flags & bit) {
      while (start < length && data[start]) {
        start++;
      }
      start++;
    }
  }
  if (flags & 2) {
    start += 2;
  }
  uint32_t size;
  memcpy(&size, &data[length - 4], 4);
  if (start >= length || size == 0 || size > MAX_UNPACKED) {
    return false;
  }
  uint8_t *result       = (uint8_t *)ps_malloc(size);
  tinfl_decompressor *t = (tinfl_decompressor *)malloc(sizeof(tinfl_decompressor));
  bool good             = false;
  if (result && t) {
    tinfl_init(t);
    size_t in = length - start, out = size;
    good = tinfl_decompress(t, &data[start], &in, result, result, &out, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) == TINFL_STATUS_DONE && out == size;
  }
  free(t);
  if (!good) {
    free(result);
    return false;
  }
  free(data);
  data   = result;
  length = size;
  return true;
}

// reads the numbers and fields that both formats are made of
struct Reader {
  const uint8_t *p = nullptr, *end = nullptr;
  bool more() const { return p < end; }
  uint64_t number() {
    uint64_t result = 0;
    for (int shift = 0; p < end && shift < 64; shift += 7) {
      const uint8_t b = *p++;
      result |= (uint64_t)(b & 127) << shift;
      if (b < 128) {
        break;
      }
    }
    return result;
  }
  int32_t signedNumber() {
    const uint32_t n = number();
    return (int32_t)(n >> 1) ^ -(int32_t)(n & 1);
  }
  // next field of a protobuf message: its value is in "value" or in "part"
  int field(uint64_t &value, Reader &part) {
    const uint32_t key = number();
    value              = 0;
    part               = Reader{};
    uint64_t length    = 0;
    switch (key & 7) {
    case 0: value = number(); return key >> 3;
    case 1: length = 8; break;
    case 2: length = number(); break;
    case 5: length = 4; break;
    default: p = end; return 0;
    }
    if (length > (uint64_t)(end - p)) {
      p = end;
      return 0;
    }
    part = Reader{p, p + length};
    p += length;
    return key >> 3;
  }
  bool is(const char *s) const { return (size_t)(end - p) == strlen(s) && memcmp(p, s, end - p) == 0; }
};

struct Entry {
  uint64_t id, offset;
  uint32_t length, run;   // run 0 = it is another directory
};

static bool findEntry(const uint8_t *data, uint32_t length, uint64_t id, Entry *result) {
  Reader r{data, data + length};
  const uint32_t count = r.number();
  if (count == 0 || count > length || count > 100000) {   // more must be a mistake
    return false;
  }
  std::vector<Entry> list(count);
  uint64_t last = 0;
  for (Entry &e : list) {
    last += r.number();
    e.id = last;
  }
  for (Entry &e : list) {
    e.run = r.number();
  }
  for (Entry &e : list) {
    e.length = r.number();
  }
  for (uint32_t ii = 0; ii < count; ii++) {
    const uint64_t n = r.number();
    list[ii].offset  = (n == 0 && ii > 0) ? list[ii - 1].offset + list[ii - 1].length : n - 1;
  }
  auto after = std::upper_bound(list.begin(), list.end(), id, [](uint64_t a, const Entry &e) { return a < e.id; });
  if (after == list.begin()) {
    return false;
  }
  *result = *(after - 1);
  return result->run == 0 || id < result->id + result->run;
}

static uint64_t tileID(int z, uint32_t x, uint32_t y) {   // position along a Hilbert curve
  uint64_t d = 0;
  for (uint32_t s = (1UL << z) >> 1; s > 0; s >>= 1) {
    const uint32_t rx = (x & s) ? 1 : 0, ry = (y & s) ? 1 : 0;
    d += (uint64_t)s * s * ((3 * rx) ^ ry);
    if (ry == 0) {
      if (rx) {
        x = (1UL << z) - 1 - x;
        y = (1UL << z) - 1 - y;
      }
      std::swap(x, y);
    }
  }
  return ((1ULL << (2 * z)) - 1) / 3 + d;
}

struct Directory {   // most neighboring tiles are in the same one
  uint64_t offset  = 0;
  uint8_t *data    = nullptr;
  uint32_t length  = 0;
  bool open(FIL *file, uint64_t where, uint32_t size) {
    if (data && where == offset) {
      return true;
    }
    free(data);
    data   = readFile(file, where, size);
    offset = where;
    length = size;
    if (!unpack(data, length)) {
      free(data);
      data = nullptr;
    }
    return data != nullptr;
  }
  ~Directory() { free(data); }
};

static double mercatorY(double lat, int z) {   // in tiles, from the north
  const double r = constrain(lat, -85.05, 85.05) * DEG_TO_RAD;
  return (1.0 - asinh(tan(r)) / PI) / 2.0 * (1 << z);
}

static bool loadTiles(FIL *file) {
  uint8_t *header = readFile(file, 0, 127);
  if (!header || memcmp(header, "PMTiles\x03", 8) != 0 || header[99] != 1) {   // 1 = vector tiles
    free(header);
    return false;
  }
  uint64_t place[8];   // offset and length of root directory, metadata, leaf directories, tiles
  memcpy(place, &header[8], sizeof(place));
  const int minZoom = header[100], maxZoom = min((int)header[101], 14);
  free(header);

  const double left = mapWest - GRID_X * 2.0 / GRID_W, right = mapWest + (MAP_W - GRID_X) * 2.0 / GRID_W;
  const double top = mapNorth + (double)GRID_Y / GRID_H, bottom = mapNorth - (double)(MAP_H - GRID_Y) / GRID_H;
  int z = maxZoom + 1, x0, x1, y0, y1;
  do {   // the most detailed level that does not need too many tiles
    z--;
    x0 = (int)floor((left + 180.0) / 360.0 * (1 << z));
    x1 = (int)floor((right + 180.0) / 360.0 * (1 << z));
    y0 = max((int)floor(mercatorY(top, z)), 0);
    y1 = min((int)floor(mercatorY(bottom, z)), (1 << z) - 1);
  } while (z > minZoom && (x1 - x0 + 1) * (y1 - y0 + 1) > MAX_TILES);

  Directory root, leaf;
  if (!root.open(file, place[0], place[1])) {
    return false;
  }
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1 && numTiles < MAX_TILES; x++) {
      const uint64_t id = tileID(z, x & ((1 << z) - 1), y);
      Entry e;
      bool found = findEntry(root.data, root.length, id, &e);
      for (int depth = 0; found && e.run == 0 && depth < 3; depth++) {
        found = leaf.open(file, place[4] + e.offset, e.length) && findEntry(leaf.data, leaf.length, id, &e);
      }
      if (found && e.run > 0) {
        uint8_t *data = readFile(file, place[6] + e.offset, e.length);
        if (data) {
          tiles[numTiles++] = {z, x, y, data, e.length};
        }
      }
    }
  }
  return numTiles > 0;
}

// ========== drawing ==========================================
static uint16_t *pixels;   // day picture, in the byte order of M5Canvas
static uint8_t *ink;       // how much of each pixel is covered by lines, 0..255
static uint32_t lastPause;

static uint16_t color565(uint32_t c) {
  const uint16_t v = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
  return __builtin_bswap16(v);
}
static void rest() {   // let other tasks run
  if (millis() - lastPause > 15) {
    vTaskDelay(1);
    lastPause = millis();
  }
}

struct Point {
  float x, y;
};
static std::vector<Point> points;
static std::vector<int> parts;   // index of the first point of each line or ring
static std::vector<uint32_t> crossings;

// from tile coordinates to pixels
struct Projection {
  static const int STEPS = 224;   // from 1.25 tiles above to 1.25 tiles below, because parks extend far beyond the tile
  static constexpr float RANGE = 3.5f;
  float x0, xScale, extent;
  float rows[STEPS + 2];
  Projection(const Tile &t, float tileExtent) : extent(tileExtent) {
    const double tilesAcross = 1 << t.z;
    x0                       = GRID_X + (t.x / tilesAcross * 360.0 - 180.0 - mapWest) / 2.0 * GRID_W;
    xScale                   = 360.0 / tilesAcross / extent / 2.0 * GRID_W;
    for (int ii = 0; ii < STEPS + 2; ii++) {
      const double y   = t.y - 1.25 + ii * (double)RANGE / STEPS;
      const double lat = atan(sinh(PI * (1.0 - 2.0 * y / tilesAcross))) * RAD_TO_DEG;
      rows[ii]         = GRID_Y + (mapNorth - lat) * GRID_H;
    }
  }
  // use only what is inside the tile; its neighbor has the rest
  void clip() const;
  Point operator()(int x, int y) const {
    const float r = constrain((y / extent + 1.25f) * (STEPS / RANGE), 0.0f, (float)STEPS);
    const int row = (int)r;
    return {x0 + x * xScale, rows[row] + (r - row) * (rows[row + 1] - rows[row])};
  }
};

static int clipLeft, clipRight, clipTop, clipBottom;   // for fillPolygon()
void Projection::clip() const {
  const Point a = (*this)(0, 0), b = (*this)((int)extent, (int)extent);
  clipLeft   = constrain((int)lroundf(a.x), 0, MAP_W);
  clipRight  = constrain((int)lroundf(b.x), 0, MAP_W);
  clipTop    = constrain((int)lroundf(a.y), 0, MAP_H);
  clipBottom = constrain((int)lroundf(b.y), 0, MAP_H);
}

// a layer of a tile, and the feature that is being looked at
struct Layer {
  Reader features;
  std::vector<Reader> keys, values;
  uint32_t extent = 4096;
  Reader tags, geometry;
  int type;   // 1=points 2=lines 3=polygons

  Layer(const Tile &t, const char *name) {
    Reader file{t.data, t.data + t.length}, layer, part;
    uint64_t value;
    while (file.more()) {
      if (file.field(value, layer) != 3) {
        continue;
      }
      Reader look = layer;
      bool match  = false;
      while (look.more() && !match) {
        match = (look.field(value, part) == 1 && part.is(name));
      }
      if (match) {
        features = layer;
        while (layer.more()) {
          switch (layer.field(value, part)) {
          case 3: keys.push_back(part); break;
          case 4: values.push_back(part); break;
          case 5: extent = constrain((int)value, 256, 65536); break;
          }
        }
        return;
      }
    }
  }
  bool next() {
    uint64_t value;
    Reader feature, part;
    while (features.more()) {
      if (features.field(value, feature) == 2) {
        tags = geometry = Reader{};
        type            = 0;
        while (feature.more()) {
          switch (feature.field(value, part)) {
          case 2: tags = part; break;
          case 3: type = value; break;
          case 4: geometry = part; break;
          }
        }
        rest();
        return true;
      }
    }
    return false;
  }
  Reader text(const char *key) const { return find(key, nullptr); }
  int number(const char *key, int other) const {
    int result = other;
    find(key, &result);
    return result;
  }
  bool startsInside() const {   // tiles also have the names of places far beyond their edges
    Reader r = geometry;
    r.number();
    const int x = r.signedNumber(), y = r.signedNumber();
    return x >= 0 && y >= 0 && x < (int)extent && y < (int)extent;
  }
  void readGeometry(const Projection &project) const {
    points.clear();
    parts.clear();
    Reader r = geometry;
    int x = 0, y = 0;
    while (r.more()) {
      const uint32_t command = r.number();
      const int kind         = command & 7;
      if (kind == 7) {
        continue;   // close the ring: done by those who need it
      }
      for (uint32_t n = command >> 3; n > 0 && r.more(); n--) {
        const int limit = 4 * (int)extent;                          // in case of damaged data
        const int dx = r.signedNumber(), dy = r.signedNumber();   // not inside constrain(), a macro that would read them repeatedly
        x = constrain(x + constrain(dx, -limit, limit), -limit, limit);
        y = constrain(y + constrain(dy, -limit, limit), -limit, limit);
        if (kind == 1) {
          parts.push_back(points.size());
        }
        points.push_back(project(x, y));
      }
    }
    parts.push_back(points.size());
  }

private:
  Reader find(const char *key, int *number) const {
    Reader r = tags;
    while (r.more()) {
      const uint32_t k = r.number(), v = r.number();
      if (k < keys.size() && v < values.size() && keys[k].is(key)) {
        Reader message = values[v], part;
        uint64_t value;
        while (message.more()) {
          const int kind = message.field(value, part);
          if (kind == 1) {
            return part;
          }
          if (number && kind == 3 && part.end - part.p == 8) {
            double d;
            memcpy(&d, part.p, 8);
            *number = (int)d;
          } else if (number && kind == 6) {
            *number = (int)((value >> 1) ^ -(int64_t)(value & 1));
          } else if (number && (kind == 4 || kind == 5 || kind == 7)) {
            *number = (int)value;
          }
        }
      }
    }
    return Reader{};
  }
};

static void fillPolygon(uint16_t c) {
  crossings.clear();
  for (size_t part = 0; part + 1 < parts.size(); part++) {
    const int first = parts[part], last = parts[part + 1] - 1;
    for (int ii = first; ii <= last; ii++) {
      Point a = points[ii], b = points[(ii == last) ? first : ii + 1];
      if (a.y > b.y) {
        std::swap(a, b);
      }
      const int row0 = max((int)ceilf(a.y - 0.5f), clipTop), row1 = min((int)ceilf(b.y - 0.5f), clipBottom);
      if (row0 >= row1) {
        continue;
      }
      const float slope = (b.x - a.x) / (b.y - a.y);
      for (int row = row0; row < row1; row++) {
        const float x = constrain(a.x + (row + 0.5f - a.y) * slope, (float)clipLeft, (float)clipRight);
        crossings.push_back(((uint32_t)row << 16) | (uint32_t)(x * 32));
      }
    }
  }
  std::sort(crossings.begin(), crossings.end());
  for (size_t ii = 0; ii + 1 < crossings.size(); ii += 2) {
    const int row = crossings[ii] >> 16;
    const int x0 = ((crossings[ii] & 0xFFFF) + 15) / 32, x1 = ((crossings[ii + 1] & 0xFFFF) + 15) / 32;
    std::fill(&pixels[row * MAP_W + x0], &pixels[row * MAP_W + max(x1, x0)], c);
  }
}

static void inkPiece(Point a, Point b, float radius) {
  const int left = max((int)(min(a.x, b.x) - radius - 0.5f), 0), right = min((int)(max(a.x, b.x) + radius + 1.5f), MAP_W - 1);
  const int top = max((int)(min(a.y, b.y) - radius - 0.5f), 0), bottom = min((int)(max(a.y, b.y) + radius + 1.5f), MAP_H - 1);
  const float dx = b.x - a.x, dy = b.y - a.y, length2 = dx * dx + dy * dy;
  const float inverse = (length2 > 0) ? 1.0f / length2 : 0;
  for (int y = top; y <= bottom; y++) {
    uint8_t *row = &ink[y * MAP_W];
    for (int x = left; x <= right; x++) {
      float along    = ((x - a.x) * dx + (y - a.y) * dy) * inverse;
      along          = (along < 0) ? 0 : (along > 1) ? 1 : along;
      const float ex = x - a.x - along * dx, ey = y - a.y - along * dy;
      const float d2 = ex * ex + ey * ey, outer = radius + 0.5f;
      if (d2 < outer * outer) {
        const int covered = min((int)((outer - sqrtf(d2)) * 255), 255);
        row[x]            = max(row[x], (uint8_t)covered);
      }
    }
  }
}

static void inkLines(float radius, bool dashed, bool closed) {
  for (size_t part = 0; part + 1 < parts.size(); part++) {
    const int first = parts[part], last = parts[part + 1] - 1;
    Point from   = points[first];
    float walked = 0;
    for (int ii = first + 1; ii <= last + (closed ? 1 : 0); ii++) {
      const Point to     = points[(ii > last) ? first : ii];
      const float dx = to.x - from.x, dy = to.y - from.y;
      const float length = sqrtf(dx * dx + dy * dy);
      if (length < 1.0f && ii < last) {
        continue;   // too short to see
      }
      const bool outside = (max(from.x, to.x) < -9 || min(from.x, to.x) > MAP_W + 9 || max(from.y, to.y) < -9 || min(from.y, to.y) > MAP_H + 9);
      if (!outside) {
        const int pieces = 1 + (int)(length / 9.0f);   // short ones, to visit fewer pixels in vain
        Point a          = from;
        for (int n = 1; n <= pieces; n++) {
          const Point b = {from.x + dx * n / pieces, from.y + dy * n / pieces};
          if (!dashed || fmodf(walked + length * n / pieces, 26.0f) < 16.0f) {
            inkPiece(a, b, radius);
          }
          a = b;
        }
      }
      walked += length;
      from = to;
    }
  }
}

static void useInk(uint32_t c) {   // paint all lines at once, then start over
  const int r = (c >> 19) & 31, g = (c >> 10) & 63, b = (c >> 3) & 31;
  for (int ii = 0; ii < MAP_W * MAP_H; ii++) {
    const int k = ink[ii];
    if (k) {
      const uint16_t old = __builtin_bswap16(pixels[ii]);
      const int r0 = old >> 11, g0 = (old >> 5) & 63, b0 = old & 31;
      pixels[ii] = __builtin_bswap16(((r0 + (r - r0) * k / 255) << 11) | ((g0 + (g - g0) * k / 255) << 5) | (b0 + (b - b0) * k / 255));
      ink[ii]    = 0;
    }
  }
  rest();
}

// ---------- names of places ----------
extern const uint8_t m24_data[] asm("_binary_fonts_m24_vlw_start");
struct Place {
  int rank;
  Point at;
  char name[40];
};
static std::vector<Place> places;

static bool canShow(Reader name) {   // only letters that are in the font, see make_fonts.py
  if (!name.more() || name.end - name.p >= (int)sizeof(Place::name)) {
    return false;
  }
  while (name.more()) {
    uint32_t c = *name.p++;
    if (c >= 0x80) {
      if ((c & 0xE0) != 0xC0 || !name.more()) {
        return false;
      }
      c = ((c & 0x1F) << 6) | (*name.p++ & 0x3F);
      if (!((c >= 0xA1 && c < 0x180) || (c >= 0x218 && c < 0x21C))) {
        return false;
      }
    }
  }
  return true;
}

static void drawNames(M5Canvas &canvas) {
  struct Area {
    int x0, y0, x1, y1;
  };
  std::vector<Area> taken = {   // where Tab5Home.cpp puts its own texts
      {0, 0, MAP_W, 62},
      {GRID_X + GRID_W / 2 - 140, GRID_Y - 58, GRID_X + GRID_W / 2 + 140, GRID_Y},
      {GRID_X + GRID_W / 2 - 140, GRID_Y + GRID_H, GRID_X + GRID_W / 2 + 140, GRID_Y + GRID_H + 58},
      {0, GRID_Y + GRID_H / 2 - 48, 130, GRID_Y + GRID_H / 2 + 48},
      {GRID_X + GRID_W, GRID_Y + GRID_H / 2 - 48, GRID_X + GRID_W + 130, GRID_Y + GRID_H / 2 + 48},
      {GRID_X, GRID_Y, GRID_X + 230, GRID_Y + 66},
      {GRID_X, GRID_Y + GRID_H - 58, GRID_X + 350, GRID_Y + GRID_H},
      // the grid lines
      {GRID_X - 5, 0, GRID_X + 3, MAP_H},
      {GRID_X + GRID_W - 3, 0, GRID_X + GRID_W + 8, MAP_H},
      {0, GRID_Y - 5, MAP_W, GRID_Y + 3},
      {0, GRID_Y + GRID_H - 3, MAP_W, GRID_Y + GRID_H + 8},
      {720, 656, MAP_W, MAP_H}};
  auto isFree = [&](const Area &a) {
    for (const Area &b : taken) {
      if (a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0) {
        return false;
      }
    }
    return true;
  };
  auto write = [&](const char *s, int x, int y) {   // with a dark edge
    canvas.setTextColor(canvas.color888(4, 8, 6));
    for (int ii = 0; ii < 9; ii++) {
      canvas.drawString(s, x + ii % 3 * 2 - 2, y + ii / 3 * 2 - 2);
    }
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString(s, x, y);
  };

  std::stable_sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.rank < b.rank; });
  int count = 0;
  for (const Place &p : places) {
    const int x = lroundf(p.at.x), y = lroundf(p.at.y), w = canvas.textWidth(p.name);
    if (!isFree({x - 5, y - 5, x + 5, y + 5})) {
      continue;
    }
    const Point spots[] = {{12, 8}, {-12.0f - w, 8}, {-w / 2.0f, 32}, {-w / 2.0f, -14}};   // right, left, below, above
    for (const Point &spot : spots) {
      const int textX = x + (int)spot.x, baseline = y + (int)spot.y;
      const Area area = {textX - 3, baseline - 22, textX + w + 3, baseline + 8};
      if (area.x0 < 4 || area.x1 > MAP_W - 4 || area.y1 > MAP_H - 2 || !isFree(area)) {
        continue;
      }
      canvas.fillSmoothCircle(x, y, 6, canvas.color888(4, 8, 6));
      canvas.fillSmoothCircle(x, y, 4, TFT_WHITE);
      write(p.name, textX, baseline);
      taken.push_back({area.x0 - 6, area.y0 - 2, area.x1 + 6, area.y1 + 2});
      taken.push_back({x - 8, y - 8, x + 8, y + 8});
      count++;
      break;
    }
    if (count >= 18) {
      break;
    }
  }
  // required by the licenses of the map
  canvas.setTextDatum(textdatum_t::baseline_right);
  write("© OpenMapTiles", MAP_W - 10, 682);
  write("© OpenStreetMap contributors", MAP_W - 10, 710);
}

// ---------- all of it ----------
static bool drawMap() {
  M5Canvas canvas;
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!next.night) {
    next.night = (uint16_t *)ps_malloc(MAP_W * MAP_H * 2);
  }
  if (!next.day) {
    next.day = (uint16_t *)ps_malloc(MAP_W * MAP_H * 2);
  }
  ink = (uint8_t *)ps_calloc(MAP_W, MAP_H);
  if (!next.day || !next.night || !ink) {
    free(ink);
    return false;
  }
  pixels = next.day;
  canvas.setBuffer(pixels, MAP_W, MAP_H, 16);
  std::fill(pixels, pixels + MAP_W * MAP_H, color565(0x50584C));

  for (int ii = 0; ii < numTiles; ii++) {
    if (!unpack(tiles[ii].data, tiles[ii].length)) {
      tiles[ii].length = 0;
    }
    rest();
  }
  // calls show() for each feature of a layer that is of the wanted type
  auto each = [&](const char *name, int type, auto show) {
    for (int ii = 0; ii < numTiles; ii++) {
      if (tiles[ii].length) {
        Layer layer(tiles[ii], name);
        Projection project(tiles[ii], layer.extent);
        project.clip();
        while (layer.next()) {
          if (layer.type == type) {
            show(layer, project);
          }
        }
      }
    }
  };

  // from the general to the particular
  each("park", 3, [](Layer &f, Projection &project) {
    f.readGeometry(project);
    fillPolygon(color565(0x486248));
  });
  static const struct {
    const char *kind;
    uint32_t color;
  } GROUND[] = {{"farmland", 0x6A6A4A}, {"grass", 0x5A7449}, {"wetland", 0x48706A}, {"rock", 0x77746D}, {"sand", 0x8C815C}, {"ice", 0xB4C1C7}, {"wood", 0x376D45}, {"forest", 0x376D45}};
  each("landcover", 3, [](Layer &f, Projection &project) {
    const Reader kind = f.text("class");
    for (const auto &ground : GROUND) {
      if (kind.is(ground.kind)) {
        f.readGeometry(project);
        fillPolygon(color565(ground.color));
        break;
      }
    }
  });
  each("landuse", 3, [](Layer &f, Projection &project) {
    if (f.text("class").is("residential")) {
      f.readGeometry(project);
      fillPolygon(color565(0x80776D));
    }
  });
  const uint32_t WATER = 0x2F78A8;
  each("water", 3, [&](Layer &f, Projection &project) {
    f.readGeometry(project);
    fillPolygon(color565(WATER));
    inkLines(0.6f, false, true);   // smooth edges
  });
  useInk(WATER);
  each("waterway", 2, [](Layer &f, Projection &project) {
    f.readGeometry(project);
    inkLines(0.9f, false, false);
  });
  useInk(0x58A9D6);
  each("boundary", 2, [](Layer &f, Projection &project) {
    if (f.number("admin_level", 9) <= 4 && f.number("maritime", 0) == 0) {
      f.readGeometry(project);
      inkLines(1.2f, true, false);
    }
  });
  useInk(0xD8D8D8);
  each("transportation", 2, [](Layer &f, Projection &project) {
    const Reader kind = f.text("class");
    if (kind.is("trunk") || kind.is("primary")) {
      f.readGeometry(project);
      inkLines(0.9f, false, false);
    }
  });
  useInk(0xD0BA80);
  each("transportation", 2, [](Layer &f, Projection &project) {
    if (f.text("class").is("motorway")) {
      f.readGeometry(project);
      inkLines(1.9f, false, false);
    }
  });
  useInk(0xFFCB66);

  rest();

  places.clear();
  each("place", 1, [](Layer &f, Projection &project) {
    const Reader kind = f.text("class");
    if ((!kind.is("city") && !kind.is("town")) || !f.startsInside()) {
      return;
    }
    Reader name;
    for (const char *key : {"name", "name:latin", "name_int", "name:en"}) {   // the local name, if we can write it
      name = f.text(key);
      if (canShow(name)) {
        break;
      }
      name = Reader{};
    }
    f.readGeometry(project);
    if (!name.more() || points.empty() || points[0].x < 0 || points[0].x >= MAP_W || points[0].y < 0 || points[0].y >= MAP_H) {
      return;
    }
    Place p;
    p.rank = f.number("rank", 99) + (kind.is("town") ? 100 : 0);
    p.at   = points[0];
    strlcpy(p.name, std::string((const char *)name.p, name.end - name.p).c_str(), sizeof(p.name));
    places.push_back(p);
  });
  lgfx::PointerWrapper fontData;   // not shared with Tab5Home.cpp, which may draw at the same time
  lgfx::VLWfont font;
  fontData.set(m24_data);
  font.loadFont(&fontData);
  canvas.setFont(&font);
  canvas.setTextDatum(textdatum_t::baseline_left);
  drawNames(canvas);
  canvas.setFont(&fonts::Font0);

  // the same in amber
  for (int ii = 0; ii < MAP_W * MAP_H; ii++) {
    const uint16_t v = __builtin_bswap16(pixels[ii]);
    const int all    = ((v >> 11) * 4 + ((v >> 5) & 63) * 5 + (v & 31) * 2);   // 0..501
    const int light  = max(all - 110, 0);                                       // keep it dark, but not the lines
    next.night[ii]   = __builtin_bswap16(((light * 20 / 501) << 11) | ((light * 18 / 501) << 5) | (light * 5 / 501));
    if (ii % 65536 == 0) {
      rest();
    }
  }
  free(ink);
  ink = nullptr;
  return true;
}

static void mapTask(void *) {
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    const uint32_t start = lastPause = millis();
    const int count                  = numTiles;
    if (drawMap()) {
      xSemaphoreTake(pictureLock, portMAX_DELAY);
      std::swap(shown, next);
      version++;
      pictureKey = mapKey;
      xSemaphoreGive(pictureLock);
    }
    freeTiles();
    Serial.printf("Map: %d tiles, read in %lu ms, drawn in %lu ms\n", count, (unsigned long)readTime, (unsigned long)(millis() - start));
    busy = false;
    tab5WakeSdCardTask();   // perhaps we are in another grid by now
  }
}

void tab5MapLoad(const char *drive) {
  static TaskHandle_t task = nullptr;
  if (!task) {
    pictureLock = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(mapTask, "map", 16384, nullptr, 1, &task, 0);
  }
  busy     = true;
  mapKey   = wantedKey;
  mapWest  = mapKey / 1000 - 180;
  mapNorth = mapKey % 1000 - 90;
  triedKey = mapKey;

  // use the first map in the folder; names that start with a dot are leftovers of macOS
  const uint32_t start = millis();
  char path[300]       = "";
  FF_DIR folder;
  FILINFO info;
  snprintf(path, sizeof(path), "%s/maps", drive);
  bool found = false;
  if (f_opendir(&folder, path) == FR_OK) {
    while (!found && f_readdir(&folder, &info) == FR_OK && info.fname[0]) {
      const size_t length = strlen(info.fname);
      found               = !(info.fattrib & AM_DIR) && info.fname[0] != '.' && length > 8 && strcasecmp(&info.fname[length - 8], ".pmtiles") == 0;
    }
    f_closedir(&folder);
  }
  FIL *file = (FIL *)heap_caps_malloc(sizeof(FIL), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
  bool good = false;
  if (found && file) {
    snprintf(path, sizeof(path), "%s/maps/%s", drive, info.fname);
    if (f_open(file, path, FA_READ) == FR_OK) {
      good = loadTiles(file);
      f_close(file);
    }
  }
  free(file);
  readTime = millis() - start;
  if (good) {
    xTaskNotifyGive(task);
  } else {
    freeTiles();
    busy = false;
  }
}
