# Development: Logs, Commands and the Site

## Event log and crashes

Event log (`main/EventLog.*`): boots with their reset reason, the end of each active session (touches,
touch controller state), the end of always-on, power-offs, alarms and internet updates, with battery, smallest heap and stack margins. It keeps the last 256.

**Where saved data goes.** The settings' NVS partition (24 KB, 630 places) cannot grow: its table entry survives updates through the portal. It
once ran full and the face pages could not be saved ("Save failed: ESP_ERR_NVS_NOT_ENOUGH_SPACE"). So it holds only what the user chose; a number takes one
place. Everything else goes into partitions which the program registers in the free flash after the core dump (`main/ExtraStore.*`): "internet" (32 KB, can
be asked for again), "logs" (64 KB: events, crashes, Raise's windows) and "radio" (64 KB: the short wave list, can be asked for again). The logs moved there on 2026-12-30 (`EventLog::moveOld`, once at the first boot
after an update from v0.0.14 or older; checked on the board, no entry lost): 563 of 630 places before, about 210 after. A return to an older version begins a new log
in the old place.

**A crash** (panic, watchdog, brownout) is written at the next boot by `main/CrashNote.*`, the last eight: the version, the seconds it had run, the
part on the screen, what the main task and an internet update were doing (RTC memory that outlives a reset), and from the core dump the task, the reason and the
addresses. `tools/read_events.py` turns the addresses into lines of code while the ELF file of that build is in `build*/` (releases: `build-elf/`), in the
esp-idf environment. `tools/read_events.py --clear-crashes`
forgets them and the core dump afterwards. No names, place or passwords, unlike the core dump, which is a copy of the memory.

The network log (`main/NetworkLog.*`, in that store, 96 entries, 2.7 KB; written only with the development mode setting on) tells how each internet update found its network: on which channel, by which step, the
signal, the time spent, the battery. All tries in a row without a network are one entry, written once an hour, so weeks fit; the event log leaves these tries out. No names,
only the place in the list. `tools/read_events.py` and the portal's download show it with the events, with sums; "E" in every build.
Written once at the event, never at every minute wake; the development mode setting (in the portal) adds an
always-on summary every 30 min. Its "longest wake" leaves out the first drawing and the wakes with an internet
update (since 2026-12-31; before, they hid the usual ones). A crash leaves a core dump in its flash partition; so does a task that starves
the idle task for 5 s (the task watchdog resets the watch instead of only warning; development command "W"
tests it). Read both over USB: `python tools/read_events.py`, then `idf.py -p /dev/ttyACM0 coredump-info`.
The reader also asks for the last Raise looks and PWR presses (command "r", in every build; `docs/power.md`). They live in RTC
memory; a power-off writes them to flash first (about 2 KB, one write per power-off, skipped when there is none),
so a watch taken off and powered off for no motion keeps them: "r" prints that saved block first ("Saved at a
power-off"), and the next power-off with wakes replaces it. Each print takes seconds on the UART console:
the reader asks for the log every 5 s, not every second, since requests queued in a row once kept the main task
busy past the task watchdog's 5 s (a reset, 2026-12-17).

## Development commands

Development commands: "B <name>" presses a button of the opened page (clock page: `ClockPages::press`, with
"regatta" and "sync" for the countdown's mode; calendar page: `MonthCalendars::press`; tools page: count, undo, target, reset, roll, dice, coin,
number, torch, "keys <keys>" as `Calculator::keyForChar`, kind, "unit <n>", level, hold, input, beat, bar,
cpr, "tempo <bpm>"; observing page: mode, "drag <min>", now, hold, flip, "scroll <px>", eyepiece, calc, body,
aim, satellite), "y <bits>" forces the tray's signs (docs/face.md), "Y <item> <value>" sets a setting by its number (as the portal; "Y 61 0" shows the cycle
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

## Looking for errors

Each check is for errors that the others cannot see. The first three need no watch.

| Check | Finds | When |
|---|---|---|
| `sh tests/run_host_tests.sh` (12 s) | wrong results of the astronomy, the rules and the readers | each change |
| `SANITIZE=1 sh tests/run_host_tests.sh` (about 1 min) | reads and writes past a block, undefined arithmetic, in the same tests; then `tests/FuzzTest.cpp` feeds damaged internet answers, radar pictures, portal forms, face pages and alarms to their readers, with new seeds each time | a change of a reader, before a release |
| `python3 tools/static_check.py` (30 s) | clang-tidy over all of `main/`, also the pages and drivers that no host test reaches | before a release |
| `python tools/soak_test.py` with the build of `configs/checks`, on USB (about 10 min) | crashes, broken heap blocks, memory that is not given back, small stacks, while the watch shows every part and face, updates and takes random taps | before a release, a change of pages or memory |
| `python tools/portal_test.py` with the same build, on USB (about 3 min) | the watch's own portal over Wi-Fi: real, too long and damaged forms, a firmware upload that goes silent | a change of the portal |

`COVERAGE=1 sh tests/run_host_tests.sh` prints how much of each file the host tests run, and the files that are in none. On 2026-12-30: 97 % of the
code lines of 80 files; 57 files (29,000 lines: pages, drivers, storage) in none.

A new reader of outside data gets its case in `tests/FuzzTest.cpp`. The static check's 20 findings
of 2026-12-30 (136 files) were all read: no error among them, so look for those that were not there. The soak test keeps the watch's saved data and
writes it back; it does not see sleep, wake, Raise and the always-on minutes (the guided tests and the event log do), and nobody
looks at the pictures (`tools/screenshot.py`). `tests/portal_save_form.txt` is a save of the real page,
sent to the fake watch of `tools/portal_preview.py`; record it again when the page sends something new.

"h" prints the free memory and checks the internal heap; "S <n> show" and "A <n> show" show without printing the picture.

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
