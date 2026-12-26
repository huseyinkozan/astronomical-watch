# Time Faces Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** One kind of hour indicator that uses the free room on the analog dial, and eight new clock types.

**Architecture:** `AnalogClock::Part` gets more kinds; the new `TimeFaces::draw` hands its parts to the same callback, so that
`FacePage` (LVGL) and `AlwaysOn` (shapes, sprites) draw every face from one geometry.

**Tech Stack:** C++17, ESP-IDF 6.1, LVGL 9, host tests with g++, the portal's plain JavaScript.

**Spec:** `docs/superpowers/specs/2026-12-25-time-faces-design.md`

## Global Constraints

- A page stays 34 numbers; the owner's saved pages stay valid. Unused `numerals` byte becomes `outerRing`.
- `AlwaysOn::MaxShapes` 496, `MaxPoints` 96, `MaxSprites` 112; no seconds and no astronomy beyond a few ms on a minute wake.
- Nothing stored per box; texts in English and Turkish; a clock type keeps its number (3 Division, 4 Calendar, 5 Hourglass,
  6 SandStar, 7 Spiral, 8 Tower, 9 DayDial, 10 SunStar).

## Review Focus

1. No valid time, or no location, on each new face: dashes and empty parts, no crash (Task 2, 6).
2. A day without sunrise or sunset (polar), and the southern hemisphere (Task 6).
3. 0:00, 12:00, 12:59, 23:59, 29 February, 31-day months (Tasks 2 to 5).
4. Slots in use around a round face: it shrinks and stays clear (Task 1).
5. A page saved before this change, and one with a new clock type opened in the portal and saved again (Tasks 1, 2).

### Task 1: One hour indicator, and room for the rest

**Files:** `main/AnalogClock.*`, `FaceConfig.*`, `FacePage.cpp`, `AlwaysOn.cpp`, `AodGlyphs.*`, `tools/make_aod_glyphs.py`,
`tools/make_fonts.sh`, `main/fonts/dial_36.c`, `portal/index.html`, tests.

**Produces:** `Marks` + `LatinMarks`, `ArabicMarks`, `RomanMarks`; `Page::outerRing`; `aodNumerals[3][3][12]` (22, 26, 36 px);
`Part::size` (0 to 2) instead of `small`.

- [ ] Tests: no marks beside numerals; every numeral's ink inside the ring (or the radius without one) by 1 to 8 px at every
  R 100 to 189 and clear of its neighbours by 2 px; without a ring the minute hand reaches 0.97 R; with ticks it ends at them.
- [ ] Frames and the separate numerals setting go. Marks end at the ring's inner side; numerals as far out as their ink allows; 36 px
  Latin and Arabic from R 135. Hour hand 0.62 of the minute hand.
- [ ] The Large template's dial always takes the free circle; the Moon-orbit scale's dial is 1.08 as large.
- [ ] Portal: one list "Hours". Board: pictures. Commit.

### Task 2: Division and Calendar, with the base

**Files:** create `main/TimeFaces.*`, `tests/TimeFacesTest.cpp`; modify the faces, `FaceConfig.*`, the portal, `CMakeLists.txt`.

**Produces:** `TimeFaces::Input { bool timeValid; int year, month, day, hour, minute, second; ... }`,
`TimeFaces::draw( page, place, input, drawPart, context )`; parts `Box`, `Sector`, `Text`;
`FaceConfig::isTimeFace( page )`, `FaceConfig::slotOffered( page, slot )`.

- [ ] Tests: filled, now and coming boxes for every minute of a day; month lengths; numbers above their box; opening lines clear of the
  numbers; limits; no time.
- [ ] Both faces draw the parts; the portal offers the types with a sketch. Board, commit.

### Task 3: Hourglass and Sand star

- [ ] Tests: sand area against the minute; 12 circles at 0:00 and 12:00, 7 at 19:19; the lower twelve triangles at noon.
- [ ] Part `Polygon` with `grains`. Board, commit.

### Task 4: Spiral and Tower, the comet

- [ ] Tests: an hour's angle; the midnight line before and after noon; day numbers over a month's end; torches for every minute.
- [ ] The comet as a tail of dots, moved five times a second, only its box redrawn. Board, commit.

### Task 5: 24-hour dial

- [ ] Tests: hand at 0, 6, 12, 18; ezani 12 and Italian 24 at sunset; Japanese Rabbit at sunrise, Horse in the middle of the day.
- [ ] The ring's list in the portal; the text item `DialTime`. Board, commit.

### Task 6: Sun and star clock

- [ ] Tests: the shadow at solar noon; the mirror in the south; the nocturnal's line reads the clock time for any date.
- [ ] Board, commit.

### Task 7: Documents, pictures, final review

- [ ] `docs/face.md`, the help page, site, README row; a gallery of analog dials and time faces on both faces in
  `docs/screenshots/<en|tr>/`, chosen as real watches look, not every combination.
- [ ] One fresh reviewer for the whole branch, one fix pass, release build on the watch.
