// LittleFS behind the SdFat interface, see SdFat.h
#include "SdFat.h"
#include <LittleFS.h>

static bool mounted = false;

static bool mount() {
  if (!mounted) {
    mounted = LittleFS.begin(true);   // true = format it, if this is the first use
  }
  return mounted;
}

static String absolute(const char *path) {   // LittleFS insists on a leading slash
  return (path[0] == '/') ? String(path) : String("/") + path;
}

int File32::read(void *buffer, size_t count) {
  return file ? (int)file.read((uint8_t *)buffer, count) : -1;
}

int File32::write(const void *buffer, size_t count) {
  size_t written = file.write((const uint8_t *)buffer, count);
  return (written == count) ? (int)written : -1;   // -1=failure, same as SdFat
}

int File32::fgets(char *buffer, int size) {
  int count = 0;
  while (count < size - 1) {
    int c = file.read();
    if (c < 0) {
      break;
    }
    buffer[count++] = (char)c;
    if (c == '\n') {
      break;
    }
  }
  buffer[count] = 0;
  return count;
}

uint32_t Adafruit_SPIFlash::size() {
  return mount() ? LittleFS.totalBytes() : 0;
}

bool FatFileSystem::begin(Adafruit_SPIFlash *) { return mount(); }
bool FatFileSystem::exists(const char *path) { return mount() && LittleFS.exists(absolute(path)); }
bool FatFileSystem::mkdir(const char *path) { return mount() && LittleFS.mkdir(absolute(path)); }
bool FatFileSystem::remove(const char *path) {
  return exists(path) && LittleFS.remove(absolute(path));
}

File32 FatFileSystem::open(const char *path, const char *mode) {
  if (!mount() || (mode[0] == 'r' && !LittleFS.exists(absolute(path)))) {
    return File32();
  }
  return File32(LittleFS.open(absolute(path), mode));
}

File32 FatFileSystem::open(const char *path, int flags) {
  if (flags & O_TRUNC) {
    return open(path, "w+");
  }
  return open(path, (flags & O_ACCMODE) == O_RDONLY ? "r" : "r+");
}

// ----- the "Reformat" settings screen, see cfg_reformat.h
void ff_setup(void) {}
void format_fat12(void) {
  LittleFS.end();
  mounted = false;
  Serial.println(LittleFS.format() ? "Formatted flash!" : "Error, format failed");
}
void check_fat12(void) {
  if (!mount()) {
    Serial.println("Error, failed to mount newly formatted filesystem!");
  }
}
