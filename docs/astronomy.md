# Astronomy, Calendars, Time and Alarms

## Astronomy code and its tests

Astronomy code is independent of UI and ESP-IDF so it can be tested on the host (`main/Astronomy.*`,
`main/Hijri.*`, `main/Sky.*`, `main/Corners.*`, `main/Planets.*`; `sh tests/run_host_tests.sh`). Its reference
values come from Skyfield with the JPL DE421 ephemeris (`tools/make_astronomy_reference.py`,
`tools/make_planet_reference.py`, `tools/make_planet_risings.py`); the Diyanet Hijri method is checked against
Diyanet's published month starts (`tests/diyanet_month_starts.csv`). Change the code only with the tests
passing; a new tolerance or known difference needs a reason in the test.

## Hijri months

Hijri months start by local crescent visibility (Odeh's criterion at the watch's location) or by Diyanet's
1978 Istanbul rule (anywhere on land), chosen in the portal.

The Hijri day begins at sunset (the default, the owner's choice of 2026-12-26) or at midnight (`Settings::HijriSunset`). `FaceTable::hijri` gives the date
now to both faces, the Moon part, the Hijri calendar with its Ramadan count and the calendar page: from sunset until midnight tomorrow's date,
which is computed with the day from a 28th on (by the local crescent a month can have 28 or 31 days at some southern and high latitudes). Without a location, or on a day whose sunset is not between noon and
midnight, the day begins at midnight. The civil date, the weekday and its planet, alarms, day counters, the cycle page and the religious days (which Diyanet
dates by the civil evening) do not move.

## Other calendars

`main/Calendars.*`, plain C++ with `tests/CalendarsTest.cpp`; sources in `docs/sources.md`.

- Rumi: the Julian date, the year 584 less, changing on 1 March (14 March). Iran: the 33-year cycle, tested against the computed equinox before or after noon
  in Tehran from 2019 to 2060. Hebrew: the arithmetic calendar, its day always from sunset. Indian (Saka), Ethiopian, Julian day (from noon UTC).
- Chinese: the generated table `main/ChineseMonths.c` (`tools/make_chinese_months.py`, 2019 to 2060); outside it "--". A table and not a computation on the
  watch: seconds of work, and wrong when a new moon falls near midnight in Beijing.
- Animals: the Rat is 0; the old Turkic year begins on 22 December, the new one on 21 March; the double hour of the Rat is 23 to 1.
- Planetary hours: `Corners::planetHour`, also behind the face's text; a night belongs to the day before it.
- Folk calendar: fixed days and periods; names and dates vary from place to place, the help says so.

## Time zones and RTC rate

Time zones (`main/Zones.*`, `main/WorldClock.*`): the portal's browser computes each zone's offset now and its
next two changes from the IANA name (city list from GeoNames), so the watch follows daylight saving time for a
year without a zone database; the own zone's numbers are settings (the always-on wakes keep a copy in RTC
memory). Each portal save that sets the clock also corrects the PCF85063's rate (Offset register,
`Settings::RtcOffset`) from its error since the last set, when at least two days have passed.

## Tide

Tide (`main/Tide.*`, host-tested; design `docs/superpowers/specs/2026-11-23-tide-design.md`): an approximation
from the Moon alone, as Casio's tide graph: high water at the Moon's upper and lower transits plus the place's
lunitidal interval (`Settings::TideInterval`, minutes, -1 off, set in the portal's location box), the level a
cosine of half the time between two upper transits; the transits from yesterday to the day after tomorrow come
with `Sky::Day` and are copied into `FaceTable` (`FaceTable::tide()` for the gauge, the icon and the always-on
face, whose new day computes them again in `FaceTable::follow`); the model reaches a lunar day beyond the
known transits, so that no morning is without a tide. The Info part (`SkyPages::showTide`) draws the local
day's curve, today's high and low waters, the state, the Moon's strength and the interval. Its help is worded
for users anywhere: the gauge tells when the water is high or low, not how high; nearly closed seas have a
tide of centimetres.

The tide from the internet can take its place (`Settings::TideSource`; `docs/internet.md`, The tide): `FaceTable::tide()`
gets both and falls back to the rule above where the other has nothing for the moment.

## Searches

Rises, sets and twilights lie on a grid of 10 minutes, then to the second. `Astronomy::stepsOnSide` tells how many steps a body cannot reach
the altitude in (the sky turns by 15 degrees an hour), and those are passed over; between two samples the straight line points to the second
instead of halving. Both only save work: `tests/AstronomyTest.cpp` compares them with the plain search and allows no difference. One event is asked
for by `Astronomy::sunCrossings`, not `sunDay`. The angle arithmetic is in `main/Angles.h`, the day number of a time is `Dates::dayOf`; do not write them again in a file.

## Prayer times

Prayer times (`Sky::prayerTimes`): Diyanet's method, the Sun's values taken once a day like Diyanet; checked
against its published 2026 tables (`tests/PrayerTest.cpp`, all within a minute). The prayer part shows the
current or next kerahat interval (`Sky::kerahat`, Diyanet's fetva on its table's times: sunrise to +45 min,
dhuhr -10 min, maghrib -45 min; after maghrib tomorrow's morning as today's a day later). Research notes on
this and other topics live in `research/` (excluded from git).

## Alarms

Alarms are stored as definitions (clock time, or sun/moon event plus offset; repeat) in NVS, never as a
computed time. The next occurrence is computed from the definition, location and UTC offset, and again after
each firing and after any change to them. An event that does not occur on a day (no moonrise, no astronomical
dusk at high latitude) moves to the next day it occurs (searched 60 days ahead). `main/Alarms.*` (host-tested)
holds these rules: at most four alarms, a clock time or one of 17 sky events (the Sun's and the Moon's events
and the prayer times) with up to ±120 min, the weekdays it rings on (none: once, then it switches itself off),
a due time rung up to 10 min late and skipped later. They are defined in the portal (`main/AlarmStore.*`) and
switched on the clock page's last part, Alarms. There is no vibration motor on the board: `main/Ringer.*`
plays a marimba phrase of 880 to 1568 Hz (`main/Melody.*`, host-tested; the speaker's loudest region is about 800 to
1600 Hz, docs/hardware.md, "Speaker and alarm sound"), from -18 dB to
at most -12 dB (the meter: -6 dB drew 0.17 A, full scale browned the board out), through `main/Sound.*`, for
at most 60 s; a tap, PWR or BOOT stops it. Design: `docs/superpowers/specs/2026-11-19-alarms-design.md`.
