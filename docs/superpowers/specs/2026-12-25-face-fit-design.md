# Faces that use the free space: design

Agreed with the owner on 2026-12-25.

## Intent

When a face page leaves its inner text slots empty, the clock and the sky drawn around it grow into the free
space, so that they are easier to read at a glance. This applies to every template: the arcs with the planets, the
half arcs, the Large analog clock, and a new template with the hours above the minutes. The owner wants the
system to be flexible: drawn parts follow the space computed from the page, they are not fixed sizes.

## Goals

- **The wide layout.** With both inner text slots (`TopInner`, `BottomInner`) empty, a page uses its wide layout.
  Otherwise it stays as it is today. The edge slots and the corners may be used in both layouts.
- **Drawn parts by computation.** The orbits, the planets' ring, the half arcs' paths, the Milky Way band and the
  analog dial take the largest scale that keeps a margin from:
  - the panel's visible outline;
  - the corner items in use;
  - the edge texts in use.
  An empty corner gives room as well.
- **Digital digits in two fixed sizes per template,** normal and wide. Each size is chosen to fit with all four
  corners in use. JetBrains Mono Light and seven segments are made in every size, for the active face (LVGL font,
  `SevenSegment` geometry) and for the always-on face (`main/AodGlyphs.c`).
- **A new template "Two lines"** (`FaceConfig::TwoLines`, after the existing templates; saved pages keep their
  numbers): HH above MM, digits about 150 px high, either digit style. It has the same eight slots. At 150 px the
  digits fit with all corners and all four text slots in use (mock-up 2026-12-25), so it has one size only.
- **Same picture everywhere.** The active face, the always-on face and the tap zones (`FaceTap`) use the same
  places.

## Non-goals

- The Large template's digital clock does not change: "19:19" at 122 px already takes nearly the whole width.
- No size setting in the portal: the layout follows the slots.
- Corner gauges, slot places and text sizes stay as they are.

## Anti-goals

- Anything drawn touching a text, a corner item or the panel's outline; a clock nearer than the margin to them.
- A different picture on the always-on face than on the active face.
- Heap use above today's: the wide layout draws the same objects, only larger.

## Constraints

- Panel 410 × 502; the visible area is a rounded rectangle whose corners are quarter circles of about 120 px
  radius. Edge text centre lines are at y 25 and 478 (26 px font); inner ones at y 60 and 442. Corner items are
  centred at (66, 70), (344, 70), (66, 432) and (344, 432), at most a 42 px ring (64 px box for the cycle icon).
- The geometry code stays plain C++ in `FaceConfig` (or a new small class), covered by host tests
  (`tests/FaceConfigTest.cpp`).
- Flash: the app is 1.9 MB of a 4 MB slot. The digit fonts take about 7 KB at 64 px and 21 KB at 110 px, roughly
  growing with the square of the size. All new sizes together are expected at 100–150 KB.
- LVGL's own printf has no floats; one drawn object per part; the always-on face draws through `Panel`, never LVGL.

## Approaches

1. **Fixed layouts per template:** a few hand-made layouts, chosen by which slots are empty. This is simple and
   checked by eye, but it is not flexible.
2. **Computed size for everything:** flexible, but digital digits would need any size, which neither the LVGL fonts
   nor the always-on bitmaps can give.
3. **A size choice in the portal:** simple, but not automatic, and a wrong choice overlaps texts.

**Chosen by the owner: 1 and 2 mixed.**
- Drawn parts are computed (approach 2).
- Digital digits use two pre-made sizes per template (approach 1), switched by the inner slots.

## Decided

- Condition: both inner text slots empty.
- Margin: 8 px from a corner item or a text; 16 px from the panel's outline (8 px plus the always-on face's
  burn-in shift of 8 px, as the outline does not move with the face).
- Digital sizes: 64 (normal) and a wide size for Full arcs (about 80, the largest that fits inside the computed
  Moon orbit with all corners in use). For Half arcs, the wide size reuses the Large template's 122 px set if it
  fits under the horizon, else a size in between. Two lines uses 150 px.
- Work order, each step built, tried on the watch, documented and committed on its own:
  1. Layout computation and its tests.
  2. Full arcs.
  3. Half arcs.
  4. Large analog.
  5. Two lines.

## Left to the builder

- **Where the computation lives:** probably `FaceConfig::clockPlace( const Page & )` returns the scale of the arcs,
  the clock's centre, the dial radius and the digit size, in place of today's per-template constants. The orbit and
  path radii in `FacePage.cpp`, `AlwaysOn.cpp` and `FaceTap.cpp` become today's values times that scale.
- **Which obstacles count:** the exact shapes of the obstacles (a circle per corner item, a box per text), and how
  the Half arcs' horizon and clock share the height.
- **The wide digit sizes:** the exact sizes, measured with `tools/fonts/JetBrainsMono-Light.ttf` as in
  `tools/make_aod_glyphs.py`, and added to `tools/make_fonts.sh`, `tools/make_aod_glyphs.py` and `main/Fonts.h`.
- **Two lines:** its tap zones (the clock opens the world clock, as on the others), and its always-on face.
- The portal's template list and sketch (`main/portal/index.html`, `drawSketch`), the help text, `docs/face.md`,
  the site's `since`, and the screenshots.
