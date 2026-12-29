// See Adafruit_BMP3XX.h
#include "Adafruit_BMP3XX.h"
#include <Adafruit_BMP085.h>

static const int PIN_SDA = 0, PIN_SCL = 1;
static const uint32_t FRESH = 900;      // msec, one reading takes about 40 msec
static const uint32_t OLD   = 5000;     // msec, don't mix with readings before this
static const uint32_t RETRY = 10000;    // msec, look again for a missing sensor

static Adafruit_BMP085 sensor;   // also handles the BMP180
static bool connected    = false;
static bool hasReading   = false;
static uint32_t readTime = 0, searchTime = 0;
static float pascals = 0, celsius = 0;

static bool answers() {
  Wire.beginTransmission(BMP3XX_DEFAULT_ADDRESS);
  return Wire.endTransmission() == 0;
}

static bool search() {
  searchTime = millis();
  hasReading = false;
  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  Wire.setTimeOut(20);
  connected = answers() && sensor.begin(BMP085_ULTRAHIGHRES, &Wire);   // checks the chip ID
  return connected;
}

static bool readOnce(float *p, float *t) {
  if (!answers()) {
    return false;
  }
  *t = sensor.readTemperature();
  *p = sensor.readPressure();
  return *p > 30000 && *p < 110000 && *t > -40 && *t < 85;   // limits of the sensor
}

bool Adafruit_BMP3XX::begin_I2C(uint8_t address, TwoWire *wire) { return search(); }
uint8_t Adafruit_BMP3XX::chipID() { return 0; }
bool Adafruit_BMP3XX::isConnected() { return performReading(); }

bool Adafruit_BMP3XX::performReading() {
  const uint32_t age = millis() - readTime;
  if (connected && hasReading && age < FRESH) {
    return true;
  }
  if (!connected && (millis() - searchTime < RETRY || !search())) {
    return false;
  }
  // A single reading is only good to about 0.3 m, so smooth them. Start with an average.
  const bool restart = !hasReading || age > OLD;
  const int count    = restart ? 4 : 1;
  float sumP = 0, sumT = 0;
  for (int ii = 0; ii < count; ii++) {
    float p, t;
    if (!readOnce(&p, &t)) {
      connected = hasReading = false;
      searchTime             = millis();
      return false;
    }
    sumP += p;
    sumT += t;
  }
  if (restart) {
    pascals = sumP / count;
    celsius = sumT / count;
  } else {
    pascals += 0.25f * (sumP - pascals);
    celsius += 0.25f * (sumT - celsius);
  }
  hasReading = true;
  readTime   = millis();
  return true;
}

float Adafruit_BMP3XX::readTemperature() { return performReading() ? celsius : 0; }
float Adafruit_BMP3XX::readPressure() { return performReading() ? pascals : 0; }
float Adafruit_BMP3XX::readAltitude(float seaLevel) {
  return performReading() ? 44330.0f * (1.0f - powf(pascals / 100.0f / seaLevel, 0.1903f)) : 0;   // same formula as the original library
}
