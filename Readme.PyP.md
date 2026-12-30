# Griduino on the Adafruit PyPortal

Griduino is a GPS display for a vehicle dashboard. It shows ham radio operators which Maidenhead grid square they are in, and how far it is to the next one. This version runs on the [Adafruit PyPortal](https://www.adafruit.com/product/4116), a 3.2-inch 320x240 touchscreen board with a SAMD51 processor.

It is built from the same source files as the original Feather M4 version ([README.md](README.md)) and keeps its screens. There is also a version for the M5Stack Tab5 ([Readme.M5.md](Readme.M5.md)).

![Grid screen](docs/img/pyportal/grid.png)

*All pictures were taken on the device. The position and the satellites in them are made up.*

**Contents:** [Hardware](#hardware) · [Install](#install) · [Using it](#using-it) · [GPS test](#gps-test) · [Tools for the computer](#tools-for-the-computer) · [Source code](#source-code) · [Limits](#known-limits)

## Hardware

| Qty | Part | Notes |
|---|---|---|
| 1 | [Adafruit PyPortal, 4116](https://www.adafruit.com/product/4116) | Has the display, touch, speaker and storage |
| 1 | [Adafruit Mini GPS PA1010D, 4415](https://www.adafruit.com/product/4415) | Connected by I2C |
| 1 | 4-pin I2C cable | From the GPS to the PyPortal's middle connector, the one marked I2C |
| 1 | USB power supply or power bank | The PyPortal has no battery. See [Power banks](#power-banks) |
| 1 | CR1220 coin cell (optional) | In the GPS holder. Keeps its clock and satellite data while the power is off |
| 1 | BMP388 or BMP390 barometer (optional) | Same I2C bus. Not tried yet |

No soldering is needed for the GPS, only the cable. The GPS cannot use the serial port as on the Feather, because the PyPortal's `Serial1` goes to its Wi-Fi chip.

> [!WARNING]
> The PyPortal's I2C connector supplies **5 V** unless you change its solder jumper. The GPS board then pulls the I2C lines towards 5 V, but the processor is made for 3.3 V. It worked in our tests, but for long-term use change the jumper on the back: with the power off, cut the trace between the middle and 5 V pads, then join the middle and 3 V pads.

## Install

You need [PlatformIO](https://platformio.org/) and Python 3.

> [!CAUTION]
> This replaces CircuitPython, and step 1 erases the files on the PyPortal. Copy anything you want to keep first.

### 1. Copy the voice files, once

Do this while the PyPortal still runs CircuitPython and shows the `CIRCUITPY` drive.

1. Erase the drive from the CircuitPython prompt (REPL):

   ```python
   import storage
   storage.erase_filesystem()
   ```

2. Unzip [downloads/audio_male.zip](downloads/audio_male.zip), and copy its `audio` folder to the `CIRCUITPY` drive. The files must be in `/audio`, such as `/audio/a.wav`.
3. Eject the drive.

Without the voice files, choose Morse code in the settings.

### 2. Build and install Griduino

From the main folder of this repository:

```sh
pio run -d pyportal
python3 uf2conv.py -c -b 0x4000 -f 0x55114460 -o pyportal/.pio/griduino.uf2 pyportal/.pio/build/pyportal/firmware.bin
```

Then press the PyPortal's reset button **twice, quickly**. A drive called `PORTALBOOT` appears. Copy `pyportal/.pio/griduino.uf2` to it, and Griduino starts by itself.

To update later, repeat only this step. It keeps the voice files, settings and track.

> [!NOTE]
> `pio run -t upload` stopped partway in our test and left the PyPortal without a working program. If that happens, press reset twice and copy the `.uf2` file as above.

### First start

After the start animation and the help screen, about 15 seconds, the [GPS test](#gps-test) opens. It changes to the grid screen when the GPS has a position. Put the GPS under open sky, with the flat ceramic square facing up. The first position can take several minutes, and may not come at all indoors or behind coated glass.

## Using it

| Tap | What it does |
|---|---|
| **Gear**, top left | Opens the settings |
| **Arrow**, top right | Goes to the next page: compass, clock, satellites, altitude, grid size and others |
| **Bottom third of the screen** | Changes the brightness, on pages without buttons there |

The barometer page only appears when a barometer is connected.

### Settings

The gear opens a list with the present value of each setting:

| Settings | Maintenance |
|---|---|
| ![Settings](docs/img/pyportal/settings.png) | ![Maintenance](docs/img/pyportal/maintenance.png) |

- **Sound** selects speech, Morse code or no audio.
- **Announce** selects every new 4-digit grid, or also the small 6-digit ones.
- **Position**, under Maintenance, can play a made-up trip to try Griduino indoors.
- **Erase storage** also erases the voice files.

**Night colors** turns every page dim amber:

![Night colors](docs/img/pyportal/night.png)

## GPS test

This page shows what the GPS receives. It opens at startup until there is a position, and is also in the settings.

![GPS test](docs/img/pyportal/gps-test.png)

There is one bar for each satellite, with its signal in dB. **G** is GPS and **R** is GLONASS. Green is 30 dB or more, enough to download the satellite's orbit. Yellow is weaker.

| Status | Meaning |
|---|---|
| **No data from the GPS** | Check the cable |
| **Hears no satellites** | The GPS works, but needs a better view of the sky |
| **Hears 2, needs 4** | It has begun to receive |
| **Signals are too weak** | Four or more satellites, but fewer than four are green |
| **Downloading orbits, wait** | Keep it still for a few minutes |
| **Position found** | Weak signals are enough to keep a position once it has one |

The bottom line, added after this picture was taken, is for finding faults:

`3.27 V, USB on, loop 99k, GPS 186, touch 2/0`

These are the lowest supply voltage, the USB connection to a computer, passes of the main loop each second, GPS messages received, and the touch pressure and number of taps. If Griduino froze and restarted by itself, the line shows where it stopped instead, such as `Restart 2, stopped in CHK_GPS_READ`.

## Tools for the computer

Connect the PyPortal by USB. Close any other program that uses its serial port.

| Command | What it does |
|---|---|
| `python3 pyportal/gps_monitor.py` | Shows the satellites and explains what the GPS is doing. Also saves the readings to `gps_monitor.csv`. Needs no extra packages |
| `python3 pyportal/screenshot.py <port> picture.png` | Saves a picture of the screen. Needs `pyserial` and `Pillow` |

These commands also work from a serial monitor: `test speech` plays all the voice files, `test gps` opens the GPS test with made-up satellites, `tap 20 20` acts like a finger at that place, and `help` lists the others.

> [!CAUTION]
> Pictures of the screen and `gps_monitor.csv` can show your exact position. Check them before you share them.

## Source code

Changes to the shared files are inside `#if defined(GRIDUINO_PYPORTAL)` where they apply only to the PyPortal.

| Location | Contents |
|---|---|
| [pyportal/platformio.ini](pyportal/platformio.ini) | Build settings and libraries |
| [pyportal/view_pyportal.h](pyportal/view_pyportal.h) | Settings list, Maintenance and GPS test |
| [pyportal/lib/PyPortalHardware](pyportal/lib/PyPortalHardware) | Smooth text, night colors, speech, software volume and speaker amplifier |
| [pyportal/fonts](pyportal/fonts) | Makes the smooth fonts from Liberation Sans |
| [pyportal/pyportal_1MB_256KB.ld](pyportal/pyportal_1MB_256KB.ld) | Allows all of the chip's memory. Adafruit's own file allows 192 of its 256 KB RAM, which is not enough |
| [hardware.h](hardware.h) | Pins and touch calibration |

The PyPortal has no volume chip, so the volume is calculated for each sound sample. Speech is read from storage in small pieces while it plays. The amplifier is on only during a sound, because it hisses.

## Known limits

- **Not road-tested yet.** It has had a GPS position, but has not crossed a grid line with a real one.
- **Not tested:** touch with the screen flipped, a barometer, Erase storage, and the female voice files.
- **SD card:** not used. Maps and saving tracks to a card are only in the Tab5 version.
- **Settings were lost once** after an install, and could not be made to happen again.
- **Feather and Tab5:** both compile with these changes, but were not run on those devices.

### Power banks

Griduino works from a computer, a Goal Zero and another battery. On one Anker 10,000 mAh power bank it stops soon after starting: no GPS data and no touch. The cause is not known yet. If you see this, try another power supply, and look at the bottom line of the GPS test.

## Credits

Griduino was created by Barry Hansen, K7BWH (software) and John Vanderbeck, KM7O (hardware). The original project is [barry-ha/Griduino](https://github.com/barry-ha/Griduino). See [LICENSE](LICENSE) for its terms, and [pyportal/fonts/LICENSE-Liberation.txt](pyportal/fonts/LICENSE-Liberation.txt) for the fonts.
