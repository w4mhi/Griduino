#pragma once
/*
  File:     SdFat.h (Tab5 replacement)

  Purpose:  The parts of SdFat and Adafruit_SPIFlash used by save_restore.cpp,
            on top of LittleFS in the Tab5's own flash memory.
*/
#include <Arduino.h>
#include <FS.h>
#include <fcntl.h>

class File32 {
public:
  File32() {}
  File32(fs::File f) : file(f) {}
  operator bool() { return (bool)file; }

  int read(void *buffer, size_t count);
  int write(const void *buffer, size_t count);
  int print(const char *text) { return write(text, strlen(text)); }
  int fgets(char *buffer, int size);   // keeps the newline, returns length, 0=end of file

  bool seekSet(uint32_t position) { return file.seek(position); }
  bool seekEnd() { return file.seek(0, fs::SeekEnd); }
  int size() { return file.size(); }
  int position() { return file.position(); }
  int available() { return file.available(); }
  void close() { file.close(); }
  uint8_t getError() { return file.getWriteError(); }

  bool isDirectory() { return file && file.isDirectory(); }
  bool isFile() { return file && !file.isDirectory(); }
  File32 openNextFile() { return File32(file.openNextFile()); }
  void getName(char *name, size_t size) { strlcpy(name, file.name(), size); }

private:
  fs::File file;
};

class Adafruit_FlashTransport_QSPI {};

class Adafruit_SPIFlash {
public:
  Adafruit_SPIFlash(Adafruit_FlashTransport_QSPI *) {}
  bool begin() { return true; }
  uint32_t getJEDECID() { return 0; }
  uint32_t size();
};

class FatFileSystem {
public:
  bool begin(Adafruit_SPIFlash *);
  bool exists(const char *path);
  bool mkdir(const char *path);
  bool remove(const char *path);
  File32 open(const char *path, const char *mode = FILE_READ);
  File32 open(const char *path, int flags);
};
