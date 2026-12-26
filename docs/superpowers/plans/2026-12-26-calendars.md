# Calendar page and Hijri day Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** the Hijri date changes at sunset (a setting), and an eighth launcher page shows other counts of the day, the year and the hours.

**Architecture:** `FaceTable` answers "which Hijri date is it now" for every user of it. `Calendars` (pure C++) turns a day number into the dates, the animals
and the folk calendar; `ChineseMonths` is a generated table. `CalendarPages` shows them like `PlanetPages`, fed from `Display::showSky`.

**Tech Stack:** C++17, LVGL, host tests with g++, Skyfield for the Chinese table and reference dates.

**Spec:** `docs/superpowers/specs/2026-12-26-calendars-design.md`; sources `docs/sources.md`. Executed natively in the session that wrote it.

## Global Constraints

- Days are local day numbers (since 1970-01-01), 0 Monday, months 1 to 12. No exceptions, no templates, index loops, no `%f` in LVGL's printf.
- A new text in English and Turkish; a row holds 23 characters of the 26 px font, name and value with a space between.
- Default of the Hijri day: sunset. Without a location, without a sunset, or with one after midnight: midnight.
- New `Page`, setting and screenshot numbers come last.

## Review Focus

- The evening of a 29th: the 30th or the 1st, on the active and on the always-on face.
- Midnight after a sunset change: neither the date nor the month gauge may jump back.
- A launcher order saved with seven pages (or the six of the default).
- 21 March, 22 December and the Chinese new year at their first and last minute of the old year; dates past the Chinese table.
- No location, and the polar day: rows that need the Sun show "--".

### Task 1: the Hijri day

**Files:** `main/Sky.*`, `main/FaceTable.*`, `main/FaceText.cpp`, `main/Corners.*`, `main/AlwaysOn.cpp`, `main/SkyPages.*`, `main/ClockPages.*`, `main/HolyDays.*`,
`main/Settings.*`, `main/Portal.cpp`, `main/portal/index.html`, `main/main.cpp`, `main/Display.cpp`; tests `FaceTextTest`, `CornersTest`, `HolyDaysTest`.

**Produces:** `Sky::Day::hijriNext`; `FaceTable::hijriNext`, `hijriFromSunset`, `bool FaceTable::hijri( int today, int64_t now, Hijri::Date &date, int &second ) const`
(`day` 0: unknown; `second`: seconds since the Hijri day began), `bool FaceTable::afterSunset( int today, int64_t now ) const`; `Corners::Context::hijriSecond`;
`HolyDays::next( int today, int hijriToday, ... )`; `Settings::HijriSunset`, field `hijriSunset`, 1 default.

- [ ] Tests: 21 June 2026 Istanbul 20:30 is 5 Muharram, 21:00 is 6, 22 June 00:10 is 6; with midnight chosen 21:00 is 5; a 29th in the evening takes `hijriNext`; two days on after
  `follow`; the gauge grows from 20:30 over 21:00 to 00:10. Ramadan count uses `hijriToday`, the kandils `today`.
- [ ] Code, tests pass, commit.

### Task 2: the dates

**Files:** create `main/Calendars.h/.cpp`, `tools/make_chinese_months.py`, `main/ChineseMonths.h/.c`, `tests/CalendarsTest.cpp`; `tests/run_host_tests.sh`.

**Produces:** `Calendars::Date { int year, month, day; bool leap; }`; static `rumi`, `persian`, `hebrew`, `indian`, `ethiopian` `( int day ) -> Date`; `bool chinese( int day, Date & )`
(year: the Gregorian year it began in); `int64_t julianDay( int64_t unixTime )`; `int oldTurkicAnimal( int day )`, `newTurkicAnimal( int day )`, `yearAnimal( int year )`
(0 Rat), `yearElement( int year )` (0 wood, 1 fire, 2 earth, 3 metal, 4 water), `doubleHour( int minuteOfDay )`.

- [ ] Tests: the scene's dates (31 Khordad 1405, 8 June 1442, 6 Tammuz 5786, month 5 day 7, 31 Jyaistha 1948, 14 Sene 2018, 2461213) and those of the spec; Persian years against
  the computed equinox 2020 to 2060; Hebrew year lengths 353 to 355 and 383 to 385 only; every calendar runs day by day without a gap over 40 years.
- [ ] Generator, table, code, tests pass, commit.

### Task 3: folk calendar, planetary hours

**Files:** `main/Calendars.*`, `main/Corners.*`, tests `CalendarsTest`, `CornersTest`.

**Produces:** `Calendars::FolkEntry { int item; int day; int length; int passed; }` (`passed` 0: to come), `int folk( int day, FolkEntry out[], int max )` (now running first, then the
next ones), `int halfYearDay( int day, bool &summer )`, `Date oldMonth( int day )`; `Corners::PlanetHour { int64_t start, end; bool day; int number; Planet planet; }`,
`bool planetHour( const Input &, int64_t time, int offsetSeconds, PlanetHour & )`, used by `planetOfHour`.

- [ ] Tests: 26 December 2026 is Kasim 49, 13 Karakis, zemheri 5 of 40; 20 February is Kasim 105; 21 June Hizir 47; hours step without gaps across sunset and sunrise.
- [ ] Code, tests pass, commit.

### Task 4: the page

**Files:** create `main/CalendarPages.h/.cpp`; `main/Display.*`, `main/Language.*`, `main/Settings.*`, `main/Portal.cpp`, `main/portal/index.html`, `main/portal/help.html`,
`tools/portal_preview.py`, `main/CMakeLists.txt`, `tests/PartOrderTest.cpp`.

**Produces:** `CalendarPages::{TodayPart, AnimalsPart, PlanetHoursPart, OldHoursPart, FolkPart}`, `build( lv_obj_t * )`, `forget()`, `stack()`, `show( const Moment & )`.

- [ ] Page, texts, launcher, portal lists, help; build; pictures of the five parts in both languages; heap with the page open and with the portal.
- [ ] Commit.

### Task 5: documents and the release build

- [ ] `docs/pages.md`, `docs/astronomy.md`, `docs/face.md`, `docs/sources.md` ("planned" and "to be read" gone), README, site, screenshots en and tr with privacy check; all host tests; release
  build flashed; a review of the whole branch; memory.
