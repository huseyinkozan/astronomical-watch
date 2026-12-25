# Analog dial options: design

Agreed in parts with the owner on 2026-12-25 and 26. Mock-ups: `2026-12-26-analog-dial/` (made by its `mock.py`).

## Intent

The analog clock has five fixed styles today. The owner wants to compose the dial freely: marks, numerals, outer
ring, hands and colours, also around the planets, so that each face page can have a look of its own and stay easy
to read at a glance.

## Goals

The five styles (`FaceConfig::AnalogStyle`) are replaced by independent settings of each page.

| Setting | Choices |
|---|---|
| Hands | baton, sword, dauphine, leaf, pencil, baton with a filled arrow |
| One hand | check box: only the hour hand, long, read on the ring |
| Seconds hand | check box, as today |
| Outer ring | none, 60 ticks, 60 dots, railway, full ring, double ring |
| Hour marks | none, thick short, thick long, thin short, thin long, dot, round, diamond, triangle, zodiac signs, constellations |
| Numerals | none, Latin, Arabic (١ to ١٢), Roman |
| Positions | all 12, 12-3-6-9, 12 only; for marks and numerals together |
| Zodiac order | Aries at 1 o'clock and clockwise, or the horoscope wheel: Aries at 9 o'clock and counter-clockwise |
| Colours | ring, marks, numerals, hour hand, minute hand, seconds hand, page background, dial background |

### Marks and numerals

- Numerals stand on the inner band (centre at 0.74 R), marks on the outer band. Line marks become shorter beside
  numerals.
- Round and diamond marks frame the numeral, large and as an outline, when numerals are on. Without numerals they
  are small and filled.
- Zodiac signs and constellations take the numerals' place, so numerals are not drawn with them. They always show
  all twelve: Positions does not apply.
- An hour without a mark gets the ring's tick or dot, so that the ring has no gaps.
- The numerals are 26 px, 22 px in a frame and for Roman numerals of three or more letters, on every dial size.

### Templates

- Every option works on Large, Two lines and Full arcs, also with the planets and the Milky Way
  (`orbits-marks.png`). Only the size follows the dial's radius (100 px and up).
- Half arcs has a dial of 70 px (108 at most): numerals, zodiac signs and constellations are not drawn there, and the
  portal does not offer them.

### The Moon's orbit as the scale

On Full arcs with an analog clock and no ring, marks or numerals, the Moon's orbit has a dot at every minute, larger
at the hours, bright above the horizon and dim below it (`orbits.png`). As soon as one of the three is on, the orbit
is drawn as today. There is no setting for it. The rise and set marks, the Sun's orbit and the planets do not
change. The Moon's picture keeps its 25 px, at which the phase is easy to read, and lies over the dots.

### Colours

- One palette index per part. White, light grey, grey, amber, yellow, orange, red, pink, magenta, purple, blue, light
  blue, cyan, green, lime; for a background also "none" (black).
- Defaults: marks light grey (a white mark under a hand looks like one long line), ring grey, numerals and hands
  white, seconds hand amber, no backgrounds.
- **Backgrounds are always tiled:** one pixel lit, one dark, in both directions, so a quarter of the pixels at full
  colour. A uniform dark tone may shimmer on this panel. Grey and light grey are not offered for backgrounds.
  Hands, marks, rings and numerals are solid: tiled thin lines would look broken.
- The page background applies to any clock type, the dial background to the analog clock (radius R + 8, black under
  its tiles).
- The always-on face has no backgrounds. It takes the nearest of its full colours (magenta is added); light grey
  becomes white and grey every second pixel. Night red works as today: everything red.

## Non-goals

- No conversion of saved pages: a new page size in NVS loads the default pages (the owner's decision). The owner sets
  the pages again in the portal.
- No separate setting for the hands' tips; no outlined arrows, triangles or circles.
- Other time faces (hourglass, sundial and others): a later design with drafts of its own.

## Anti-goals

- A seconds hand with a disc (the SBB/Mondaine station clock), Mercedes hands (Rolex) or snowflake hands (Tudor).
- A different picture on the always-on face than on the active face, apart from the seconds hand, the backgrounds
  and the reduced colours.
- More wake time in always-on that the meter can see.

## Constraints

- Internal RAM is tight: glyphs and figures stay in flash, no canvas for the dial, large arrays static and not on the
  LVGL task's stack.
- `AnalogClock` stays plain C++ with host tests.
- Always-on lists: `AlwaysOn::MaxSprites` 104 to 112 (a whole numeral is one bitmap), `MaxShapes` 440 to 480, 128
  polygon points: about 1.1 KB together. The portal's form buffer grows by 1 KB, its page text by 0.6 KB.
- Sources: JetBrains Mono, Noto Sans Arabic and Noto Sans Symbols (OFL); the constellations are our own stick figures
  from star positions of the Yale Bright Star Catalogue (public domain).
- Texts in English and Turkish.

## Approaches

1. **Computed shapes (chosen by the owner).** `AnalogClock` gives lines, discs, rings, polygons, glyphs and figures
   for any radius. Both faces draw the same parts, so they match. The always-on face needs a polygon fill.
2. **Ready pictures.** Less drawing code, but hands must be turned to any angle, and each dial size needs its own set.

## Parts

- **`FaceConfig`**: `Page::analog` becomes `hands`, `ring`, `marks`, `numerals`, `positions` and `colours[8]`; flags for
  One hand and the zodiac order. A page is 34 numbers in `encode()` (22 today). `valid()` and `clamp()` cover each.
- **`AnalogClock`**: the parts for a page's settings, a radius and a time, handed one by one to a callback (no list
  in RAM), each with its colour part (ring, mark, numeral, hand). One place holds the rules above.
- **Constellations**: a generated table in flash (points and lines, `tools/make_constellations.py`). The always-on
  face takes one shape per figure, not one per line, so its list does not grow.
- **`FacePage`**: draws the parts with LVGL. The two Moon pictures have black corners today and need transparent ones
  over a background.
- **`AlwaysOn`**: polygon and figure shapes, and the numerals and signs as glyphs (`tools/make_aod_glyphs.py`).
- **Portal**: a select per setting; those that do not apply to the page are hidden. Colours are selects with a swatch.
  The page sketch shows the choices roughly, not exactly.
- **Development command `H`**: sets any of the page's dial numbers, for screenshots without the portal.
- **Documents**: `docs/face.md`, the site's row, the published screenshots.

## Checks

- Host tests: hand polygons at 3:00, 18:00 and 21:45; mark and numeral places; each rule under Marks and numerals;
  every combination within the lists' limits, also Full arcs with the planets; encode and decode.
- On the board, before the rest is built on them (trial of 2026-12-25, development build):
  - Polygon hands in LVGL: a fan of `lv_draw_triangle` shows its seams. One rectangle per pixel row and a 1 px line
    along the edges is clean and smooth: used.
  - The tiled background: a dashed line (1 on, 1 off) on every second row. LVGL counts the dashes from the screen's
    left edge, so the tiles stay on the even pixels in every partial redraw. A full redraw takes 179 ms instead of
    146 ms on a page with it; nothing on the others. Shimmer: the owner sees none.
- Decided while building: no frames around Roman numerals, which are too wide for them (small marks on the ring instead);
  smaller frames and Roman numerals below a radius of 135 px, where they overlapped; the event log keeps 96 entries
  instead of 128, as the settings storage had no room left for the longer pages.
- Screenshots of the active and the always-on face side by side.
- By the owner: the current with a page background and without, with the meter.

## Left to the builder

Exact hand widths and mark sizes (start from `mock.py`), the palette's exact values, and the order of the tasks.
