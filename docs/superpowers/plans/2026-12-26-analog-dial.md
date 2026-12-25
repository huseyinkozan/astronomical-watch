# Analog Dial Options Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Each face page composes its analog dial from hands, ring, marks, numerals, zodiac figures and colours, the
same on the active and the always-on face.

**Architecture:** `FaceConfig::Page` holds the settings. `AnalogClock::draw()` turns a page, a radius and a time into
parts and hands each part to a callback, so no list is kept in RAM. `FacePage` draws the parts with LVGL, `AlwaysOn`
adds them to its sprites and shapes.

**Tech Stack:** ESP-IDF v6.1, C++17, LVGL 9; g++ host tests; Python (Pillow) and `lv_font_conv` generators.

**Spec:** `docs/superpowers/specs/2026-12-26-analog-dial-design.md`; geometry to copy from: `mock.py` beside its mock-ups
(called "the mock-up" below).

## Global Constraints

- No conversion of saved pages: the new blob size loads the defaults.
- Backgrounds: active face only, always tiled, lit where screen x and y are both even; never grey or light grey.
- No seconds hand with a disc, no Mercedes or snowflake hands, no outlined tips.
- Half arcs draws no numerals, zodiac signs or constellations.
- `AnalogClock` and `FaceConfig` stay plain C++. No new heap use, no large arrays on a task's stack.
- User-visible texts in English and Turkish. Code style of `CLAUDE.md`. Never edit `managed_components/`.
- Every task ends with `sh tests/run_host_tests.sh` (exit 0), `idf.py build` without warnings, and a commit. No push.

## Review Focus

1. **Everything on at once** (Full arcs, planets, Milky Way, railway ring, framed numerals): nothing may be dropped
   from the always-on lists. Task 6 logs a full list and tries this page.
2. **No valid time:** ring, marks and numerals stay, no hands, "--:--". Tests in Task 3.
3. **Numbers out of range** from the portal or NVS, such as colour 0 for a hand (it would be invisible): they become
   the part's default. Tests in Task 2.
4. **Eight pages saved at once in the portal:** the longer form must fit the buffer. Test in Task 8.
5. **A background while the page moves** (swipe, partial redraw): the tiles must not jump or leave stripes. Tasks 1
   and 7.

---

### Task 1: Trial on the board (throwaway)

**Files:** `main/FacePage.cpp` (not committed); result in the spec's Checks section.

**Interfaces:** Produces two decisions: how polygons are filled in LVGL (Task 5) and how tiles are drawn (Task 7).

- [ ] **Step 1:** Read the owner's pages from the watch with the development command `M` and keep the text in the
  session's scratchpad and in the assistant's memory, so that they can be entered again after Task 2.
- [ ] **Step 2:** In `onDrawAnalog`, draw the leaf minute hand of the mock-up as a fan of `lv_draw_triangle` from its
  first point. Flash the dev build and take a screenshot at three angles.
  Expected: no dark seams. If there are seams: a 1 px line in the same colour over each inner edge; look again.
- [ ] **Step 3:** Draw a blue page background: on each even row inside the outline one `lv_draw_line` with
  `dash_width = 1`, `dash_gap = 1`, starting at an even x. Only rows inside the layer's clip.
  Expected in the screenshot: lit pixels at even x and even y only, also after the seconds hand has redrawn a part.
  If the phase moves with the clip: a 2 x 2 tiled background image instead (`bg_image_tiled`), for the dial cut into
  rows of the circle's width.
- [ ] **Step 4:** Swipe between pages with and without the background and compare the frame time in the log.
- [ ] **Step 5:** The owner looks at the tiles in the dark for shimmer (`notify-send`, then wait).
- [ ] **Step 6:** Write the results into the spec, `git checkout main/FacePage.cpp`, commit the spec. If the tiles
  shimmer or swiping is clearly slower, stop and ask the owner.

### Task 2: Page settings

**Files:** Modify `main/FaceConfig.h`, `main/FaceConfig.cpp`, `main/main.cpp` (command `H`), `main/FacePage.cpp`,
`main/AlwaysOn.cpp`, `main/Portal.cpp`, `tools/portal_preview.py`. Test: `tests/FaceConfigTest.cpp`.

**Interfaces:** Produces, in `FaceConfig`:

```cpp
enum Hands : uint8_t { Baton, Sword, Dauphine, Leaf, Pencil, ArrowBaton, HandsCount };
enum Ring : uint8_t { NoRing, TickRing, DotRing, RailwayRing, FullRing, DoubleRing, RingCount };
enum Marks : uint8_t { NoMarks, ThickShort, ThickLong, ThinShort, ThinLong, DotMarks, RoundMarks, DiamondMarks,
                       TriangleMarks, ZodiacSigns, ConstellationMarks, MarksCount };
enum Numerals : uint8_t { NoNumerals, LatinNumerals, ArabicNumerals, RomanNumerals, NumeralsCount };
enum Positions : uint8_t { AllHours, Quarters, TwelveOnly, PositionsCount };
enum Palette : uint8_t { NoColour, White, LightGrey, Grey, Amber, Yellow, Orange, Red, Pink, Magenta, Purple, Blue,
                         LightBlue, Cyan, Green, Lime, PaletteCount };
enum ColourPart { RingColour, MarkColour, NumeralColour, HourColour, MinuteColour, SecondColour, PageBackground,
                  DialBackground, ColourPartCount };
static const uint8_t OneHandFlag = 0x08;
static const uint8_t ZodiacWheelFlag = 0x10;
static uint32_t rgb( int palette );             // 0xRRGGBB, 0 when out of range
static bool moonOrbitScale( const Page &page );  // the Moon's orbit as the hour and minute scale
```

`Page`: `analog` becomes `hands`; after `alwaysOn` come `ring, marks, numerals, positions, colours[ColourPartCount]`.
`encode()` writes 34 numbers in the struct's order, so numbers 0 to 21 keep their places.

- [ ] **Step 1: Write the failing tests**

```cpp
check( "defaults: dial", analog.hands == FaceConfig::Baton && analog.marks == FaceConfig::ThickShort && analog.ring == FaceConfig::NoRing );
const uint8_t colours[8] = { FaceConfig::Grey, FaceConfig::LightGrey, FaceConfig::White, FaceConfig::White, FaceConfig::White, FaceConfig::Amber, 0, 0 };
check( "defaults: colours", memcmp( analog.colours, colours, 8 ) == 0 );
// clamp(): hands, ring, marks, numerals, positions = 200 each become 0 (their first value).
// clamp(): colours[HourColour] = 0 becomes White, colours[SecondColour] = 200 becomes Amber.
// clamp(): colours[PageBackground] = Grey or LightGrey becomes 0; Blue stays.
// valid(): false for each of those before clamp().
// encode() then decode() gives the same pages, with every new field set to its largest value.
// decode() of a page with 22 numbers: false, `pages` unchanged.
// moonOrbitScale(): true for Full arcs, analog, no ring, marks or numerals; false when any one of the three is set,
// with a digital clock, and on Large.
```

- [ ] **Step 2:** `sh tests/run_host_tests.sh`. Expected: compile error, `hands` is not a member.
- [ ] **Step 3: Implement.** Each default page's text ends with `,0,1,0,0,3,2,1,1,1,4,0,0`; the preview's fake watch gets
  the same text (the test compares them). `rgb()` starts from the mock-up's colours; grey is 0x707070, today's minor
  marks. Both faces pass `FaceConfig::ClassicHands` to `segments()` for now.
- [ ] **Step 4:** Portal buffers: `s_faces` for 34 numbers a page, `s_buffer` 4096 to 5120.
- [ ] **Step 5:** Command `H <page> <number> <value>`: sets one of the 34 numbers (through `encode` and `decode`), shows
  the page, saves nothing. Update the comment above `pollHostCommands`.
- [ ] **Step 6:** Host tests and build pass. Commit "Face pages: settings of the analog dial".

### Task 3: The dial's geometry

**Files:** Modify `main/AnalogClock.h`, `main/AnalogClock.cpp`. Test: `tests/AnalogClockTest.cpp`,
`tests/run_host_tests.sh` (add `main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp`).

**Interfaces:** Consumes Task 2. Produces, in `AnalogClock` (`segments()` stays until Task 6):

```cpp
enum Kind : uint8_t { Line, Disc, Circle, Polygon, Numeral, Sign, Figure };
static const int MaxPoints = 40;
// Around the clock's centre, y downwards, in pixels.
struct Part
{
    Kind kind;
    uint8_t colour;      // FaceConfig::ColourPart
    uint8_t width;       // Line, Circle; Polygon: 0 filled, else the outline's
    uint8_t value;       // Numeral: the hour 1 to 12; Sign, Figure: 0 Aries to 11 Pisces
    bool round;          // Line: round ends (hands)
    bool framed;         // Numeral: the small size
    int16_t x0, y0;      // Line: start; else the centre
    int16_t x1, y1;      // Line: end
    int16_t radius;      // Disc, Circle; Figure: half its box
    int16_t pointCount;  // Polygon
    int16_t points[MaxPoints][2];
};
typedef void ( *DrawPart )( void *context, const Part &part );
// Ring, marks, numerals, then with a valid time the hands and the centre. Filled polygons are convex.
static void draw( const FaceConfig::Page &page, int radius, bool timeValid, int hour, int minute, int second,
                  bool secondsHand, DrawPart drawPart, void *context );
```

Geometry (R the radius, from the mock-up):

| Part | Values |
|---|---|
| Ticks, dots, railway | 0.94 to 1 R width 1; discs radius 1 at 0.97 R; circles at R and 0.93 R with 60 ticks between |
| Full, double ring | width 2 at R; also width 1 at 0.95 R |
| Thick short, thick long | width 5, from 0.88 R, 0.80 R |
| Thin short, thin long | width 2, from 0.88 R, 0.80 R; beside numerals every line mark starts at 0.88 R |
| Dot, round | disc radius 4 at 0.93 R; radius 6 at 0.92 R |
| Diamond, triangle | the mock-up's `draw_mark` |
| Numerals | centre 0.74 R; frame: circle radius 20, or diamond with half diagonal 25, width 2 |
| Signs, figures | centre 0.80 R; centre 0.74 R with half box max( 18, 0.157 R ) |
| Hands | hour 0.55 R width 8, minute 0.85 R width 5, one hand 0.92 R width 6; bodies and arrow as the mock-up's `hand` |
| Sword (the owner, 2026-12-25: not the mock-up's) | half width 0.5 w at the centre, widening to 1.3 w at 0.72 of the length, then to a point |
| Seconds hand | width 2, from -0.15 R to 0.9 R, as today |
| Centre | disc radius 6 white (hour hand's colour); radius 3 in the seconds hand's colour under a seconds hand |

Baton is a round `Line`; ArrowBaton a `Line` and a triangle; the others one polygon each.

- [ ] **Step 1: Write the failing tests.** A callback collects the parts into a `std::vector`. R = 140 unless named.

```cpp
// Baton: hour hand's end at 3:00 is ( 77, 0 ), at 18:00 ( 0, 77 ); minute hand's end at 21:45 is ( -119, 0 ).
// Sword, Dauphine, Leaf, Pencil: one Polygon per hand, convex, 3 to MaxPoints points, farthest point 77 / 119 away.
// OneHandFlag: one hand, at 19:19 at angle ( 7 + 19 / 60 ) / 12 of a turn, 129 long; no minute hand.
// Seconds hand only when asked; its parts have SecondColour and none is a Disc beyond the centre.
// timeValid false: no part with HourColour, MinuteColour or SecondColour.
// TickRing + ThickShort, AllHours: 48 ticks + 12 marks. With Quarters: 56 ticks + 4 marks. With NoMarks: 60 ticks.
// TickRing + DiamondMarks + LatinNumerals (framed): 60 ticks, 12 outlined polygons, 12 framed numerals.
// DiamondMarks without numerals: 12 filled polygons, no frame. RoundMarks + ArabicNumerals: 12 Circles of radius 20.
// TwelveOnly: one mark and one numeral, value 12, at ( 0, -104 ).
// ZodiacSigns + LatinNumerals + TwelveOnly: 12 signs, no numerals. Aries: clockwise at 1 o'clock ( value 0, x > 0, y < 0 );
// with ZodiacWheelFlag at 9 o'clock ( x < 0, y == 0 ) and Taurus below it ( y > 0 ).
// HalfArcs: no Numeral, Sign or Figure for any setting.
// All combinations of ring, marks, numerals, positions, hands and flags at R 70, 100, 140 and 189: every coordinate
// within R + 8 of the centre.
```

- [ ] **Step 2:** Run. Expected: compile error, no `draw`.
- [ ] **Step 3:** Implement `draw()`: one static function per layer. A tick or dot is left out only where a mark
  without a frame stands on the outer band.
- [ ] **Step 4:** Host tests and build pass. Commit "Analog clock: the dial's parts from the page's settings".

### Task 4: Glyphs and figures

**Files:** Create `tools/make_constellations.py`, `main/Constellations.h`, `main/Constellations.c`,
`main/fonts/dial_26.c`, `main/fonts/dial_22.c`, `tools/fonts/NotoSansArabic-Regular.ttf`,
`tools/fonts/NotoSansSymbols-Regular.ttf`, their OFL text. Modify `tools/make_fonts.sh`, `tools/make_aod_glyphs.py`,
`main/AodGlyphs.h`, `main/AodGlyphs.c`, `main/Fonts.h`, `main/CMakeLists.txt`. Test: `tests/AnalogClockTest.cpp`.

**Interfaces:** Produces:

```c
// Constellations.h: x to the right, y down, -100 to 100 of half the box; radius of the star's dot in pixels.
typedef struct { int8_t x; int8_t y; uint8_t radius; } ConstellationStar;
typedef struct { uint8_t starCount; uint8_t lineCount; const ConstellationStar *stars; const uint8_t ( *lines )[2]; } Constellation;
extern const Constellation constellations[12];  // Aries to Pisces
// AodGlyphs.h: a whole numeral is one bitmap.
extern const AodGlyph aodNumerals[3][2][12];  // Latin, Arabic, Roman; normal, framed; 1 to 12
extern const AodGlyph aodSigns[12];
```

LVGL fonts: `dial_26` (Arabic digits U+0660 to 0669 and U+2648 to 2653), `dial_22` (0-9, I, V, X, Arabic digits). Latin
and Roman at 26 px use `jetbrains_mono_26`.

- [ ] **Step 1: Failing test:** each of the 12 constellations has 2 to 20 stars, 1 to 20 lines, line ends below
  `starCount`, radius 1 to 3, and a star at +-100 on one axis.
- [ ] **Step 2:** Run. Expected: `Constellations.h` not found.
- [ ] **Step 3:** Move the stick figures and the projection of the mock-up into the generator; it takes the path of
  `bsc5.dat` as its argument, names source and licence in the output. `mock.py` stays as it is.
- [ ] **Step 4:** Extend the two glyph generators; Roman numerals of three or more letters are 22 px in both sizes.
  Run them. Expected: `git diff` shows only additions in `AodGlyphs.c`'s tables, the existing fonts unchanged.
- [ ] **Step 5:** Host tests and build pass; note the image size. Commit "Glyphs and constellations for the dial".

### Task 5: Active face

**Files:** Modify `main/FacePage.cpp`, `main/FacePage.h`.

**Interfaces:** Consumes Tasks 1 to 4.

- [ ] **Step 1:** `onDrawAnalog` calls `AnalogClock::draw` with a static function that draws one part in
  `FaceConfig::rgb( page.colours[part.colour] )`. Skip parts outside the layer's clip (`inClip`). Figure lines are the
  mark colour at half strength. The centre disc and texts as in the tables above.
- [ ] **Step 2:** `onDrawArcs`: with `moonOrbitScale()` the Moon's orbit is 60 dots at `i * 6 - 90` degrees, radius 3 at
  the hours and 1 at the minutes, `s_moonLit` from rise to set and `s_moonDim` elsewhere (all lit or all dim when there
  is no rise or set, as today). Rise and set marks and the Moon's 25 px picture stay.
- [ ] **Step 3:** Flash the dev build. With `H` and `tools/screenshot.py` take each hands, ring, marks and numerals value
  once, the zodiac in both orders, Full arcs with planets, and `Z` (no time); compare with the mock-ups.
  Expected: the same picture, nothing cut at the edges.
- [ ] **Step 4:** Swipe through all pages for a minute. Expected: no reset, frame time as before the task.
- [ ] **Step 5:** Commit "Active face: the composed analog dial", with what was verified.

### Task 6: Always-on face

**Files:** Modify `main/AlwaysOn.h`, `main/AlwaysOn.cpp`, `main/AnalogClock.*` and `main/FaceConfig.h` (remove `segments`,
`Segment`, `Role`, `AnalogStyle`), `tests/AnalogClockTest.cpp`.

**Interfaces:** Produces `PolygonShape` (x0, y0 the centre, x1 the first point, y1 the count, `width` 0 filled, else the
outline's), `FigureShape` (x0, y0 the centre, `radius` half the box, `width` the constellation), `Colour::Magenta`,
`Face::points[MaxPoints][2]` (int16_t). `MaxPoints` 128, `MaxSprites` 112, `MaxShapes` 480.

- [ ] **Step 1:** `addAnalog` turns each part into sprites and shapes. Palette to idle colours: light grey and pink to
  White, grey to Grey, amber, orange and yellow to Yellow, purple and magenta to Magenta, light blue to Cyan, lime to
  Green. A Grey shape is drawn on every second pixel (`( x + y ) & 1`), as Grey glyphs already are.
- [ ] **Step 2:** `drawShape`: polygons by scan lines at pixel centres, only the band's rows; outlines and figures as
  lines. The line drawing moves into a function of its own that all three use.
- [ ] **Step 3:** `addArcs`: the Moon's scale as in Task 5: hours a disc of radius 3 (every second pixel below the
  horizon), minutes a dot; the 14 px around the Moon stay free.
- [ ] **Step 4:** `layout` logs a warning when a list is full. Remove the old `segments` code and its tests.
- [ ] **Step 5:** Flash; captures (`A <page>`) of the same pages as in Task 5 and of the page of Review Focus 1.
  Expected: the active face's picture in idle colours, no warning.
- [ ] **Step 6:** Compare the time of a minute wake in the log before and after, with the fullest page. Expected: less
  than 5 ms more; else find the cause.
- [ ] **Step 7:** Commit "Always-on face: the composed analog dial".

### Task 7: Backgrounds

**Files:** Modify `main/FacePage.cpp`, `main/FacePage.h`.

- [ ] **Step 1:** Draw the tiles as Task 1 decided, in `m_root`'s draw event: the page inside a rounded rectangle 14 px
  from the screen's edges with corner radius 108 (inside the corner gauges); the dial, for an analog clock, a disc of
  R + 8, black first.
- [ ] **Step 2:** The two Moon canvases get transparent corners: `LV_COLOR_FORMAT_RGB565A8`, the alpha from the samples
  inside the disc.
- [ ] **Step 3:** Flash; screenshots of: page blue, dial green, both, a digital page with a background, none.
  Expected: as `colours.png`; without backgrounds the same pixels as in Task 5; red night mode all red.
- [ ] **Step 4:** Swipe up, down and sideways, and let the seconds hand run for a minute. Expected: tiles stay on even
  pixels, no stripes left.
- [ ] **Step 5:** Commit "Face pages: tiled backgrounds".

### Task 8: Portal

**Files:** Modify `main/portal/index.html`, `tools/portal_preview.py` when it checks the number count.

| Number | Label | Choices |
|---|---|---|
| 3 | Hands / Akrep ve yelkovan | Baton / Çubuk, Sword / Kılıç, Dauphine / Dauphine, Leaf / Yaprak, Pencil / Kalem, Baton with arrow / Oklu çubuk |
| 22 | Outer ring / Dış halka | None / Yok, Ticks / Çizgi, Dots / Nokta, Railway / Demiryolu, Full ring / Tam halka, Double ring / Çift halka |
| 23 | Hour marks / Saat işaretleri | None / Yok, Thick short / Kalın kısa, Thick long / Kalın uzun, Thin short / İnce kısa, Thin long / İnce uzun, Dot / Nokta, Round / Yuvarlak, Diamond / Baklava, Triangle / Üçgen, Zodiac signs / Burç simgeleri, Constellations / Takımyıldızlar |
| 24 | Numerals / Rakamlar | None / Yok, Latin / Latin, Arabic / Arap, Roman / Roma |
| 25 | Positions / Konumlar | All 12 / 12 saat, 12-3-6-9, 12 only / Yalnız 12 |
| 26-31 | Colours / Renkler | Ring / Halka, Marks / İşaretler, Numerals / Rakamlar, Hour hand / Akrep, Minute hand / Yelkovan, Seconds hand / Saniye kolu |
| 32, 33 | Page background / Sayfa zemini, Dial background / Kadran zemini | None / Yok and the palette without the greys |
| flags | One hand / Tek ibre; Zodiac wheel order / Burç çarkı sırası | check boxes |

- [ ] **Step 1:** Add the controls. Shown only when they apply: the dial's with an analog clock; numerals and the two
  zodiac marks not on Half arcs; positions not with the zodiac marks; the zodiac order only with them; a colour only
  when its part is on. The page background always. A swatch in the palette's colour stands beside each colour select.
- [ ] **Step 2:** Changing the clock to analog turns the seconds hand on (today's rule for Classic).
- [ ] **Step 3:** `drawSketch`: the ring, the marks as short lines, numerals as text, the colours; hands as today.
- [ ] **Step 4:** Check in the preview (`tools/portal_preview.py`) in both languages at phone width.
- [ ] **Step 5:** On the watch: save eight pages with every number at its largest, reload. Expected: the same pages.
- [ ] **Step 6:** Commit "Portal: the analog dial's settings".

### Task 9: Documents, pictures, final check

- [ ] **Step 1:** `docs/face.md` (settings, rules, tiles, number order of a page), `docs/development.md` (command `H`, the
  constellation generator), `site/anatomy.js` (a row with `'v0.0.13'`), licences of the Noto fonts where JetBrains
  Mono's is named.
- [ ] **Step 2:** Published pictures with the `screenshots` skill; scene samples only.
- [ ] **Step 3:** Release build on the watch; enter the owner's pages again (Task 1, with the new numbers' defaults).
- [ ] **Step 4:** The owner tries it on the wrist and measures the current with a page background and without; the
  readings go into `docs/power.md`.
- [ ] **Step 5:** Update the assistant's memory, commit. Push only with the owner's approval.
