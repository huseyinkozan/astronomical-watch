# Astronomical Watch

A personal, low-power astronomical watch on the Waveshare ESP32-S3-Touch-AMOLED-2.06.
It shows time, date, sun and moon data computed on the device from a location, date/time and UTC
offset entered by the user. No Bluetooth, GPS or phone application; Wi-Fi only for the setup portal,
started by the user, and for short internet updates, off until the user switches them on.
The goal is a guide, not a fixed specification; it may be refined during development.

**Battery life has priority over functionality and visual complexity.** The ESP32 stays in
deep sleep, or is powered off, whenever the display is not needed.

## Technology

- ESP-IDF v6.1 (CMake via `idf.py`), C++17, LVGL (through the board BSP)
- Waveshare `esp32_s3_touch_amoled_2_06` BSP; small custom classes for the AXP2101 and the PCF85063
- Dependencies are declared in `main/idf_component.yml`; versions are locked in `dependencies.lock`

## Build

```bash
source ~/.espressif/v6.1/esp-idf/export.sh   # same as the `esp-idf` zsh function
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

For use on the wrist, a release build skips the development logging (no wait for the USB host at
each PWR wake, about 1.5 s on battery) and optimises for speed; the event log and the core dump
work as in the development build:

```bash
idf.py -B build-release -D SDKCONFIG=build-release/sdkconfig \
       -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;configs/release" build flash
```

Versions are annotated tags `vX.Y.Z`; a release follows the `release` skill.

`sdkconfig` is generated from `sdkconfig.defaults` and committed. Change options in
`sdkconfig.defaults` (or with `idf.py menuconfig` and copy the decision there).

## Where to read more

Read the file of the part you change before changing it, and only that one; for a detail, `grep` it first. They hold
the owner's decisions, constraints and reasons that the code does not say.

| Before working on | Read |
|---|---|
| Sleep, wake, modes, Raise, battery limit, alarm sleep, consumption | `docs/power.md` |
| Panel start, LVGL, brightness, night red, mirroring, page building and heap | `docs/display.md` |
| Face pages, slots, always-on face, corner gauges and icons | `docs/face.md` |
| Launcher, swipes, BOOT and back, clock, information, planets, calendar and settings pages, settings | `docs/pages.md` |
| Tools page / observing page / cycle page | `docs/page-tools.md` / `docs/page-observing.md` / `docs/page-cycle.md` |
| Sun and Moon, Hijri and other calendars, prayer times, tide, time zones, alarms | `docs/astronomy.md` |
| Setup portal, its Wi-Fi, firmware update through it | `docs/portal.md` |
| Internet updates: networks, when and what, services, weather and sky pages | `docs/internet.md` |
| Host commands over USB, event log, core dumps, the site | `docs/development.md` |
| Where a calendar, an hour system or a time face comes from | `docs/sources.md` |
| The new 3D-printed case (a design on paper) | `docs/case.md` |
| Pins, registers, measurements (100 KB: never whole, only the sections needed) | `docs/hardware.md`, with the `hardware-work` skill |
| Why a feature was designed so (history, may be outdated) | `docs/superpowers/specs/`, `plans/` |

## Repository Layout

| Path | Content |
|---|---|
| `main/` | Application component (`main.cpp` and project modules) |
| `main/fonts/`, `CornerTable.c`, `AodGlyphs.c`, `Constellations.c` | Generated: `tools/make_fonts.sh` (needs Node.js), `tools/make_corner_table.cpp`, `tools/make_aod_glyphs.py`, `tools/make_constellations.py`, `ChineseMonths.c`: `tools/make_chinese_months.py`, `Coasts.c`: `tools/make_coasts.py` |
| `configs/` | Build variants added with `-D SDKCONFIG_DEFAULTS="sdkconfig.defaults;configs/<name>"`: `release`, `landscape` (the turned picture, `docs/display.md`), battery runs (`battery` and its add-ons), validators (`sound`, `sweep`, `womwake`), memory checks (`checks`) |
| `tests/` | Host tests (`sh tests/run_host_tests.sh`, needs only g++) and their reference data |
| `tools/static_check.py`, `soak_test.py`, `portal_test.py` | Static analysis of `main/`; the watch and its portal tested by themselves on USB (`docs/development.md`, Looking for errors) |
| `tools/guided_test.py` | Guided hardware tests with the tester; logs go to `test-logs/` (ignored) |
| `tools/screenshot.py`, `read_events.py`, `portal_preview.py` | Pictures of the pages, the watch's event log, the portal's pages with a fake watch on localhost |
| `tools/setup_reference.sh`, `tools/make_*.py` | Python environment (`tools/.venv`, ignored) and generators of reference data, tables and animations |
| `site/`, `tools/make_site.sh` | The project's site (`docs/development.md`) |
| `case/` | The 3D-printed case: FreeCAD script and its calculations (`docs/case.md`) |
| `archive/wom-validator/` | Earlier Wake-on-Motion validator (git tag `wom-validator`), read-only reference; do not build or extend it |
| `managed_components/`, `build*/` | Generated; never edit |

## Code Style (C++17 on ESP-IDF)

- Classes and class files: `PascalCase` (`PowerManager.h/.cpp`). Functions and variables: `camelCase`.
  Members: `m_` prefix. File-local statics: `s_` prefix.
- Function bodies open `{` on a new line; conditions and loops open `{` on the same line.
- Spaces inside condition and call parentheses: `if ( i == 0 ) { doWork( value ); }`.
- Plain index `for` loops instead of range-based loops.
- Keep C++ simple: small classes, no exceptions, no RTTI, no templates beyond the standard library,
  no heap allocation after start-up unless needed. ESP-IDF C APIs are used directly.
- `app_main` is `extern "C"`.
- Return `esp_err_t` for hardware operations. Product code must not abort on a peripheral error and
  must use bounded I2C timeouts, so a failure can still end in deep sleep.
- Comment only what the code cannot say: the why, a hardware constraint, a workaround.
- Text uses the monospaced fonts of `main/Fonts.h` (26 and 48 px; 14, 16 and 18 px for the cycle page's small notes), so that numbers line up in
  columns; a new character or size goes into `tools/make_fonts.sh`, and the C files are made again.
- Every text the user sees comes from `main/Language.*` in English and Turkish (the portal page
  keeps its Turkish beside the English in `data-tr`); a new text gets both, short enough for the
  rows in both languages. A change of language restarts the watch, so the pages are built in it.
- LVGL's own printf has no floating point (`lv_label_set_text_fmt` with `%f` crashes): format
  with `snprintf` and set the text.
- No call with an effect inside an `ESP_LOGx` argument: the release build (log level WARN)
  drops `ESP_LOGI/D/V` with their arguments. Call first, then log the result (an update was
  never confirmed in release builds up to v0.0.8 this way).
- All code, comments, identifiers, commit messages and documentation are in English.
- Small, focused modules; no layers or abstractions without a clear benefit.
- Astronomy code and rules stay independent of UI and ESP-IDF, so that the host tests cover them. Change them only
  with the tests passing; a new tolerance or known difference needs a reason in the test.

## Power Rules

Details, limits and reasons: `docs/power.md`.

- Modes: **active** (display on, ends by timeout or PWR), **always-on** (the panel shows its own memory, the ESP32 in
  deep sleep, a timer wake each minute), **always-on with Raise** or the **dark mode** (wake on motion), **off** (the
  AXP2101 cuts all but the RTC; only the PWR key starts it), and the **alarm sleep** instead of off while an alarm is
  pending. At the battery limit (10 %) the watch powers off.
- Wake sources: PWR (GPIO10), the timer, with Raise the QMI8658 (GPIO21). Touch (GPIO38) and the RTC interrupt
  (GPIO39) cannot wake the watch.
- RTC memory is lost at power-off: what must last goes to NVS, written at an event, never at every minute wake.
- Bluetooth stays disabled, GPS is not used. Wi-Fi runs only for the setup portal, started by the user, and for the
  internet updates the user switched on; both for a limited time, never together.
- Avoid periodic wakeups and background tasks unless they provide a necessary function; never a CPU that stays awake
  for always-on. Do not call a mode low-power without evidence from the board.
- Always-on wakes never start the BSP display or LVGL: they draw through `main/Panel.*`.
- A peripheral that streams or plays (accelerometer, codec) is powered down when its part, page or active mode ends.

## UI Rules

- Draw mock-ups and agree on them with the owner before coding a new screen.
- The panel hides each corner outside a quarter circle of about 120 px radius: keep content inside it. Large dark-grey
  areas shimmer: black with outlines.
- Touch rows are 7.8 x 26 mm; one tap steps a value or opens `ListPicker`; pages do not scroll
  vertically (swipes step the parts).
- LVGL renders only in its own task. The heap is in PSRAM, but draw buffers, stacks and Wi-Fi need the scarce internal RAM: one drawn object or `TablePart` per part, shared
  `Styles`, only one stacked page built at a time (`docs/display.md`).
- A page holds at most eight parts; new `Page` numbers come last in the enum (the order is saved in NVS; from the ninth on
  a page has its place in a setting of its own).
- A new tool gets its section in the portal's `tools.html`. A feature newer than the latest release carries `since` on the site.

## Dependencies

In this order: ESP-IDF built-in driver, official Espressif component, Waveshare component, well-maintained third-party
component, small custom driver; as few as possible. Use the BSP where it provides suitable board-level initialisation
(shared I2C bus via `bsp_i2c_get_handle()`, touch); do not duplicate it without a reason. Never modify files under
`managed_components/`.

## Hardware Work

Documentation first, with the `hardware-work` skill: schematic, datasheet, reference code, then the smallest validator.
No trial-and-error register changes, no register values copied without decoding them. Do not tune the motion-check
threshold or interval without a measurement.

## Development Workflow

Work incrementally. After each significant milestone: build, flash, verify on the board, confirm
existing functions still work, update the docs, then commit with a message that states what was
verified. Never assume hardware behaviour without testing it on the device.

When a task is finished, leave the project ready for a new session, so that the owner can start one
at any time without losing anything:

- The work is committed, or the owner is told what is not and why.
- Decisions, measurements and changed rules are in the documents, not only in the conversation.
- Open items and the next step are in the assistant's memory: short, finished items removed. Nothing
  needed later stays only in the session's scratchpad.
- The state of the watch is noted when it matters (the build it runs, settings changed for a test).
- The last message says that a new session can start, and with which step.

Tests that need the tester to act (press keys, move the watch) are written as a step list in
`tools/guided_test.py` and run by the user in a terminal (`python tools/guided_test.py <test>`),
then the saved log is analysed. Wake/sleep logging relies on `CONFIG_WATCH_DEV_LOGGING`; disable it
for battery-life runs.

The owner measures the battery current with a meter; readings are reported as measured, slopes and budgets as
estimates (`docs/power.md`, Power evaluation).

## Documentation

- `README.md`: human-facing and concise (purpose, features, screenshots, install, hardware, build);
  no status or roadmap (the release notes and the git history keep them).
- `docs/*.md`: the decisions and constraints of each part; `docs/hardware.md`: hardware facts with sources.
- `docs/sources.md`: the sources of calendars, hours and time faces, a row in the change that adds one; research notes in `research/` are
  not committed.
- `CLAUDE.md`: only rules needed in every session, under 200 lines. A detail of one part goes into its file under
  `docs/`, a procedure into a skill (`.claude/skills/`).

Update the matching document in the same change when a design decision changes. Before a push that changes what the
watch shows, refresh the pictures (`screenshots` skill).
