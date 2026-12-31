# Astronomical Watch

A personal low-power astronomical watch on the **Waveshare ESP32-S3-Touch-AMOLED-2.06**. Everything
is computed on the watch from the time and the location set on its own setup page; no internet,
GPS or phone application is needed (the internet only for the weather and tonight's sky, if switched on). Battery life comes first: the processor sleeps most of the time.

Try it in the browser and install it from there: **https://huseyinkozan.gitlab.io/astronomical-watch/**
(also on [GitHub Pages](https://huseyinkozan.github.io/astronomical-watch/)).

## Features

- Face pages composed on the setup page: a digital or analog clock, large or among the Sun's and
  the Moon's paths (with the Milky Way and the planets), with lines and corners of information
- Fifteen other ways to see the time: the division of time, from the year to the second, an hourglass, a sand star,
  a spiral, a tower's stairs, a 24-hour dial (ezani, Italian or Japanese hours), a sundial with a star clock,
  the Sun's day, a flower of life, rings from the year to the second, a sunflower,
  binary lamps, the time in words, base 16
- Sun: rise, set, noon, twilights, golden and blue hours, day length, a sun compass
- Moon: phase, illumination, age, rise and set, the new crescent; the Hijri date,
  its day from sunset or from midnight
- Tide: an approximate tide from the Moon and the coast's interval, or the day's high and low waters with their heights
  from the internet, as a corner gauge, a wave icon and a day's curve
- Prayer times by Diyanet's method; solar, ezani and sidereal time, the qibla time
- Planets: the solar system, the sky, rise and set, distances; the coming meteor showers with their best hour and the Moon, also as a corner icon
- Clock page: world clock, stopwatch, countdown (with a regatta start), day counters, alarms
- Calendar page: Gregorian and Hijri months with Diyanet's religious days, the date in eight calendars (Hijri, Rumi, Iranian, Hebrew, Chinese, Indian, Ethiopian, Julian day),
  the animal calendars of the Turks and the Chinese, planetary hours, old hours, the folk calendar of Anatolia
- Tools: torch (red, amber, white, SOS), calculator, unit converter, spirit level with a
  height and distance sight, counter, dice and coin, metronome, emergency card
- Observing: an astrolabe with alidade, sundial and analemma, polar alignment, the Milky Way
  window, a deep-sky finder (Messier), eyepiece and night-photo calculators, a nautical almanac,
  satellite dish and solar panel aiming
- Cycle page: menstrual cycle tracking entered and read on the watch, an optional PIN, the
  next period's range, the fertile days as an estimate (not for contraception), warning signs,
  an adolescent mode and Diyanet's hayız rulings; hidden until shown
- A launcher lists every page's parts; a tap opens one, the BOOT key steps back
- Alarms at a clock time or a sky event or prayer time; they beep through the speaker
- Gauges in the screen corners: the battery, day or night, the Moon, the display timeout, the
  next prayer and more; a Wi-Fi icon to the setup page and the emergency card's blood type on the face
- A dim always-on face between uses (off by default); switches itself off when not moved or at
  10 % battery
- Raise to wake (off by default): a look at the raised wrist shows the time
- A red night mode from dusk to dawn, so that the eyes stay used to the dark
- Setup page over the watch's own Wi-Fi: time, location, faces, alarms, settings, software
  updates, a factory reset
- Internet updates (off by default): joins a known Wi-Fi for a few seconds now and then for the time,
  daylight saving and the weather
- Weather, while the internet is on: this hour, the next 24 hours, six days, on the coast the waves and
  the water, a corner icon with the temperature; data by [Open-Meteo](https://open-meteo.com/) (CC BY 4.0)
- Rain radar around the watch, hidden at first: the newest picture when its part is opened, the last hour in motion at a tap
  ([Weather data by RainViewer](https://www.rainviewer.com/)), with the lightning of the last half hour in Europe, Africa and the
  Middle East (contains modified [EUMETSAT](https://www.eumetsat.int/) Meteosat data 2026)
- Air quality of the next 24 hours, the day's highest UV, desert dust and pollen, the index and the UV also in a corner of the face (Open-Meteo with the models of the
  [Copernicus Atmosphere Monitoring Service](https://atmosphere.copernicus.eu/))
- Tonight's sky, while the internet is on: how good the night is for observing, from the clouds, the seeing
  ([7Timer](http://www.7timer.info/)), the dark hours and the Moon; a star as a corner icon
- The passes of the space stations ISS and Tiangong that the eye can see, seven days ahead, computed on the watch from their orbits,
  the next one also as a corner icon or gauge
  ([CelesTrak](https://celestrak.org/))
- What a radio receives where you are: the FM stations around, once a country is chosen (list by
  [FMbassy](https://github.com/cariacou/FMbassy)), medium and long wave stations with their direction, the short wave
  broadcasts on air now ([EiBi](http://www.eibispace.de/))
- The Sun's spots and flares and the Earth's magnetic field (Kp, storms, aurora), while the internet is on; Kp as a
  corner icon or gauge; data by [NOAA SWPC](https://www.swpc.noaa.gov/)
- The earthquakes around, the small ones near and the strong ones farther away, with distances to choose; data by
  [EMSC](https://www.emsc-csem.org/)
- Hidden at first, to be ticked in the setup page: asteroids that pass near the Earth, with their distance and size (data by [NASA JPL](https://cneos.jpl.nasa.gov/ca/)), and the
  next rocket launches in the world (data by [The Space Devs](https://thespacedevs.com/))
- With the asteroids, a comet bright enough for binoculars, when there is one: in their list and on the face with the Earth (credit:
  [COBS Comet Observation Database](https://cobs.si/), [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/))
- Small signs at the top of the face for what is new: an earthquake, a magnetic storm, bad weather to come, a running
  timer; gone once looked at
- English and Turkish

## Screenshots

| Always-on faces | Face pages |
|---|---|
| ![Always-on faces](docs/screenshots/en/always-on.gif) | ![Face pages](docs/screenshots/en/faces.gif) |

Every page and part, the default face pages, and the setup portal: **[English](docs/screenshots/en/README.md)** ·
**[Türkçe](docs/screenshots/tr/README.md)**. Taken from the watch in a fixed scene (Istanbul,
21 June 2026, 19:19); the always-on face is shown at full brightness, the watch dims it.

## Install and Update

The [site](https://huseyinkozan.gitlab.io/astronomical-watch/) installs the latest release from the
browser (Chrome or Edge on a computer). Releases are on the project's release page (GitLab and
GitHub), each with two files:

- `astronomical_watch-<version>-full.bin`: the first install over USB, one command
  (Python's esptool; if no port appears, hold BOOT while pressing PWR for the download mode).
  It also clears the settings, so it is meant for the first install only:

  ```bash
  pip install esptool
  esptool --chip esp32s3 -p /dev/ttyACM0 write-flash 0x0 astronomical_watch-<version>-full.bin
  ```

- `astronomical_watch-<version>.bin`: later updates from a phone, no computer needed: start the
  setup portal on the watch (Settings, Wi-Fi setup) and follow its "Software update" page.

Releases after v0.0.13 also carry `astronomical_watch_landscape-…`, the same two files with the picture turned by
90°, for a watch worn lengthwise along the arm in a case of its own. If in doubt, take the ones above.

## Hardware

Waveshare ESP32-S3-Touch-AMOLED-2.06 (ESP32-S3, 410 × 502 AMOLED, AXP2101, PCF85063, QMI8658).
Details: [docs/hardware.md](docs/hardware.md).

## Build

ESP-IDF v6.1, C++17, LVGL. Release build: [CLAUDE.md](CLAUDE.md); battery test builds: [docs/power.md](docs/power.md).

```bash
source ~/.espressif/v6.1/esp-idf/export.sh
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
sh tests/run_host_tests.sh    # astronomy tests on the computer (g++), against Skyfield and JPL DE421
```

## License

MIT, see [LICENSE](LICENSE). Dependencies (ESP-IDF, the Waveshare BSP, LVGL) keep their own
licenses. The setup page's city list comes from [GeoNames](https://www.geonames.org/) (CC BY 4.0);
`main/dns_server.*` is ESP-IDF example code (CC0); `main/LandMask.h`, `main/EarthMap.c` and `main/Coasts.c` are made from
[Natural Earth](https://www.naturalearthdata.com/) land (public domain); the Messier table
(`main/Messier.cpp`) comes from NASA HEASARC's catalogues and the magnetic model
(`main/Magnetic.cpp`) is NOAA's World Magnetic Model WMM2025 (both public domain). The watch font is
[JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) (SIL Open Font License 1.1,
`tools/fonts/OFL.txt`); the dial's Arabic numerals, zodiac signs and animals come from
[Noto](https://github.com/notofonts) Sans Arabic, Sans Symbols and Sans CJK (the same license, `tools/fonts/OFL-Noto.txt`), and
its constellations from the Yale Bright Star Catalogue (public domain).
