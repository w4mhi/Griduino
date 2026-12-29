/*
  Tab5_GPS_Test -- check an Adafruit Ultimate GPS wired to an M5Stack Tab5

  Shows on the Tab5 screen:
    - whether GPS data arrives, and whether the GPS answers commands
    - satellites, position, altitude, UTC time and grid square
    - the last sentence received, and a dot wherever the screen is touched

  Hardware: M5Stack Tab5, and Adafruit Ultimate GPS https://www.adafruit.com/product/746

  Wiring:   GPS pin    Tab5 ExtPort1 label
            VIN        3V3
            GND        GND
            TX         G49
            RX         G50
            Do not connect anything to HVIN: it carries 6-24 volts.
*/

#include <M5Unified.h>
#include <Adafruit_GPS.h>

// ---------- Hardware Wiring ----------
const int PIN_GPS_RX = 49;   // Tab5 receives, from GPS "TX"
const int PIN_GPS_TX = 50;   // Tab5 sends, to GPS "RX"

// ---------- Timing, milliseconds ----------
const uint32_t REDRAW_INTERVAL = 500;
const uint32_t QUERY_INTERVAL  = 5000;   // ask for the firmware version until the GPS answers
const uint32_t BAUD_TIMEOUT    = 4000;   // no valid sentence for this long: try the next baud rate
const uint32_t DATA_TIMEOUT    = 3000;   // no valid sentence for this long: the GPS is not talking

// 9600 is the power-up default. Griduino switches the GPS to 57600, which it keeps while it has power.
const uint32_t BAUD_RATES[] = {9600, 57600};
const int NUM_BAUD_RATES    = sizeof(BAUD_RATES) / sizeof(BAUD_RATES[0]);

// ---------- Screen ----------
const int SCREEN_W  = 1280;
const int SCREEN_H  = 720;
const int LEFT      = 40;
const int COL_VALUE = 330;

Adafruit_GPS GPS(&Serial1);
M5Canvas canvas(&M5.Display);

int baudIndex          = 0;
uint32_t bytesReceived = 0;
uint32_t lastByteTime  = 0;
uint32_t lastValidTime = 0;   // when the last sentence with a good checksum arrived
uint32_t baudStartTime = 0;
uint32_t lastQueryTime = 0;
uint32_t lastDrawTime  = 0;
bool everValid         = false;
bool gpsAnswered       = false;   // the GPS replied to a command, so both data wires work
int satsInView         = 0;
char lastSentence[MAXLINELENGTH + 1] = "";
int touchX = -1, touchY = -1;

//=========== grid square ==================================
// Same calculation as Grids::calcLocator() in Griduino's grid_helper.h, 6 digits
void calcLocator(char result[7], double lat, double lon) {
  double r = (lon + 180.0) / 20.0 + 1e-7;
  double t = (lat + 90.0) / 10.0 + 1e-7;
  result[0] = 'A' + (int)r;
  result[1] = 'A' + (int)t;
  r         = 10.0 * (r - floor(r));
  t         = 10.0 * (t - floor(t));
  result[2] = '0' + (int)r;
  result[3] = '0' + (int)t;
  r         = 24.0 * (r - floor(r));
  t         = 24.0 * (t - floor(t));
  result[4] = 'a' + (int)r;
  result[5] = 'a' + (int)t;
  result[6] = 0;
}

//=========== GPS ==========================================
void openGpsPort() {
  Serial1.end();
  Serial1.setRxBufferSize(4096);   // holds the sentences that arrive while the screen is drawn
  Serial1.begin(BAUD_RATES[baudIndex], SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
  baudStartTime = millis();
  Serial.printf("Listening to GPS at %lu baud\n", (unsigned long)BAUD_RATES[baudIndex]);
}

bool isChecksumValid(const char *nmea) {
  const char *start = strchr(nmea, '$');
  const char *star  = start ? strchr(start, '*') : nullptr;
  if (!star) {
    return false;
  }
  uint8_t sum = 0;
  for (const char *p = start + 1; p < star; p++) {
    sum ^= (uint8_t)*p;
  }
  return isxdigit(star[1]) && isxdigit(star[2]) && strtoul(star + 1, nullptr, 16) == sum;
}

void handleSentence(char *nmea) {
  if (!isChecksumValid(nmea)) {
    return;
  }
  everValid     = true;
  lastValidTime = millis();

  strlcpy(lastSentence, strchr(nmea, '$'), sizeof(lastSentence));
  lastSentence[strcspn(lastSentence, "\r\n")] = 0;
  Serial.println(lastSentence);

  if (strncmp(lastSentence, "$PMTK705", 8) == 0) {
    gpsAnswered = true;
  }
  if (strncmp(lastSentence + 3, "GSV,", 4) == 0) {   // $GPGSV,messages,number,satellites in view,...
    sscanf(lastSentence + 7, "%*d,%*d,%d", &satsInView);
  }
  GPS.parse(nmea);
}

void readGps() {
  while (Serial1.available()) {
    GPS.read();
    bytesReceived++;
    lastByteTime = millis();
    if (GPS.newNMEAreceived()) {
      handleSentence(GPS.lastNMEA());   // lastNMEA() also clears the "received" flag
    }
  }
}

bool isRecent(uint32_t when, uint32_t limit) {
  return millis() - when < limit;
}

//=========== screen =======================================
void drawRow(int y, const char *label, const char *value, uint16_t color = TFT_WHITE) {
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.drawString(label, LEFT, y);
  canvas.setTextColor(color);
  canvas.drawString(value, COL_VALUE, y);
}

void drawScreen() {
  const bool bytesNow = bytesReceived > 0 && isRecent(lastByteTime, DATA_TIMEOUT);
  const bool talking  = everValid && isRecent(lastValidTime, DATA_TIMEOUT);
  const bool hasFix   = talking && GPS.fix;

  const char *status;
  const char *hint;
  uint16_t color;
  if (hasFix) {
    status = "POSITION FIXED";
    hint   = "The GPS works.";
    color  = TFT_GREEN;
  } else if (talking) {
    status = "SEARCHING FOR SATELLITES";
    hint   = "GPS data is arriving. Give it a clear view of the sky.";
    color  = TFT_YELLOW;
  } else if (bytesNow) {
    status = "UNREADABLE DATA";
    hint   = "Trying another speed. If this stays, check the TX and GND wires.";
    color  = TFT_ORANGE;
  } else {
    status = everValid ? "GPS STOPPED TALKING" : "NO DATA FROM GPS";
    hint   = "Check GPS TX to G49, and GND. If they are right, try swapping TX and RX.";
    color  = TFT_RED;
  }

  char buf[80];
  canvas.fillSprite(TFT_BLACK);
  canvas.setTextDatum(top_left);

  canvas.setFont(&fonts::FreeSansBold24pt7b);
  canvas.setTextColor(color);
  canvas.drawString(status, LEFT, 30);
  canvas.setFont(&fonts::FreeSans18pt7b);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.drawString(hint, LEFT, 95);

  // grid square, large, on the right
  char grid[7] = "------";
  if (hasFix) {
    calcLocator(grid, GPS.latitude_fixed / 1e7, GPS.longitude_fixed / 1e7);
  }
  canvas.setFont(&fonts::FreeSansBold24pt7b);
  canvas.setTextSize(2);
  canvas.setTextDatum(top_right);
  canvas.setTextColor(hasFix ? TFT_CYAN : TFT_DARKGREY);
  canvas.drawString(grid, SCREEN_W - LEFT, 190);
  canvas.setTextSize(1);
  canvas.setTextDatum(top_left);

  canvas.setFont(&fonts::FreeSans18pt7b);
  if (talking) {
    snprintf(buf, sizeof(buf), "%d used, %d in view", (int)GPS.satellites, satsInView);
  } else {
    strlcpy(buf, "-", sizeof(buf));
  }
  drawRow(180, "Satellites", buf);

  if (hasFix) {
    snprintf(buf, sizeof(buf), "%.5f, %.5f", GPS.latitude_fixed / 1e7, GPS.longitude_fixed / 1e7);
  } else {
    strlcpy(buf, "-", sizeof(buf));
  }
  drawRow(240, "Position", buf);

  if (hasFix) {
    snprintf(buf, sizeof(buf), "%.0f m", GPS.altitude);
  }
  drawRow(300, "Altitude", buf);

  if (talking && GPS.year > 0) {
    snprintf(buf, sizeof(buf), "20%02d-%02d-%02d  %02d:%02d:%02d",
             GPS.year, GPS.month, GPS.day, GPS.hour, GPS.minute, GPS.seconds);
  } else {
    strlcpy(buf, "-", sizeof(buf));
  }
  drawRow(360, "UTC", buf);

  snprintf(buf, sizeof(buf), "%lu bytes at %lu baud",
           (unsigned long)bytesReceived, (unsigned long)BAUD_RATES[baudIndex]);
  drawRow(420, "Received", buf, talking ? TFT_GREEN : TFT_RED);

  drawRow(480, "Commands", gpsAnswered ? "GPS answered" : "No answer yet (GPS RX to G50)",
          gpsAnswered ? TFT_GREEN : TFT_YELLOW);

  if (touchX >= 0) {
    snprintf(buf, sizeof(buf), "%d, %d", touchX, touchY);
    drawRow(540, "Touch", buf, TFT_GREEN);
  } else {
    drawRow(540, "Touch", "Touch the screen to test it");
  }

  canvas.setFont(&fonts::FreeMono12pt7b);
  canvas.setTextColor(TFT_DARKGREY);
  canvas.drawString(lastSentence, LEFT, 650);

  if (touchX >= 0) {
    canvas.fillCircle(touchX, touchY, 20, TFT_MAGENTA);
  }
  canvas.pushSprite(0, 0);
}

//=========== setup ========================================
void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);
  Serial.println("Tab5_GPS_Test");

  M5.Display.setRotation(3);
  M5.Display.setBrightness(200);
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(SCREEN_W, SCREEN_H)) {
    M5.Display.setTextSize(3);
    M5.Display.println("Not enough memory for the screen buffer");
    while (true) {
      delay(1000);
    }
  }
  openGpsPort();
}

//=========== main work loop ===============================
void loop() {
  M5.update();
  readGps();

  if (M5.Touch.getCount() > 0) {
    auto t = M5.Touch.getDetail();
    touchX = t.x;
    touchY = t.y;
  }

  const bool talking = everValid && isRecent(lastValidTime, BAUD_TIMEOUT);
  if (!talking && !isRecent(baudStartTime, BAUD_TIMEOUT)) {
    baudIndex = (baudIndex + 1) % NUM_BAUD_RATES;
    openGpsPort();
  }

  if (talking && !gpsAnswered && !isRecent(lastQueryTime, QUERY_INTERVAL)) {
    lastQueryTime = millis();
    GPS.sendCommand(PMTK_Q_RELEASE);
  }

  if (!isRecent(lastDrawTime, REDRAW_INTERVAL)) {
    lastDrawTime = millis();
    drawScreen();
  }
  delay(2);
}
