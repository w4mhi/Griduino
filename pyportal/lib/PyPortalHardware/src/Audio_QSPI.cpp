#include "Audio_QSPI.h"
#include "PyPortal.h"
#include <Adafruit_SPIFlash.h>
#include <Adafruit_SleepyDog.h>
#include <SdFat.h>

volatile int32_t pyportalVolume = 0;

namespace {

const int DAC_MIDPOINT = 2048;   // = exactly half of 2^12
const int WAV_HEADER   = 44;     // bytes

Adafruit_FlashTransport_QSPI transport;
Adafruit_SPIFlash flash(&transport);
FatVolume fatfs;

// ----- playback: play() reads the file into a small ring buffer, and a timer interrupt sends it to the DAC
// Timers: TC2 is used by the display and TC4 by Morse code
const uint32_t TIMER_CLOCK = 48000000;   // Hz, GCLK1
const uint32_t RING_SIZE   = 2048;       // samples, 1/8 second. Must be a power of 2

int16_t ring[RING_SIZE];
volatile uint32_t ringHead = 0;   // number of samples written, only changed by play()
volatile uint32_t ringTail = 0;   // number of samples played, only changed by the interrupt

void startTimer(uint32_t sampleRate) {
  GCLK->PCHCTRL[TC5_GCLK_ID].reg = GCLK_PCHCTRL_GEN_GCLK1 | GCLK_PCHCTRL_CHEN;   // same clock as TC4
  while (!(GCLK->PCHCTRL[TC5_GCLK_ID].reg & GCLK_PCHCTRL_CHEN)) {
  }
  MCLK->APBCMASK.reg |= MCLK_APBCMASK_TC5;

  TC5->COUNT16.CTRLA.bit.SWRST = 1;
  while (TC5->COUNT16.SYNCBUSY.bit.SWRST) {
  }
  TC5->COUNT16.CTRLA.reg = TC_CTRLA_MODE_COUNT16 | TC_CTRLA_PRESCALER_DIV1;
  TC5->COUNT16.WAVE.reg  = TC_WAVE_WAVEGEN_MFRQ;
  TC5->COUNT16.CC[0].reg = TIMER_CLOCK / sampleRate - 1;
  while (TC5->COUNT16.SYNCBUSY.bit.CC0) {
  }
  TC5->COUNT16.INTENSET.reg = TC_INTENSET_MC0;
  NVIC_SetPriority(TC5_IRQn, 2);
  NVIC_ClearPendingIRQ(TC5_IRQn);
  NVIC_EnableIRQ(TC5_IRQn);

  TC5->COUNT16.CTRLA.bit.ENABLE = 1;
  while (TC5->COUNT16.SYNCBUSY.bit.ENABLE) {
  }
}

void stopTimer() {
  TC5->COUNT16.CTRLA.bit.ENABLE = 0;
  while (TC5->COUNT16.SYNCBUSY.bit.ENABLE) {
  }
  NVIC_DisableIRQ(TC5_IRQn);
}

bool mountFlash() {
  return flash.begin() && fatfs.begin(&flash);
}

// open a file and read its header. The caller closes the file.
bool openWave(File32 &file, WaveInfo *pInfo, const char *filename) {
  memset(pInfo, 0, sizeof(*pInfo));
  strncpy(pInfo->filename, filename, sizeof(pInfo->filename) - 1);

  file = fatfs.open(filename, O_RDONLY);
  if (!file) {
    return false;
  }
  uint8_t header[WAV_HEADER];
  if (file.read(header, sizeof(header)) != WAV_HEADER || memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0) {
    return false;
  }
  uint16_t format, channels, bits;
  uint32_t rate;
  memcpy(&format, header + 20, 2);
  memcpy(&channels, header + 22, 2);
  memcpy(&rate, header + 24, 4);
  memcpy(&bits, header + 34, 2);
  if (format != 1 || channels != 1 || bits != 16 || rate < 4000 || rate > 48000) {
    return false;
  }
  uint32_t dataSize;
  memcpy(&dataSize, header + 40, 4);
  dataSize = min(dataSize, (uint32_t)file.size() - WAV_HEADER);   // do not trust the header

  pInfo->filesize       = file.size();
  pInfo->samplesPerSec  = rate;
  pInfo->bytesPerSample = 2;
  pInfo->numSamples     = dataSize / 2;
  pInfo->holdtime       = 1000000 / rate;
  return true;
}

}   // namespace

bool AudioQSPI::begin() {
  bool ok = mountFlash();
  if (!ok) {
    Serial.println("Speech: cannot read the flash memory");
  }
  return ok;
}

bool AudioQSPI::getInfo(WaveInfo *pInfo, const char *filename) {
  File32 file;
  bool ok = openWave(file, pInfo, filename);
  file.close();
  return ok;
}

extern "C" void TC5_Handler(void) {
  TC5->COUNT16.INTFLAG.reg = TC_INTFLAG_MC0;   // acknowledge interrupt
  if (ringTail != ringHead) {                  // if the buffer is empty, hold the last sample
    // 12-bit DAC: divide the 16-bit sample by 16
    int32_t value = DAC_MIDPOINT + pyportalScale(ring[ringTail % RING_SIZE] / 16);
    while (DAC->SYNCBUSY.bit.DATA0) {
    }
    DAC->DATA[0].reg = constrain(value, 0, 4095);
    ringTail         = ringTail + 1;
  }
}

bool AudioQSPI::play(const char *filename) {
  WaveInfo info;
  File32 file;
  bool ok = openWave(file, &info, filename);
  if (ok) {
    Watchdog.reset();                  // a 6-digit grid takes several seconds
    analogWrite(DAC0, DAC_MIDPOINT);   // the Arduino core turns on the DAC

    ringHead     = 0;
    ringTail     = 0;
    bool started = false;
    int unread   = info.numSamples;
    while (unread > 0) {
      // fill the free space, without wrapping around the end of the buffer
      uint32_t start = ringHead % RING_SIZE;
      int count      = min(min(RING_SIZE - (ringHead - ringTail), RING_SIZE - start), (uint32_t)256);
      count          = min(count, unread);
      if (count > 0) {
        if (file.read(&ring[start], count * 2) != count * 2) {
          ok = false;
          break;
        }
        ringHead = ringHead + count;
        unread -= count;
      }
      if (!started && (unread == 0 || ringHead == RING_SIZE)) {
        startTimer(info.samplesPerSec);
        started = true;
      }
    }
    if (started) {
      while (ringTail != ringHead) {   // play the rest
      }
      stopTimer();
    }
    analogWrite(DAC0, DAC_MIDPOINT);
  }
  file.close();
  if (!ok) {
    Serial.print("Speech: cannot play ");
    Serial.println(filename);
  }
  return ok;
}
