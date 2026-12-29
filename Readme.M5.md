# Griduino on the M5Stack Tab5

Griduino is a GPS display for a vehicle dashboard. It shows ham radio operators which Maidenhead grid square they are in, and how far it is to the next one. This branch runs it on the [M5Stack Tab5](https://docs.m5stack.com/en/core/Tab5), a 5-inch 1280x720 touchscreen device with an ESP32-P4 processor.

The GPS and grid calculations are shared with the original Griduino. The screens are new, drawn for the larger display. The original Feather M4 version is built from the same source files; see [README.md](README.md).

![Home screen, Grid view](docs/img/tab5/home-grid.png)

*All pictures were taken on the device. The trip, position and saved file in them are made up.*

**Contents:** [What it does](#what-it-does) · [Hardware](#hardware) · [Install](#install) · [Home screen](#home-screen) · [Tools](#tools) · [Settings](#settings) · [SD card](#tracks-on-the-sd-card) · [Map](#map-on-the-sd-card) · [Source code](#source-code) · [Limits](#known-limits)

## What it does

- Shows your grid square, the next one, and the time and distance to reach it
- Announces each new grid by voice or in Morse code, with 4 or 6 characters
- Draws your track, and saves it to a microSD card for Google Earth
- Has a night mode that turns every screen dim amber
- Remembers your settings and track when the power is off

## Hardware

### Bill of materials

| Qty | Part | Where | Notes |
|---|---|---|---|
| 1 | M5Stack Tab5, with ESP32-P4 | [M5Stack store](https://shop.m5stack.com/products/m5stack-tab5-iot-development-kit-esp32-p4), [specifications](https://docs.m5stack.com/en/core/Tab5) | The *Tab5 Kit* (K145) includes a battery; the *Tab5* (C145) does not |
| 1 | Adafruit Ultimate GPS, PA1616S | [Adafruit 746](https://www.adafruit.com/product/746), $29.95 | Solder on the included header pins |
| 1 | Jumper wires, female to male, pack of 40 | [Adafruit 826](https://www.adafruit.com/product/826), $3.95 | Male end into the Tab5, female end onto the header pins |
| 1 | BMP180 barometer board (optional) | [SK Pang](https://www.skpang.co.uk/products/barometric-pressure-sensor-bmp180-breakout) (UK), [Soldered](https://soldered.com/products/pressure-temperature-sensor-bmp180-breakout) (EU), [GY-68 on Amazon](https://www.amazon.com/GalaxyElec-1pcs-lot-Pressure-Sensor/dp/B082HTWD36) | See the note below |
| 1 | microSD card, FAT32 (optional) | Any store | For saving tracks and for the map |
| 1 | CR1220 coin cell (optional) | [Adafruit 380](https://www.adafruit.com/product/380), $0.95, or any store | Keeps the GPS clock and satellite data while the power is off |

Prices are from 2026-12-29, without shipping. You also need a USB cable to install Griduino, and a soldering iron for the header pins.

> [!NOTE]
> **About the barometer:** Griduino on the Tab5 supports the BMP180 (and the older BMP085). Adafruit no longer sells either one, and its newer BMP280, BMP388 and BMP390 boards do not work with this version. The three BMP180 boards above are from other sellers and have not been tried with Griduino, so check the stock and that the board accepts 3.3 V. Our own tests used the BMP180 on Adafruit's 10-DOF board, [product 1604](https://www.adafruit.com/product/1604), which is no longer sold.
>
> Would you like support for another barometer? Please ask. This is one of several projects we work on, so time is limited, but if the part is in stock we will be glad to help as time allows.

### Wiring diagram

![Wiring of the GPS and barometer to ExtPort1](docs/img/tab5/wiring.svg)

### GPS wiring

Connect the GPS to **ExtPort1**, the 10-hole socket next to the microSD slot.

| GPS pin | Tab5 label |
|---|---|
| VIN | 3V3 |
| GND | GND (top row, next to EXT 5V) |
| TX | G49 |
| RX | G50 |

### Barometer wiring

The barometer uses the same socket. It is optional, and Griduino finds it by itself.

| Barometer pin | Tab5 label |
|---|---|
| VIN | 3V3 (join it with the GPS wire, there is only one 3V3 hole) |
| GND | GND (any free one) |
| SDA | G0 |
| SCL | G1 |

### The socket

With the screen facing up, the labels are:

| | | | | |
|---|---|---|---|---|
| **G49** | **G0** | EXT 5V | **GND** | **GND** |
| **G50** | **G1** | **3V3** | GND | HVIN |

> [!WARNING]
> Do not connect anything to **HVIN**. It carries the 6 to 24 V supply and would destroy the GPS and the barometer. Do not power the barometer from **EXT 5V** either: its SDA and SCL lines would then put 5 V on the Tab5, which is made for 3.3 V. Connect the wires with the Tab5 switched off, and check each one against the printed labels first.

## Install

You need [PlatformIO](https://platformio.org/). The first build downloads the ESP32-P4 tools and libraries. Connect the Tab5 by USB, then:

```sh
cd tab5
pio run -t uploadfs    # voice files, needed once
pio run -t upload      # the program
```

> [!IMPORTANT]
> `uploadfs` erases the saved settings and track. To update Griduino later, run only `pio run -t upload`.

Without the voice files, Griduino uses Morse code instead of speech.

To check the GPS wiring on its own, install the test sketch in [examples/Tab5_GPS_Test](examples/Tab5_GPS_Test) with `pio run -t upload` from that folder. It replaces Griduino until you install that again.

### First start

![Startup screen](docs/img/tab5/boot.png)

The Home screen appears about 3 seconds after this animation starts. Then the GPS needs a view of the sky. Its first position can take several minutes, and longer indoors.

## Home screen

Four buttons are always on the right:

| Button | What it does |
|---|---|
| **Home** | Returns to the Home screen |
| **Mode** | Goes to the next Home view: Grid, Countdown, Map |
| **Tools** | Opens the tools and settings |
| **Night** / **Day** | Switches the colors |

The top line shows the satellites, the SD card and the time in UTC.

### Three views

**Grid** is the picture at the top of this page. It shows your position and track in the grid square, with the distance to all four neighbors.

**Countdown** has the largest figures:

![Countdown view](docs/img/tab5/home-countdown.png)

**Map** shows your track on a map, with parts of the adjacent grids around yours. It needs a [map on the SD card](#map-on-the-sd-card); without one, the background is black:

![Map view](docs/img/tab5/home-map.png)

The countdown assumes that you keep your present speed and direction. When you are parked, the Grid view shows the nearest grid instead:

| Parked | No GPS position |
|---|---|
| ![Parked](docs/img/tab5/home-parked.png) | ![Searching for satellites](docs/img/tab5/home-searching.png) |

Without a GPS position, the last known grid is gray and the distances are hidden.

### Night mode

![Night mode](docs/img/tab5/home-night.png)

## Tools

![Tools page](docs/img/tab5/tools.png)

Each tile shows a live value. Tap one to open it.

| | |
|---|---|
| **Compass:** speed, direction of travel and position | **Time:** UTC and local time. Set the time zone with − and + |
| ![Compass](docs/img/tab5/compass.png) | ![Time](docs/img/tab5/time.png) |
| **Altitude:** from the barometer, and from the GPS to compare | **Barometer:** air pressure, its trend, and a graph of three days |
| ![Altitude](docs/img/tab5/altitude.png) | ![Barometer](docs/img/tab5/barometer.png) |
| **Satellites:** the number in use, now and over the last minutes | |
| ![Satellites](docs/img/tab5/satellites.png) | |
| **Grid size:** width and height of your grid at this latitude | **Ten-mile alert:** distance and direction from a starting point that you set with *Start here* |
| ![Grid size](docs/img/tab5/grid-size.png) | ![Ten-mile alert](docs/img/tab5/ten-mile.png) |

The barometer measures altitude more smoothly than the GPS, but it depends on the weather. Tap **Match GPS** when the GPS has a good position, or set the pressure at sea level from a weather report. Without a barometer, the Altitude page shows the GPS altitude.

**Maintenance** clears the track, restarts the GPS or Griduino, and reformats the internal storage. Each action asks you to confirm. Reformat also erases the voice files, so run `pio run -t uploadfs` afterwards.

## Settings

![Settings page](docs/img/tab5/settings.png)

| Setting | Notes |
|---|---|
| **Volume** | 0 to 10. Each tap plays an example |
| **Announce a new grid** | *Speech* spells the grid, such as "D M 7 9". *Silent* also turns off the Morse signal for a lost GPS position |
| **Which grids** | Announce every new 4-digit grid, or also the small 6-digit ones |
| **Position from** | *Simulator* plays a made-up trip, for trying Griduino indoors. It returns to *GPS* after a restart |
| **USB data** | Sends the GPS's NMEA messages to a computer |
| **Map** | Shows the map in the Map view, when the SD card has one |
| **Screen** | *Flipped* turns the picture upside down, for mounting the Tab5 the other way up |

## Tracks on the SD card

![Save track page](docs/img/tab5/save-track.png)

With a card in the slot, Griduino saves your track each time you enter a new grid, including the small 6-digit ones. **Save now** also adds your present position.

- There is one file for each day, such as `Griduino/2026-12-29.kml`. Open it with Google Earth.
- Each point holds the time, speed and altitude.
- Simulated trips are not saved.
- Files that Griduino did not make are left alone.
- Without a card, the last 2,500 points stay in Griduino's memory. They are written to the card later.

The top line shows when you can remove the card:

| Top line | Meaning |
|---|---|
| **SD IN** (green) | Safe to remove |
| **SAVING** (orange) | Leave the card in |
| **READING** (orange) | Reading the map; leave the card in |
| **SD ERR** (red) | The last save failed. The Save track page shows the likely reason |
| **NO SD** (red) | No card found |

Cards must be formatted as FAT32, which the Mac's Disk Utility calls *MS-DOS (FAT32)*. exFAT does not work. Many cards of 64 GB or more come as exFAT, so format those on a computer first.

## Map on the SD card

Put a map file in the folder `maps` of the SD card, for example `maps/world.pmtiles`. Griduino uses the first `.pmtiles` file it finds there. It must be a **vector** map in the [OpenMapTiles](https://openmaptiles.org/schema/) layout, which [Planetiler](https://github.com/onthegomap/planetiler) can make from OpenStreetMap data. A map of the whole world up to zoom level 7 is about 210 MB and shows coasts, rivers, forests, fields, parks, borders, main roads and towns. A file on a FAT32 card can be up to 4 GB.

- The map is drawn once for each grid, which takes 1 to 3 seconds. Then it stays in memory, so you can remove the card until you enter the next grid.
- Place names are in the local language. Names in other alphabets are shown in English or Latin letters, when the map has them.
- The map must show the credit to OpenMapTiles and OpenStreetMap, so please keep it in pictures that you share.

> [!CAUTION]
> Track files show where you have been, including your home. Check a file before you share it.

## Source code

Changes to the shared files are inside `#if defined(GRIDUINO_TAB5)` where they apply only to the Tab5.

| Location | Contents |
|---|---|
| [tab5/platformio.ini](tab5/platformio.ini) | Build settings and library versions |
| [tab5/](tab5) `view_tab5_*.h` | The Tab5 screens: what to show and what each button does |
| [tab5/lib/Tab5Hardware](tab5/lib/Tab5Hardware) | Replaces the Feather's hardware libraries: display, touch, sound, storage, barometer and watchdog. It also draws the screens and writes the SD card |
| [tab5/fonts](tab5/fonts) | Smooth fonts, made from Liberation Sans by `make_fonts.py` |
| [examples/Tab5_GPS_Test](examples/Tab5_GPS_Test) | GPS wiring test |

The voice files come from `examples/DAC_grid_names/male`. The build copies them for `uploadfs`.

These fixes in the shared code also apply to the Feather version:

- The altimeter no longer passes a number to the log where text is expected. This crashed the Tab5.
- With 6 digits selected, a new grid is announced once, with all 6 characters.
- The announcement example follows the 4 or 6 digit setting.
- *Silent* also silences the signal for a lost GPS position.
- The watchdog no longer interrupts Reformat.

## Known limits

- **Not road-tested yet.** The countdown, the announcements while driving and daylight readability have only been tried while parked.
- **Not tested:** Reformat, GPS cold start, a full SD card, and removing the card while it is in use.
- **Feather version:** it compiles with these changes, but has not been run on a Feather.
- **Barometer:** only the BMP180 is supported on the Tab5. Its readings have not been compared with another barometer.
- **Old style:** the Reformat progress screen still uses the original 320x240 drawing, enlarged.

## Credits

Griduino was created by Barry Hansen, K7BWH (software) and John Vanderbeck, KM7O (hardware). The original project is [barry-ha/Griduino](https://github.com/barry-ha/Griduino). See [LICENSE](LICENSE) for its terms, and [tab5/fonts/LICENSE-Liberation.txt](tab5/fonts/LICENSE-Liberation.txt) for the fonts.

The map in the pictures is © [OpenMapTiles](https://www.openmaptiles.org/) © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright).
