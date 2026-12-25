# Watch Face and Corner Gauges

## Face pages

The watch face is a list of face pages (`main/FaceConfig.*`, at most eight, kept in NVS by `main/FaceStore.*`,
composed in the portal; design: `docs/superpowers/specs/2026-11-18-face-templates-design.md`). A page is a
template (Large; Two lines: the hours above the minutes; Full arcs: the Sun's and the Moon's orbits around a small clock; Half arcs: their paths over
the horizon, a small clock below and the Milky Way band, turned by the galactic centre's azimuth,
`main/MilkyWay.*`; on both, an option shows the seven planets between the Sun's and the Moon's arcs,
`Planets::arcPlace`; the places of the bodies in `Corners::arcPlace`, each template's clock in
`FaceConfig::clockPlace`) with a clock (digital in JetBrains Mono or in seven segments of our own geometry,
`main/SevenSegment.*`; or analog in five styles, `main/AnalogClock.*`, the seconds hand only on the active
face) and eight slots in fixed places: four text lines (top edge, top, bottom, bottom edge) and the four inner
corners, filled from catalogues (the corners also icons: the Moon's phase, the weekday ring and the time icon:
the hourglass while a timer runs, else while an alarm is on the bell inside the ring of the next due alarm's
days, else the bell dim; `main/FaceText.*`; today's and tomorrow's events, the counters and cities in
`main/FaceTable.*`), each marked whether the always-on face shows it too. The texts include the emergency
card's blood type (else "Emergency" for a card without it), in red, also without a valid time; a tap opens the
card. The corners include the Wi-Fi icon (light blue while the setup portal runs, dim otherwise, none on the
always-on face; a tap opens the setup part), bottom right on the default pages (the owner's choice of
2026-11-22), and the tide's wave in a round window (`Tide::waveHeight`: a calm line at a fifth of the ring's
box at low water, the crest at the top at high water, blue under a lighter line, cut to a grey ring; the
always-on face the ring and the line in white; one per page as the other drawn icons; a tap opens the tide
part). A text longer than its slot (`FaceConfig::textWidth`) is cut to whole characters, a name before its
number.

### The wide layout

A page whose two inner text slots are both empty uses its wide layout (`FaceConfig::wide`, `clockPlace`; design
`docs/superpowers/specs/2026-12-25-face-fit-design.md`): the clock and the arcs grow into the free space, which
`main/FaceFit.*` computes from the page (host-tested): the largest circle or box that keeps 8 px from the corner items
and texts in use and 16 px from the panel's outline (8 px and the always-on face's burn-in shift, as the outline does
not move with the face). An empty corner leaves more room. Full arcs scale their orbits, the planets' ring, the
Milky Way band's ends and the dial by the same factor (1.20 with every corner and both edges in use), the digits
use the Wide set (JetBrains Mono Light 80, seven segments 79 px high: the largest inside the Moon's orbit in that
case); the dots and the sky moon keep their sizes, and the orbits keep their number of dots (a little farther
apart), so that the always-on face stays within its shapes (`AlwaysOn::MaxShapes`). The always-on face draws the same
places, with its own Wide glyphs (`AOD_SIZE_WIDE`). Half arcs scale their paths, the planets, the Milky Way's half disc and the horizon
(1.13 with every corner and both edges in use) and move the clock below the horizon: the Large digits (122 px) in the
middle of the places where they fit, or the largest analog dial that fits there (108 px in that case). The Large
template's analog dial takes the free circle (189 px); its digits keep their size, as "19:19" already takes the
width. The taps' ring and clock zone grow with them (`FaceTap`).

### Two lines

The Two lines template (`FaceConfig::TwoLines`) shows the hours above the minutes, without a colon, in 140 px digits
22 px apart (`FaceConfig::TwoLineGap`), centred where the Large clock is: the largest that keep the margins of the
wide layout with every slot in use (150 px would come within 8 px of the corners' items). JetBrains Mono Light 189 (a
label of two lines, the line space set so that the baselines are 162 px apart) and seven segments of 140 px, a pair
per line; the always-on face has its own glyphs (`AOD_SIZE_TWO_LINES`). An analog clock on it is the Large
template's. No arcs, Milky Way or planets.

## Taps, and the always-on face

`main/FacePage.*` draws a page in active mode. A short tap on it opens a part as the launcher does
(`main/FaceTap.*`, host-tested; not after a swipe or a long press): the Sun or the Moon on the arcs, a corner
icon, else the corner's gauge (an L along both edges), a text slot, the ring between the arcs (the planets'
sky), the clock (the world clock); each item opens its own part (the time icon the running countdown or
stopwatch, else the alarms), a hidden part the page's first one. The always-on face (`AlwaysOn`) draws the
page shown when active mode ended, from 1-bit bitmaps made on the host (`tools/make_aod_glyphs.py` →
`main/AodGlyphs.c`: both digit sets at each clock size and the watch font's characters at 26 px); the first
minute wake of a new local day computes the slots' events of today and tomorrow again and moves the Hijri date
on (`FaceTable::follow`). After a change, regenerate the file and compare both faces with
`tools/screenshot.py` ("F <page>", "A <page>").

## Corner gauges

The four screen corners are gauges on every page and on the always-on face, each showing an item chosen in the
portal, the same on every page (`FaceConfig::GaugeItem`, kept after the pages: the day or night, the battery,
the Moon's pass or phase, the next prayer time, sunrise, sunset, moonrise or moonset from the previous one,
the week, the month, the Hijri month, the year, a day counter (since it was saved, yearly, the last 30 or 100
days), the Sun's altitude, the hour, the minute or the second, which stays empty on the always-on face, the
tide (`Tide`: cyan rising, blue falling, empty without the interval), or the display timeout's time left,
which the always-on face turns into the time left until the power-off without motion, `Motion::offShareLeft`).
`main/Corners.*` computes them (host-tested rules), `main/CornerView.*` draws them on LVGL's top layer,
`AlwaysOn` with its own bitmaps. The defaults: top left the day (yellow, sunrise to sunset) or the night
(blue), top right the battery (green, orange above 10 %, red at the power-off limit; while charging, the part
above the value is white: in active mode it grows step by step to the full end and starts again, on the
always-on face it is drawn solid from the next minute wake), bottom left the Moon above the horizon (bluish
white, rise to set) or below it (dark grey, set to rise), bottom right the display timeout's time left (white,
orange at 40 % or less, red at 20 % or less; full at a touch, shrinking to the lower end, moved every 200 ms
and grown back in steps after a touch (half a second to full), `CornerView::setTimeoutLeft`; full while
something keeps the display on, the portal's own timeout while it runs; a tap opens the settings; on the
always-on face the time left until the power-off without motion, from each minute wake's motion state; the
owner's choice of 2026-11-22, as info pages ended unnoticed). The Moon's phase as a gauge lights a part that
grows from the lower end and shrinks towards the upper end.

Each is a quarter circle 3 px inside the visible edge, starting at its lower end, with a notch in the middle
as long as the gauge is wide. Active mode draws them 5 px wide with round ends in a channel of a dim tone of
their own colour. The always-on face draws them 2 px wide without the channel in idle-mode colours, with
notches at both ends too, outside the burn-in shift, and redraws a corner only when its gauge moved by a
pixel. In active mode the gauges are no LVGL objects (four arcs cost a quarter of each frame while swiping):
`CornerView` writes the ring's pixels into each rendered band, their colours computed from a table of the
ring's pixels in flash (`main/CornerTable.c`, made by `tools/make_corner_table.cpp`; the host tests fail when
it is stale), which the always-on face reads too. The Moon's phase icon is a corner item; the default pages
put it in the bottom-left corner, inside the Moon's gauge (the top-left corner stands for the Sun).
