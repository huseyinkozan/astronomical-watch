# Time faces: design

Agreed in parts with the owner on 2026-12-25. Mock-ups: `2026-12-25-time-faces/` (made by its `mock.py`).

## Intent

New ways to see the time beside the digital and the analog clock: old ones that fit an astronomical watch (sundial,
star clock, hourglass, other counts of the hours) and some of our own. Our own ones share an idea: time comes from
infinity and goes to infinity, and people cut it into parts (12 or 24, 60, 60). What is past is filled, now is amber,
what is to come is an outline, as on the cycle page.

## Second round (the owner, 2026-12-26, after wearing them)

Mock-ups: `round2-rest.png`, `round2-sun.png` (`mock2.py`). These take the place of what stands below:

- The comet is smooth and runs outside everything on the Spiral and the Tower.
- The tower's steps are tiled, as they shimmered.
- In every row of Division and Calendar the passed boxes grow lighter towards now.
- Hourglass: flames for the hours that have come (the present one larger, with a white heart), a dot for those to come.
- A ninth face, the Sun's day: the Sun's orbit alone as a 24-hour dial, highest at the top, day and night in proportion to the place, a
  digital clock in the middle.

## Third round (the owner, 2026-12-26)

- The comet at 200 ms a step was tried for the battery and stuttered: back to 100 ms.
- The analog dial gets hexadecimal hours (0 at the top, then 1 to 9, A, B) and the same with base 12's own digits for ten and
  eleven, ↊ and ↋ (Unicode 218A and 218B, Isaac Pitman's turned 2 and 3).
- The Sun's day: the digits can be switched off, as they hide that the Sun is the hand.
- Or the Earth in the middle (the upper row of `round3-earth.png`, `mock3.py`), seen from above the north pole with the wearer's
  meridian upwards, so that the Sun really goes round it clockwise and stands above the wearer at solar noon; the lit half faces
  the Sun. The whole world down to 60 S, not the lower row's northern half as a globe. The always-on land is green, not the
  mock-up's white, for the battery; sea and night are tiled against shimmer.
- Corner gauges of the watch itself: memory in use, processor load, the chip's temperature.
- Texts: the planet of the hour and the planet of the weekday, in the ancient order with the Sun and the Moon among them.

## Goals

Eight new clock types for a face page, chosen in the portal like the digital and the analog clock.

| Face | Hours | Minutes | Seconds (active face only) |
|---|---|---|---|
| Division (`division.png`, left) | a row of hours, now in the middle, fading to both sides | the hour's box opens into 60 | the minute's box opens into 60 |
| Calendar (`division.png`, right) | year (endless row), month, day, hour, each opening into the next | 60 boxes | 60 boxes |
| Hourglass (`hourglass.png`, 1 and 2) | 12 circles at the places of a clock's hours | the sand | none |
| Sand star (`hourglass.png`, 3 and 4) | 24 triangles in the six tips of a star | sand runs from the hexagon into the hour's triangle | none |
| Spiral (`turning.png`, left) | a box each, 12 a turn, fading into the past and the future | the hour's box fills | a comet round the digits |
| Tower (`turning.png`, right) | a spiral stair of 12 steps seen from above | 60 torches on the wall | a comet between stair and torches |
| 24-hour dial (`sky.png`, right) | one hand, noon at the top, a band for day and night | - | none |
| Sun and star clock (`sky.png`, 1 and 2) | a sundial while the Sun is up, a nocturnal at night | - | none |

### Rules of each

- **Division, Calendar:** the number of each row stands right above its box, over the opening lines. No other digits. The
  Calendar's day row has as many boxes as the month has days. Longer boxes every 5 minutes, 6 hours, 7 days, 3 months.
  Without the seconds (always-on, or switched off) the last row is not drawn.
- **Hourglass:** the glass turns every hour. The circle of an hour is filled once the hour has come: at 19:19 seven are
  filled, the seventh white. From 12:00 to 12:59 and 0:00 to 0:59 all twelve are. No marks on the glass: it shows the
  time roughly, the digits above it exactly.
- **Sand star:** the triangles fill from the bottom up, in each row the outer ones first, right before left, so that the
  lower half is full at noon. The hexagon starts each hour full and is empty at its end; the hour's triangle fills in the
  same measure. The levels follow the area, not the height. No marks.
- **Spiral:** an hour's box stands where a common clock has that hour. An upright line at the top parts two days, on the
  turn where that midnight lies: ahead of now from noon on, behind it before noon. The dates stand on both sides, today's
  bright. The digital time is in the middle.
- **Tower:** the steps passed are filled, the present one amber; higher steps are larger and lighter. The upright line at the
  top leads to the next floor (two a day). The torch of a minute burns once the minute has come, every fifth is larger. No
  number in the middle.
- **24-hour dial:** the outer ring is a choice of the page: none, ezani, Italian, or Japanese hours.
  - Ezani: 1 to 12 twice, 12 at sunset (`Sky::Now::ezaniSeconds`).
  - Italian: 1 to 24, 24 at sunset: 24 less the reading is the time left until sunset.
  - Japanese: six equal parts from sunrise to sunset and six from sunset to sunrise, named by twelve animals: Rabbit at sunrise,
    Horse at noon, Rooster at sunset, Rat at midnight.
- **Sun and star clock:** it changes at sunrise and sunset.
  - Sundial: the hour lines for the latitude (`Astrolabe::sundialAngle`), of 15 degrees at least, numbered in solar time; the shadow is amber.
  - Nocturnal: Polaris in the middle, the Big Dipper and Cassiopeia as they stand in the sky, a line through the
    pointers to a 24-hour ring that is turned so that it shows the watch's time.
  - South of the equator the sundial is the mirror image; the nocturnal shows the south pole with the Southern Cross.

### Shared rules

- The clock types work on the Large template. The round ones take the radius of its analog dial (`FaceConfig::clockPlace`,
  189 px at most), so they shrink when slots are in use.
- Slots: Division leaves out the two inner texts; Calendar the inner texts, the corners and the top edge; Spiral the inner
  top text. The portal does not offer them there.
- A new text item, "The dial's time", gives the time in the page's own count: solar, star, ezani, Italian or the Japanese hour's
  name. The digital time is the existing item.
- Colours: the page's eight colours, with a meaning per face (passed, to come, now, comet, digits). Choosing a face in the
  portal sets its defaults: light grey, grey, amber, white, white.
- The seconds follow the page's existing check box for the seconds hand.
- Without a valid time nothing is drawn but dashes for the digits (simpler than an empty face, decided while building). Without a location, or without a sunrise on that day, the
  24-hour dial has no band and no outer ring; the Sun and star clock without a location shows a short text that asks for it (a new text).
- A tap on the face opens the world clock, as on the other clocks.

### The analog dial (the owner, 2026-12-25, after wearing it)

- One kind of indicator at the hours, as on a real watch: a line, a shape, a numeral, a sign or a constellation. No numeral beside a
  mark and no frames.
- What is not used gives its room to the rest: numerals and hands reach out to the ring, or to the edge without one, and the numerals
  are larger on a large dial. The Large template's dial takes the free circle also when only some slots are empty.

## Non-goals

- The astrolabe as a face (the observing page has it); perhaps later.
- The hexagram dial (the owner saw no link to time), balls for the tower's seconds (not readable as an angle), marks
  on the hourglass, bells.
- More than eight pages: the owner chooses which faces to keep on the watch.

## Anti-goals

- A face that cannot be read in one or two seconds without its digits being on the page or offered.
- More work at each minute wake in always-on than the fullest page of today.
- Large lit areas that cost current: sand is drawn as separate grains, not as a full area.

## Constraints

- Always-on: a step a minute, no seconds, eight colours, `AlwaysOn::MaxShapes` 496 and 96 polygon points.
- Internal RAM is tight: nothing stored per box or triangle; parts are computed while drawing.
- The page stays 34 numbers, so that saved pages stay valid: new clock types go to the end of `ClockType`, and the 24-hour
  dial's outer ring uses the byte of the former numerals setting.
- Texts in English and Turkish. The twelve Japanese characters need an OFL font (only these glyphs go into the firmware).

## Approaches

1. **Parts by callback, as the analog dial (taken).** A new plain C++ class `TimeFaces` computes each face and hands it part by
   part to the drawing code that both faces already have for `AnalogClock`. One geometry, host-tested, no list in RAM.
   It needs two or three more kinds of part.
2. **A drawing class per face with LVGL widgets.** Simple for one face, but the always-on face would need each a second time,
   and each widget costs heap.
3. **Ready pictures.** Little code, but a picture for each hour and minute does not fit and nothing could change its size or colour.

## Parts

- **`FaceConfig`**: the clock types, the outer ring's list, the slots each type leaves out, `valid()` and `clamp()`.
- **`TimeFaces`** (new): the eight faces from page, place, time and, for the last two, the sky's values. It uses
  `AnalogClock::Part`, with new kinds: a box, a piece of a ring (spiral boxes, steps) and sand (a polygon in grains).
- **`FacePage`, `AlwaysOn`**: draw the new kinds. The comet is an object of its own, so that a second redraws only its path.
- **`FaceText`**: the new text item. **Portal**: the types, their options, a rough sketch of each. **Command `H`**: as today.
- **Documents**: `docs/face.md`, the help page, the site, the published pictures.

## Order of the work

Each step ends with a working firmware, tried on the board: 1. Division and Calendar (with the base); 2. Hourglass and
Sand star; 3. Spiral and Tower with the comet; 4. 24-hour dial; 5. Sun and star clock.

## Checks

- Host tests: every minute of a day for each face: the right hour and minute parts filled, all inside the free circle or box,
  within the always-on limits; month lengths and leap years; the sand's area; noon, midnight and 12:59; both hemispheres; the
  nocturnal's line against the time; ezani, Italian and Japanese hours against the sunrise and sunset.
- On the board: pictures of both faces side by side; the grains for shimmer; the comet at one and at five steps a second, to
  choose between smooth and cheap; the time of a full redraw and of a minute wake.
- The current with the comet and with the sand, together with the postponed measurement of the page backgrounds.

## Left to the builder

- Mock-ups still to be shown to the owner before step 4 and 5: the Italian and Japanese rings, the southern sky.
- Until the measurement, the comet moves once a second unless the owner prefers the smooth one on the board.
- Exact sizes (start from `mock.py`), the shape kinds' names and limits.
