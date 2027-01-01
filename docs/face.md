# Watch Face and Corner Gauges

## Face pages

The watch face is a list of face pages (`main/FaceConfig.*`, at most 64, see The number of pages, kept in NVS by `main/FaceStore.*`,
composed in the portal; design: `docs/superpowers/specs/2026-11-18-face-templates-design.md`). A page is a
template (Large; Two lines: the hours above the minutes; Full arcs: the Sun's and the Moon's orbits around a small clock; Half arcs: their paths over
the horizon, a small clock below and the Milky Way band, turned by the galactic centre's azimuth,
`main/MilkyWay.*`; on both, an option shows the seven planets between the Sun's and the Moon's arcs,
`Planets::arcPlace`; the places of the bodies in `Corners::arcPlace`, each template's clock in
`FaceConfig::clockPlace`) with a clock (digital in JetBrains Mono or in seven segments of our own geometry,
`main/SevenSegment.*`; or analog, composed of parts, see The analog dial; or one of fifteen time faces, on the Large template only) and eight slots in fixed places: four
text lines (top edge, top, bottom, bottom edge) and the four inner corners, filled from
catalogues (the corners also icons: the Moon's phase, the weekday ring and the time icon:
the hourglass while a timer runs, else while an alarm is on the bell inside the ring of the next due alarm's
days, else the bell dim; `main/FaceText.*`; today's and tomorrow's events, the counters and cities in
`main/FaceTable.*`), each marked whether the always-on face shows it too. The texts include the emergency
card's blood type (else "Emergency" for a card without it), in red, also without a valid time; a tap opens the
card. The corners include the Wi-Fi icon (grey with a gear while no internet updates are set up, dim blue without the gear
while they wait, light blue while an update or the setup portal runs, red with an exclamation mark after an update failed by a wrong
password, a refused join or no answer, not when no known network is in reach, which is normal away from home, none on the always-on face; a tap opens the Wi-Fi part), bottom right on the default pages but the plain dial (the owner's choice of
2026-11-22), and the tide's wave in a round window (`Tide::waveHeight`: a calm line at a fifth of the ring's
box at low water, the crest at the top at high water, blue under a lighter line, cut to a grey ring; the
always-on face the ring and the line in white; one per page as the other drawn icons; a tap opens the tide
part), and the weather: this hour's symbol with the temperature under it (`main/WeatherSymbol.*` for both faces; nothing without a
forecast; a tap opens the weather page), top right on the first default page (the owner, 2026-12-29: in place of the time icon), top left on those with the large digits, the sundial and the tower, and the observing star (`main/StarSymbol.*`: full, half or an outline, how good
tonight is, `docs/internet.md`; nothing without a forecast; a tap opens the sky page), top right on the large digits, and the magnetic field's Kp between its lines (`main/KpSymbol.*`; a tap opens its part), top left on the Sun's day with the Earth. Three icons of a small symbol and a text
(`main/CornerNews.*`, the same for both faces; mock-up approved by the owner, 2026-12-31), on one default page each (see Default pages): the air quality index in its band's colour over two waves of wind, the start
of a space station's next visible pass within a day (optional here and not in the tray: not everybody follows it), and the next large meteor shower, the days left in the week before and its best hour from the
midnight of its day to the next noon (`FaceTable::showerNoon`, computed with the sky day only while a page has the icon). Their notes are 18 px on both faces (`aodTexts[AOD_TEXT_NOTE]`). No icons for the radar and the lightning, whose
data comes only while their part is open, nor for the radio. A text longer than its slot (`FaceConfig::textWidth`) is cut to whole characters, a name before its
number.

### The tray

Small signs beside the top line's text (`main/Tray.*`, the same on both faces; the owner, 2026-12-30), the most important nearest to it, from the
middle when there is no text:

1. a new earthquake of the last 24 hours (`docs/internet.md`),
2. a magnetic storm (Kp from 5) or a flare of class X in the last day,
3. a thunderstorm, heavy rain or snow or a gale (62 km/h) in the coming 12 hours,
4. the countdown or the stopwatch runs,
5. no internet update for three days (four intervals when that is longer): shorter gaps are normal away from home.

- At most four; beside a text of more than six letters two, and a text of more than nine is cut with "...".
- A sign goes once its page was opened, by a tap on it or otherwise, and comes back only for something new (`Tray::Seen`, kept over a
  power-off); the running timer's stays. No setting, no sound, no alarms, no space station.
- What a corner icon of the page tells already (Kp, the time icon, Wi-Fi) has no sign there.
- The development command "y <bits>" forces signs, bit 0 the earthquake, also in the fixed scene of the pictures, which has none by itself.

### The number of pages

At most 64 (the owner, 2026-12-29), with room to grow; the watch comes with 24. It was eight, from the marks on
the right edge, which are now one drawn object (`main/PageMarks.*`) and become dots. What the number costs:
- RAM: a list is 2.2 KB (the main task's two, the display's and the portal's), the portal's buffer 9.5 KB. A list never goes on a
  task's stack. The portal's page sends the list's separators as they are and the watch reads them in place; the default list goes
  out from the flash. URL-encoded, or copied, they would take kilobytes the Wi-Fi leaves no room for.
  Measured with the portal on and the clock page built: 23 KB of internal heap free (28 KB when a list held eight).
- NVS: 34 bytes a page in use (`FaceStore` saves only those); the old list is erased first when both do not fit. With 64 pages saved 587 of about
  630 usable entries were in use on the owner's watch (2026-12-29). The list of v0.0.14
  and older is read under its old key until the next save.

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

### The analog dial

An analog clock is composed of parts chosen one by one (design:
`docs/superpowers/specs/2026-12-26-analog-dial-design.md`): the hands (baton, sword, dauphine, leaf, pencil,
baton with a filled arrow; or one hand; a seconds hand on the active face only), the outer ring, one kind of indicator
at the hours (lines, dots, shapes, zodiac signs, constellations, or Latin, Arabic, Roman, hexadecimal or dozenal numerals), the hours it stands at (12, 4 or 1), a colour
for each part from a palette of 15, and a background for the dial and for the page. `AnalogClock::draw` computes the
parts once, host-tested, and both faces draw them. Its rules:

- One kind of indicator, as on a real watch: no numeral beside a mark, no numeral in a frame (the owner's choice after
  wearing it, 2026-12-25). `FaceConfig::Marks` holds the numerals too.
- What is not used gives its room to the rest: the numerals stand as far out as their glyphs allow, to the ring or, without
  one, to the dial's edge; their size (22, 26 or 36 px) follows the radius; the hands reach the ring (0.98 of the radius without
  one), the hour hand 0.62 of that, and become wider on a large dial.
- Half arcs have no numerals, signs or constellations; the zodiac marks always stand at all 12 places,
  in one of two orders: clockwise from 1 o'clock, or as the zodiac wheel (Aries at 9, counter-clockwise).
- On Full arcs, a dial without ring and marks makes the Moon's orbit the scale (`FaceConfig::moonOrbitScale`):
  large dots at the hours, small ones at the minutes, bright from moonrise to moonset.
- Hands with hollow tips, a disc-tipped seconds hand and the Mercedes and snowflake hands are left out (the owner's
  choice).

Backgrounds are always tiled, one lit pixel in four (even places of even rows): a full area would cost battery and
shimmer. The owner saw no shimmer (2026-12-25). They show on the active face only; the always-on face is black. A
full redraw takes 179 ms instead of 146 ms with a page background (development build).

LVGL has no polygon: `FacePage` fills one from a rectangle per pixel row and draws a 1 px line along its edges (a fan of
triangles shows its seams). The always-on face maps the palette to the idle-mode colours, draws grey as every second
pixel, and has the numerals and signs as bitmaps (`AodGlyphs.c`); the fullest dial takes 85 ms.

In NVS and in the portal a page is 34 numbers, the bytes of `FaceConfig::Page` in order: template, clock, digits, hands,
flags, eight items, their eight parameters, the slots shown always-on, ring, marks, outer ring (of the 24-hour dial; the
former numerals), positions, eight colours (ring, marks, digits, hour hand, minute hand, seconds hand, page and dial
background). Pages saved up to v0.0.12 had 22 and are not taken over: the defaults load (the owner's choice).

### The time faces

Nine clock types show the time by other means than digits and hands (`main/TimeFaces.*`, host-tested; design with its rules and
mock-ups: `docs/superpowers/specs/2026-12-25-time-faces-design.md`): Division, Calendar, Hourglass, Sand star, Spiral,
Tower, 24-hour dial, Sun and star clock, the Sun's day. What is past is filled, now is amber, what is to come is an outline.

- `TimeFaces::draw` hands out `AnalogClock::Part`s, as the dial does, and both faces draw them; nothing is stored per box. The fullest
  one has 214 parts; the always-on drawing takes 41 to 90 ms (the Tower), as long as the fullest dial at most.
- `FaceConfig::clamp` puts them on the Large template and empties the slots a face has no room for (`slotOffered`).
- The page's colours have a meaning of their own on them (`FaceConfig::ColourPart`); the portal names them per face and sets their
  defaults when the face is chosen.
- The comet (Spiral, Tower) runs outside everything else, ten steps a second (the owner's choice, 2026-12-26: five stuttered on the wrist,
  and save only an estimated 2 mA of the 36-40 mA of the active mode, under 1 % of the charge a day): LVGL's timer in
  `FacePage` draws only its own box again (`cometBox`), 20 ms each in a development build, about 19 % of the time (a dial's
  seconds hand: 15 %). It follows LVGL's clock, kept between the second that `update()` brings and the next.
- The tower's steps are tiled, one lit pixel in four (`AnalogClock::Tiles`): the owner saw large grey areas shimmer there, on the
  active and the always-on face.
- The passed boxes of Division and Calendar come out of the dark towards now, over the whole row.
- The Sun's day: the Sun on its orbit of 24 hours, solar noon at the top as on Full arcs, the bright dots as long as the day; the
  page's digital clock stands inside (`FaceConfig::digits`), smaller when slots are in use; `NoDigits` leaves it out, on this
  face only, as the digits draw the eye away from the Sun.
- `EarthPicture` puts the Earth there instead (`main/Earth.*`, `EarthMap.c` from `tools/make_earth_map.py`): seen from above the
  north pole down to 60 S, the wearer's meridian upwards, so that the Sun really goes round it clockwise and stands above the
  wearer's dot at solar noon; the lit half faces the Sun. The active page keeps it as an indexed picture of 12 KB, only while
  that page is built, made again once a minute (61 ms in a development build). The always-on face draws the land alone, as single
  green pixels, denser by day (73 ms in all).
  Over it stand the space stations (`TimeFaces::setStations`, a sign lies along its way): the ISS white with two pairs of panels, Tiangong, while its
  setting is on, cyan with one pair, as the red night mode has no colours to tell them apart (the owner, 2027-01-01). Only the signs, not their tracks, whose dots would mix with the Sun's
  (the owner, 2026-12-30). They move once a minute, on both faces; none while the internet is off or when the orbit is older than 7 days.
  A bright comet, when there is one, is a sign on the Sun's orbit at its own hour angle, the tail along the orbit and away from
  the Sun: outwards it looked like a fall to the Earth, and with three tails like the Sputnik, so it has one (the owner, 2026-12-30; `docs/internet.md`, "The bright comet").
- The sand is drawn as grains of 2 x 2 px, four pixels in nine lit, for the battery and against shimmer; its level follows the area.
- Without a valid time only "--:--" shows. Without a location the 24-hour dial has neither band nor outer ring, and the sun and
  star clock asks for it.
- They need the Sun's rise and set around now, so the always-on face computes the Sun's and the Moon's day again at the first
  wake of a new local day (`Sky::computeBodies`, 0.7 s in a development build, once a day). Before, the gauges and arcs also stood still
  after the second day's sunrise.
- The sundial is drawn for a latitude of at least 15 degrees: near the equator a horizontal dial's lines fall together. A number that would stand on another is left
  out, and so are Japanese hours without room (short nights at high latitudes).
- The text item "The dial's time" (`FaceConfig::DialTime`) gives the time in the face's own count: solar, sidereal, ezani, Italian,
  or the Japanese hour's animal. Its names are short, as the bottom edge holds eleven characters.
- The text items "Planet of the hour" and "Planet of the weekday" (`Corners::planetOfHour`, `planetOfDay`) follow the ancient
  astronomers' seven planets, Saturn, Jupiter, Mars, the Sun, Venus, Mercury, the Moon: twelve hours from sunrise to sunset and
  twelve to the next sunrise, each with the next planet; the first hour's planet gives the weekday its name. The weekday
  changes at midnight as everywhere on the watch, the planetary hours count from sunrise. Too long for its slot: the name alone.
- Three faces after sacred geometry and nature (design: `docs/superpowers/specs/2026-12-29-geometry-faces-design.md`):
  - Flower of life, the owner's drawing: the petals along the rings of the hour and the minute fill slowly and have one bent line
    inside, as a coffee bean; those towards a corner are leaves with veins, lit once the hour or the minute reaches it. A full hour
    shows all minutes lit for its first minute, 12:00 and 0:00 everything. Never filled areas: they would light 19 % of the panel.
  - Rings of time: seconds, minutes, hours, days, months, the year outside unless `SecondsOutsideFlag` is set; the passed parts tiled.
    `HijriFlag` takes the Hijri month and day (`TimeFaces::setHijri`, by the watch's method and start of the day) and puts the Moon in
    the middle; a month counts 30 days until its last day shows otherwise.
  - Sunflower: 961 seeds at a radius of 189, the hands lit in them, the hour hand on top; always-on the other seeds are single pixels.
    `DigitRowsFlag` or `DigitLineFlag` shows seven-segment digits instead, in two rows or one line (the hands are the default; the
    rings' flags share these bits, so the portal clears them when another clock is chosen). The digits' sizes were chosen on
    pictures of the seeds: smaller ones in one line made 8 and 9 look the same.
  - Petals and seeds are parts of their own (`AnalogClock::Petal`, `Seeds`), so that neither list grows. Whole redraw, once a minute, in a
    development build: flower 273 ms, sunflower 233 ms, rings 370 to 400 ms (the tower 163 ms); a second of the rings 23 ms.
- Three faces after the clocks of the Linux desktops (the owner's choice from mock-ups, 2026-12-29; `docs/sources.md`). None has seconds: nothing
  on them changes within a minute.
  - Binary: each lamp has its value inside, black when lit, so that the lit ones are only added up. A column a digit (BCD); `WholeNumbersFlag`
    takes a row for the hours and one for the minutes. The lamps shrink with the free circle.
  - Words, in the watch's language (`Language::timeInWords`, `litWords`), to the nearest five minutes; `LetterTableFlag` lights the words in a table of
    12 x 9 letters, which leaves only the two edge texts. The Turkish table is read to the minute ("on dokuz kırk yedi"), as that needs no case endings;
    the English one gives the five minutes before and a dot for each minute since. The tables are our own arrangement: do not copy a product's.
    The unlit letters are faded above the always-on limit, so that face shows the lit words alone.
  - Base 16: 13:2F, the usual time small below.
  - The mock-ups also had the Berlin clock, the day halved eight times, the day in 65536 parts and a dial of 16 hours: left out by the owner.
- The animals of the Japanese hours are the only CJK glyphs in the firmware (`tools/fonts/NotoSansCJK-Animals.otf`, a subset).

## Default pages

24 faces (`FaceConfig::defaults`, the owner, 2026-12-29), so that a new watch shows what there is; the wearer hides or removes the
rest. They stand in groups of their kind:

- Analog: the orbits around an analog clock, a plain dial with Latin numerals, one hand, zodiac signs, constellations.
- Digital: the half arcs, large digits, two lines, the time in words, the table of letters, binary, base 16.
- The Sun and the day: the Sun's day around the Earth, the sundial and star clock, the 24-hour dial with the Ezani hours.
- Flowing time: the hourglass, the sand star, the spiral, the tower, the division of time, the rings of time.
- Nature and geometry: the flower of life, the sunflower with hands and with two rows of digits.

The slots mean the same from page to page: the date, or the time on a face without digits, on the top edge; a dial has the weekday
on top and the date at the bottom. Hourglass and tower stay apart, as both have flames. Left out as too close to another one: the
other full and half arcs (digital, with the tide, with the cycle), seven segments in one line, every other dial (Arabic and Roman
numerals, the diver's and the rest: the owner sees them as settings of the analog clock), the year to the second, the Italian, Japanese and plain
24-hour dials, the Sun's day without the Earth, the Hijri rings and the sunflower's digits in one row, the binary clock's whole numbers. The setup page still makes each of them.
Each corner icon but the cycle's (private) is on at least one of them (the owner, 2026-12-31), in corners that were free and cost the
clock no size: the station's pass and the tide on the Sun's day with the Earth, the meteor shower on the sundial and star clock, the
air beside the weather on the tower, the time icon on the division of time (upright picture only: the turned one has no corners there).
The large digits keep their lower corners free, as an icon there would cut the text of the next sunset.
The pictures `face-0` to `face-7` are the first eight defaults of v0.0.14; `FACE_STYLES` in `tools/screenshot.py` says which page each
is now. A watch with saved pages keeps them; the portal loads the defaults on request. The same list stands in
`tools/portal_preview.py`, which a host test compares.

## Taps, and the always-on face

`main/FacePage.*` draws a page in active mode. A short tap on it opens a part as the launcher does
(`main/FaceTap.*`, host-tested; not after a swipe or a long press): the Sun or the Moon on the arcs, a corner
icon, else the corner's gauge (an L along both edges), a text slot, the ring between the arcs (the planets'
sky), the clock (the world clock); each item opens its own part (the time icon the running countdown or
stopwatch, else the alarms), also a hidden one: it stays until a swipe, and what it shows of the internet is asked for
because of its icon (the owner, 2026-12-31). The always-on face (`AlwaysOn`) draws the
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
tide (`Tide`: cyan rising, blue falling, empty without the interval or the internet's tide), the internal RAM in use, both cores' load or the
chip's temperature from 0 to 80 °C (`SystemLoad`: violet, red from 90 % or 65 °C, read only while shown; empty on the always-on
face, where the chip sleeps; the battery's current is not measurable on this board), the internet's air quality index (0 to 100), UV index
(0 to 11) and Kp (0 to 9) in their pages' colours, the day before a station's next visible pass (white; `CornerNews::fill`; empty without data), or the display timeout's time left,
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
