# Development: Logs, Commands and the Site

## Event log and crashes

Event log (`main/EventLog.*`, NVS): boots with their reset reason, the end of each active session (touches,
touch controller state), the end of always-on, power-offs, alarms and internet updates, with battery, smallest heap and stack margins.
It keeps the last 96: the 24 KB NVS partition cannot grow (its table entry survives updates through the portal), and
128 entries once filled it so far that the face pages could not be saved ("Save failed: ESP_ERR_NVS_NOT_ENOUGH_SPACE").
On 2026-12-29 589 of the 630 places were taken (the log 289, Raise 64, the radio's calibration 68), too few to rewrite the forecast: the
internet's data has its own 32 KB after the core dump, registered by the program (`main/WeatherStore.cpp`), as the table cannot change.
New saved data that can be fetched again belongs there.
The network log (`main/NetworkLog.*`, in that store, 96 entries, 2.7 KB; written only with the development mode setting on) tells how each internet update found its network: on which channel, by which step, the
signal, the time spent, the battery. All tries in a row without a network are one entry, written once an hour, so weeks fit; the event log leaves these tries out. No names,
only the place in the list. `tools/read_events.py` and the portal's download show it with the events, with sums; "E" in every build.
The first event after an update from v0.0.12 or older cuts the log to 96: up to 32 entries go, on some watches the newest
ones, and the order has one break until the ring has turned once. Read the log before such an update.
Written once at the event, never at every minute wake; the development mode setting (in the portal) adds an
always-on summary every 30 min. A crash leaves a core dump in its flash partition; so does a task that starves
the idle task for 5 s (the task watchdog resets the watch instead of only warning; development command "W"
tests it). Read both over USB: `python tools/read_events.py`, then `idf.py -p /dev/ttyACM0 coredump-info`.
The reader also asks for the last Raise looks and PWR presses (command "r", in every build; `docs/power.md`). They live in RTC
memory; a power-off writes them to NVS first (about 2 KB, one write per power-off, skipped when there is none;
the old copy is erased first, as the 24 KB partition has no room for two),
so a watch taken off and powered off for no motion keeps them: "r" prints that saved block first ("Saved at a
power-off"), and the next power-off with wakes replaces it. Each print takes seconds on the UART console:
the reader asks for the log every 5 s, not every second, since requests queued in a row once kept the main task
busy past the task watchdog's 5 s (a reset, 2026-12-17).

## Development commands

Development commands: "B <name>" presses a button of the opened page (clock page: `ClockPages::press`, with
"regatta" and "sync" for the countdown's mode; calendar page: `MonthCalendars::press`; tools page: count, undo, target, reset, roll, dice, coin,
number, torch, "keys <keys>" as `Calculator::keyForChar`, kind, "unit <n>", level, hold, input, beat, bar,
cpr, "tempo <bpm>"; observing page: mode, "drag <min>", now, hold, flip, "scroll <px>", eyepiece, calc, body,
aim, satellite), "Y <item> <value>" sets a setting by its number (as the portal; "Y 61 0" shows the cycle
page's parts), "B entry <flow> <intercourse>", "B newpin" (the new PIN's entry), "B pin <digits>", "B teen",
"B legend", "B month <step>" on the cycle page, "R <s>" a test alarm, "K <n> <text>" defines an alarm, "Q"
ends active mode as without the always-on face, "a 1" / "a 0" prints the accelerometer every 20 ms in active
mode ("ACC <ms> <x> <y> <z>", the sensor's axes in mg; the guided test "raise"), "H" makes the next PWR wake a
phantom (it must go back to sleep), "H <page> <number> <value>" sets one of a face page's 34 numbers
(`docs/face.md`) and shows it without saving, "A <page>" also prints the counts of the always-on face's lists
and its drawing time, "d <minute> <second> <latitude>" moves the fixed scene to that minute of its day and that latitude
("F 4" then draws the face again), "x <permille> <alarm>" shows the power-off window (1000 its last picture, "x -1 0" takes
it away), "W" starves the idle task (the task watchdog must reset the watch). "W
<tile>" swipes to a tile (0 to 2), "W 3" and "W 4" scroll the launcher down and up; "n <mode>" sets the
launcher rows' behaviour until the next reset, for comparisons (2 narrowing and dimming, the default; 1
narrowing only; 0 one width).

## Generated dial data

`main/Constellations.c` (the zodiac's stick figures) comes from `tools/make_constellations.py`, which takes the Yale
Bright Star Catalogue (its header says where from). The dial's Arabic numerals, zodiac signs and the animals of the Japanese hours come from the Noto
fonts in `tools/fonts/`, through `tools/make_fonts.sh` and `tools/make_aod_glyphs.py`.

## The project's site

`site/` and `tools/make_site.sh` (GitHub and GitLab Pages, `.github/workflows/pages.yml`, `.gitlab-ci.yml`): the
preview of the watch from the screenshots (their extra views from `tools/screenshot.py --views`), the setup
portal's pictures, the browser installer (ESP Web Tools, served from `site/vendor/`) with the latest release's
full image; `make_site.sh` assembles `public/` (ignored); `tools/make_social_image.sh` makes `site/social.png`.
The site loads nothing from other hosts but the latest version's number (GitLab's, GitHub's on github.io). It is
built from master, so a feature, part or face item newer than the latest release carries the version it comes with
(`since`, e.g. `'v0.0.11'`): the site marks it "in the next version" until that release is out.
`site/faces.js` lists the example faces with their pictures: a new face goes there, and the preview (which steps through
all of them, not only the watch's eight pages) and the cards of "The watch face" show it.
