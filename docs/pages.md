# Launcher, Stacked Pages and Settings

Navigation and the clock, information, planets and settings pages. The other pages: `docs/page-tools.md`,
`docs/page-observing.md`, `docs/page-cycle.md`.

## Settings page and lists

The watch's settings page keeps the settings changed during the day, four rows of 66 px (`Display.cpp`,
`s_pageSettings`): Screen (a list), Always-on and Night mode (switches) and Raise (a list); Language, On USB,
Auto-off, Development mode and the BOOT counter are in the portal only (design:
`docs/superpowers/specs/2026-11-23-raise-wake-design.md`). A choice among named values opens `ListPicker` (the
values as rows that scroll without a count limit, the present one checked, Cancel; the back chevron and BOOT
cancel too; the page swipes stop while it shows); on/off and two-way choices are drawn by `main/Selection.*`.
Always-on and Raise are off by default (the least battery). The same list chooses the astrolabe's mode, the
eyepiece, the photo calculator, the almanac's body, the dish's satellite and the cycle page's adolescent mode
(one `ListPicker` in `Display`, handed to the pages; a list with a text too wide for 26 px takes 18 px); the
alarms, the portal row and the cycle PIN are switches, the countdown and aiming titles selectors. Development
commands: on the settings page "B open <row>", "B tap <row>"; "B list mode|eyepiece|calc|body|satellite|teen"
on their pages (the old step commands still step); on an open list "B pick <i>", "B cancel", "B scroll <px>".
On USB (the portal's "screen stays on") active mode does not end; past the display timeout without a touch the
panel takes the always-on face's level of the moment, a touch brings it back (`Display::setIdleDim`, less
burn-in during development).

## Raise test

The settings page's second part is the raise test (`main/RaiseTestPart.*`, mock G): while it shows, the
accelerometer streams and `RaiseDetect` (host-tested on recorded wrist movements, `tests/raise_left.csv` from
`tools/make_raise_reference.py`) runs with the chosen sensitivity (the same look axis on both wrists,
`tests/raise_right.csv`; Settings::Mirror 3, the watch worn turned, turns the axes); a dial shows the attitude
against the look cone, its title opens the sensitivity's list ("B sens").

## Settings storage

Settings are separate from UI code and persist across reboots, deep sleep and off mode (NVS,
`main/Settings.*`); the Kconfig values are their defaults. A tap on a settings row saves at once
(`Display::SaveSettings`): a restart before active mode ends would lose it otherwise. Test builds that need
other values set `CONFIG_WATCH_TEST_SETTINGS`, which ignores the saved settings.

## Touch, tiles and launcher

Touch input: rows of 7.8 x 26 mm inside the corner gauges, one tap steps a value; no vertical scrolling inside
the pages but the launcher's list; sliding off a row cancels the tap. Three tiles side by side
(`main/Display.*`): the watch face, the launcher and the page last opened from it (a trial, 2026-11-21). A
wake starts at the face; a swipe shows the launcher, a second one the opened page. A PWR wake within 60 s
after active mode ended (RTC memory kept: always-on or the alarm sleep; `s_resumeSeconds` in `main.cpp`) shows
the tile and part shown then. The launcher shows "Pages" at the top like the stacked pages, under it a list
that scrolls with momentum: each stacked page's name in grey, then its parts as rows (68 px high, six fit, one
width, a faint 1 px outline), the pages and their parts in the portal's order (`Settings::PagesOrder` and the
part orders) without the hidden parts (`Display::pageShown`: without the cycle page while all its parts are hidden); a tap opens that part on the third tile and slides there. Off screen,
the list is scrolled so that the last opened part's row is the second from the top, its outline brighter; a
mark at the right edge, like the part marks, shows the scroll position. Near the corners the rows on screen
narrow, centred, and the page names move in, so that they stay a few pixels clear of the gauges, dimming as
they do (at the top as they slide under the page name, their own hidden top edge deciding; colours, not LVGL
opacity; `Display::narrowLauncherRows`, in the list's scroll event; the owner's choice of 2026-11-21).

## Stacked pages

The stacked pages: clock (world clock, stopwatch, countdown, day counters,
alarms; `main/ClockPages.*`), information (sun, twilight, prayer times, moon, tide, compass, time; the tide
after the Moon and hidden by default; the battery and about parts moved to the settings page for it,
2026-11-23: a page holds at most eight parts, `PartOrder`'s 3-bit fields; the Info order and mask and the
settings order have new NVS keys for the new layout; the Sun part shows the time to sunset or sunrise and,
while the Sun is up, a turnaround time, now plus half the daylight left, `Sky::turnaround`; the Time part's
UTC row names its date when it is not the local one), planets (the seven planets and the Earth: the solar
system on a logarithmic scale, the sky seen from the south with the planets' names (below), the day's rise and set, distances, meteor showers;
`main/PlanetPages.*`, the day's rise and set computed in the main task on the page's request, 0.4 s; design:
`docs/superpowers/specs/2026-11-19-planets-design.md`) and settings (settings, raise test, what the portal
set, Wi-Fi (the setup portal), its QR code, factory reset, battery, about, the last two shown before the reset; the setup
part always shown, with the internet updates' switch, last outcome and "Update now" in place of the network and password
while the portal is off and a Wi-Fi network is stored, "New password" while they are switched off; the reset, tapped twice within 3 s or confirmed on the portal's update tab, erases every
NVS store but the event log, the portal's password and the RTC's rate correction, then restarts:
`factoryReset` in `main.cpp`, `Settings::factoryReset`),
tools, observing and the cycle page (their own files), and the calendar page (below).

The solar system part shows which half of it is above the horizon (the owner, 2026-12-31): there the orbits are brighter, the planets below
the horizon dim as on the sky part. The horizon through the Earth cuts the map in two (`Planets::halfArcAbove`, host-tested against the
altitudes); on the logarithmic scale that line is curved, so it is not drawn, and a filled area would shimmer on the panel. By day it
tells what is up, not what the eye sees. Without a place all orbits stay dim.

The radio part, the information page's eighth and last (mock-up approved by the owner, 2026-12-31; `main/RadioPart.*`, `main/Radio.*`): the FM stations around
the place (`docs/internet.md`), then medium, long and short wave. A sideways swipe goes through the screens, marks along the bottom tell which one shows. The
short wave's broadcasts on air now come from the internet too; the rest needs none: long wave from a table of the stations still on air in 2026, by day those the ground wave carries (1000 km), by night up
to 3500 km; the short wave bands that are open by day or by night, which starts and ends with the Sun 6 degrees down. These limits are rules of
thumb, not a forecast. With a new year check the tables: stations on long and medium wave close one after another.

Medium wave (the owner, 2026-12-31: show the strong ones heard far away) is a table in `main/Radio.cpp` too, with each station's hours: 95 % of the entries in EiBi's lists
were the same after half a year, 89 % after a year. How far one is heard goes by its power (`s_reaches`), those on air now, nearest first, at most 35. The
short wave changes too fast for a table (74 % after half a year). Its screens show what is on air now, by day above 10 MHz, by night below, and the languages.

The meteor showers part (mock-up approved by the owner, 2026-12-31): the next of nine large yearly showers with its night, meteors an hour (ZHR),
best time with the radiant's direction and altitude, the Moon's lit part; below it the four after it, by the date of the night's morning.
`main/MeteorShowers.*`, computed on the watch, no internet: the Sun reaches the same longitude at each peak. Host-tested against the hours of the
IMO's calendar for 2027. The night goes from noon to noon and is the one the peak falls in; the best time is when the radiant stands highest while the
Sun is 12 degrees down (6 where it never gets that dark), "--" when it stays down. A shower whose radiant never climbs 10 degrees at the
place is left out. The hour takes today's UTC offset, so before a change to summer time it is an hour off until then.

The names on the sky part (the owner, 2026-12-30): inside the circle, 16 px, in the planets' colours, each joined to its planet by a line;
dim below the horizon; none for the Sun and the Moon. `main/SkyNames.*` chooses the places each minute (host-tested): at least 20 px
between two names where the sky allows, no name over another, lines crossing only at close conjunctions (about 1 % of the time at 41 N).
60 ms in the development build. Dragging the names by hand was left out: the sky moves on, and the finger already swipes the page.

The `Page` numbers are kept in the saved launcher order, so new pages come last in the enum; the default order
is clock, calendar, information, tools, observing, planets, settings, cycle. The portal saves the orders with every
save, changed or not: a new default reaches the watches set up before only with a new NVS key (`pages_order2`).
That order has room for eight numbers. A page after them has a setting with its place among the others instead (`Settings::WeatherPlace`, `SkyNewsPlace`,
`PartOrder::insert`; `places` in the portal's list), so that saved orders stay as they are.

The weather page (`main/WeatherPages.*`: this hour, 24 hours, six days, where there is a sea its waves and days; third in the launcher) is there only while the internet
is on. So is the sky page after it (`main/SkyNewsPages.*`: tonight, the space station's next pass and its coming passes, the Sun, the magnetic field, the earthquakes, the asteroids and the launches: eight, the most a page holds). What they show and where it comes from:
`docs/internet.md`.

## Going back, swipes and page header

The page and part last opened stay in RTC memory over the always-on wakes (lost at power-off: then the clock
page's first part). The BOOT key (GPIO0, polled in `runActiveMode`, never a wake source) steps back: opened
page to launcher, launcher to face, on the face it closes the brightness control; on the tools page's counter
it counts instead (`Settings::BootCounter`, "BOOT counter" in the portal; the back chevron still goes back);
it stops a ringing alarm like PWR; a press of 1 s or more is reserved (a log line). A back button does the
same on the launcher and the opened page: a grey chevron at the left edge's middle between the left corner
gauges, a 40 x 120 px tap zone that takes taps only (swipes from it still scroll the list, step the parts and
the calendars, swipe the tiles). A vertical swipe steps the face page on the watch face and the part on the
stacked pages (`main/StackPage.*`); the pages keep `LV_EVENT_GESTURE` and do not scroll, and the new page or
part slides in. The stacked pages show their name at the top between the upper corner gauges, over a line
bending up to them; their parts start `StackPage::HeaderPad` lower. Under it a part has its own name in grey, the same as in the
launcher and the portal's lists (the owner, 2026-12-31), where there is room: not over a control at the top (the tools, the astrolabe),
a full drawing (the cycle page) or a title that says more (the month, the values of the eyepieces).

## Calendars

The Gregorian and Hijri months (`main/MonthCalendars.*`) are the calendar page's first two parts, and the page is the
second one of the launcher (the owner's choice of 2026-12-26: they were parts of the clock page before; the orders and
masks of both pages got new NVS keys for it). With all seven parts built the page leaves 105 KB of internal heap, with
the portal on 46 KB (the clock page 28 KB; development build, 2026-12-26). On a month a sideways swipe steps the month, so the page swipe stops there (twelve marks at the bottom say so, the months of the year, as the months themselves have no end;
BOOT still goes back); a tap chooses a day, marked on both calendars until the next wake (the Hijri month of a
day chosen on the Gregorian one is computed then). The Hijri calendar marks Diyanet's religious days with a
green dot (`main/HolyDays.*`, host-tested against Diyanet's 2026 calendar: the kandils on their evenings,
Regaip the Thursday before Rajab's first Friday, Ramadan's first day, both bayrams, the Hijri new year,
Ashura) and names the next one with the days left; below it the Ramadan count in Shaban and Ramadan, else the
method. main.cpp searches the next one with the watch's Hijri method once a day, and again at sunset when the Hijri day begins there, when the calendar asks for a
month (up to `HolyDays::MaxMonths` months; RTC memory).

The calendar page (`main/CalendarPages.*`; its `Page` number is the eighth, the last one in the saved order), after the two months: the date in eight
calendars; the animal calendar, a ring with both Turkic years framed, the old one red while the two differ (22 December to 20 March);
the folk calendar of Anatolia, what lasts now in amber; the planetary hours; old ways to count the hours. A row has 22 letters for its name
and value together: long month names are cut (`Language::calendarDate`, host-tested), and the folk calendar shows the days left only below 100. Rows that need the Sun
show "--" without a location or a sunrise. Everything is computed from the shown second in the active mode; there is no wake or task for it. The rules are in
`docs/astronomy.md`, their sources in `docs/sources.md`.

## Regatta start

The countdown's title is a button: a tap switches to the regatta start (`main/Regatta.*`, host-tested): 5:00,
Sync rounds the time left to the nearest minute, short 1000 Hz beeps at the alarm's lowest level at 4:00, 1:00
and the start (`Ringer::signal`), serviced every 20 ms in active mode (`ClockPages::serviceRegatta`), which
stays on until the start (PWR still ends it, and the signals with it); no alarm rings for it.

## Position marks

Marks along the right edge, in line with the corner gauges, show the position (`main/PageMarks.*`; on the face
only for a moment after a step); marks along the bottom edge show the tile while the tiles are swiped
sideways.

A part with several screens side by side (the next pass's two stations, the radio, the endless months as the twelve of the year) has its own marks at the same place for as long as it
shows (`StackPage::setScreens`; the owner, 2026-12-31: a second screen behind a swipe was not found); the tiles' marks come over them.

A drag up or down along them is the quick way through what is long (the owner, 2026-12-29): a strip of 48 px at the
right edge, beside the rows, takes it. On the face (or a long press there, in place of the brightness) the screen goes black
with the number and the name of the face at the finger's height (`main/QuickChoice.*`, `main/FaceName.*`): a face takes
a tenth of a second and more to draw, so only the one at the release is drawn; BOOT keeps the one before. In the launcher and
the choice lists (`PageMarks::buildScroll`) the list itself follows. A sideways swipe from the strip still goes to the pages. The
stacked pages do as the face, with the part's name (the owner, 2026-12-29); buttons and cells reach the edge there, so instead of a strip a timer watches
a press at the marks and takes it from its button once it has gone up or down (`Display::onEdgePressed`). It works where a swipe steps the parts:
not over an open list or entry.
