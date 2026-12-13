# Raise to Wake, Simpler Settings and a List Picker Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A list picker and switches for the watch's choices, a five-row settings page, USB dimming, and raise to wake that shows the always-on face (brightened, or out of the dark).

**Architecture:** Plain C++ modules for the rules (`RaiseDetect`, `ListPicker::firstVisible`), host-tested; LVGL objects for the picker and the switch/selector drawing; the sleep flows in `main.cpp` around the existing always-on code; the QMI8658's wake-on-motion through `Motion` (already validated in `configs/womwake`).

**Tech Stack:** ESP-IDF 6.1, C++17, LVGL 9, host tests with g++ (`sh tests/run_host_tests.sh`).

**Spec:** `docs/superpowers/specs/2026-11-23-raise-wake-design.md` (mock-ups in `docs/superpowers/specs/2026-11-23-raise-wake/`, `mock2.py`).

## Global Constraints

- CLAUDE.md's code style: `PascalCase` classes and files, `camelCase`, `m_` members, `s_` file statics, spaces inside parentheses, index `for` loops, no exceptions, RTTI or new templates, no heap after start-up unless needed.
- Every text the user sees comes from `main/Language.*` in English and Turkish, short enough for the rows; the watch font has only ASCII, ° and the Turkish letters: the chevron and the check mark are drawn with lines.
- LVGL's printf has no floating point; no call with an effect inside `ESP_LOGx`.
- A settings change saves at once (`Display::SaveSettings`); new settings items are appended to `Settings::Item` (their NVS keys new; the portal's `s_fieldNames` gets one name each, `tools/portal_preview.py` sends the new defaults and counts, as commit 2621aaa did for `TideInterval`).
- Battery priority: nothing is called low-power without the owner's meter reading (CLAUDE.md, "Power evaluation").
- Screens are checked on the board with `tools/screenshot.py` (the fixed scene; no personal data in a published picture) before each commit that changes what the watch shows; `docs/screenshots/{en,tr}` refreshed before a push.
- Flash only the 3C:DC watch; no serial logger while flashing; push only with the owner's approval.

**Changed on 2026-12-13:** Task 7's right-wrist run showed the same look axis on both wrists, so `Settings::Wrist` (Task 3) and `RaiseDetect`'s `rightWrist` (Task 8) are gone; the Mirror run was skipped and is computed from the recordings. Task 11's meter readings (step 4) wait until the owner has the meter set up.

## Review Focus

1. Dark mode (Always-on off, Raise on) must still power off after Auto-off minutes without motion and at the battery limit, as off mode would: Task 11, step "board checks".
2. INT1's level is read again just before every sleep entry, after the last STATUS1 read, and EXT0 waits for the other level; a stale level makes the watch blind to motion (the 32/64 mg bug): Task 10, `armedLevel` test via the development command.
3. A PWR press during a raise window (the 1.5 s stream) starts active mode at once and is not taken as a look or lost: Task 11, board check.
4. The back-off resets after a minute without a WoM wake, so a watch that stopped moving answers the next look at once: Task 9, test `backoffResetsAfterQuietMinute`.
5. A list with more values than fit opens scrolled so that the present value shows, also when it is the last: Task 2, test `firstVisibleKeepsLastInView`.

---

## Stage A: the list picker and the settings page

### Task 1: Switch, selector and chevron drawing

**Files:**
- Create: `main/Selection.h`, `main/Selection.cpp`
- Modify: `main/CMakeLists.txt` (sources)

**Interfaces:**
- Produces:
  - `lv_obj_t *Selection::createSwitch( lv_obj_t *parent, bool on )` and `void Selection::setSwitch( lv_obj_t *sw, bool on )`: a 60 x 32 px pill drawn in one `LV_EVENT_DRAW_MAIN` handler (green `0x3CD25A` with the knob right when on, grey `0x3C3C3C` with the knob left when off), not clickable itself (the row takes the tap).
  - `lv_obj_t *Selection::createSelector( lv_obj_t *parent, const char *left, const char *right, int chosen )` and `void Selection::setSelector( lv_obj_t *selector, int chosen )`: 124 x 36 px, the chosen half filled white with black text, the other grey text, font 26.
  - `lv_obj_t *Selection::createChevron( lv_obj_t *parent )`: a 10 x 18 px `>` of two 3 px grey lines.

- [ ] **Step 1:** Implement the three objects with their state in the object's user data (an int); the drawing reads it. No styles per object beyond `main/Styles.*`'s shared ones (the internal heap, CLAUDE.md).
- [ ] **Step 2:** Build: `idf.py build` → no warnings.
- [ ] **Step 3:** Commit with Task 3 (they are first seen there).

### Task 2: ListPicker

**Files:**
- Create: `main/ListPicker.h`, `main/ListPicker.cpp`, `tests/ListPickerTest.cpp`
- Modify: `tests/run_host_tests.sh` (build line before its run line), `main/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `static int ListPicker::firstVisible( int current, int count, int visibleRows )` (no LVGL: host-tested): the first row shown when the list opens, so that `current` is visible and, when possible, the second row from the top as in the launcher.
  - `typedef void ( *Chosen )( void *user, int index );`
  - `void ListPicker::open( lv_obj_t *parent, const char *title, const char *const *values, int count, int current, Chosen chosen, void *user )` (texts copied into a fixed buffer: up to 16 values of 23 bytes); `void ListPicker::close()` (no callback); `bool ListPicker::isOpen() const`.
  - `bool ListPicker::press( const char *name )` for development commands: `"pick <i>"`, `"cancel"`, `"scroll <px>"`.

- [ ] **Step 1: Write the failing test** `tests/ListPickerTest.cpp`, in the style of `tests/TallyTest.cpp`:

```cpp
check( "fitsAll", ListPicker::firstVisible( 3, 5, 6 ), 0 );
check( "currentSecondFromTop", ListPicker::firstVisible( 5, 12, 6 ), 4 );
check( "firstStaysAtTop", ListPicker::firstVisible( 0, 12, 6 ), 0 );
check( "firstVisibleKeepsLastInView", ListPicker::firstVisible( 11, 12, 6 ), 6 );
check( "outOfRangeCurrent", ListPicker::firstVisible( -1, 12, 6 ), 0 );
```

- [ ] **Step 2:** `sh tests/run_host_tests.sh` → FAIL (no `ListPicker.h`). Put `firstVisible` in a part of `ListPicker.cpp` the host build can compile (the LVGL part under `#ifndef LIST_PICKER_HOST`, as other modules keep LVGL out of the host build, or a small `main/ListPickerRules.cpp`).
- [ ] **Step 3:** Implement `firstVisible`, then the LVGL picker per the spec (mock F): an overlay over `parent` covering the screen; the title as a page name (font 26, the stacked pages' header look); a scrolling column (`LV_FLEX_FLOW_COLUMN`, momentum, no elastic ends) of 52 px rows between the title and an amber Cancel button; the present value with a white outline and a green drawn check; a `PageMarks::showScroll` mark at the right edge; scrolled to `firstVisible` on open.
- [ ] **Step 4:** `sh tests/run_host_tests.sh` → all pass.
- [ ] **Step 5:** Commit with Task 3.

### Task 3: The five-row settings page, new settings, portal

**Files:**
- Modify: `main/Settings.h`, `main/Settings.cpp`, `main/Display.h`, `main/Display.cpp`, `main/Language.h`, `main/Language.cpp`, `main/Portal.cpp`, `main/portal/index.html`, `main/portal/help.html`, `tools/portal_preview.py`, `main/main.cpp` (host command "B" routing to the picker), `CLAUDE.md`

**Interfaces:**
- Consumes: Task 1's `Selection::*`, Task 2's `ListPicker`.
- Produces: `Settings::RaiseWake` (key `"raise_wake"`, default 0, values 0 off, 1 low, 2 medium, 3 high; portal field `"raiseWake"`), `Settings::Wrist` (key `"wrist"`, default 0 left, 1 right; field `"wrist"`), appended after `TideInterval`. `static const Settings::Item s_pageItems[5] = { DisplayTimeout, AlwaysOnFace, NightMode, RaiseWake, Wrist }` replaces `Settings::PageItemCount` (removed; its four uses in `Display.cpp` loop over `s_pageItems`). `Display::m_picker` (a `ListPicker`).

- [ ] **Step 1:** Settings items and texts: `Language::RaiseRow` ("Raise" / "Bakınca"), `RaiseOff/Low/Medium/High` (Off, Low, Medium, High / Kapalı, Düşük, Orta, Yüksek), `WristRow` ("Wrist" / "Bilek"), `WristLeft/Right` (Left, Right / Sol, Sağ), `Cancel` ("Cancel" / "İptal"), `PartRaiseTest` ("Raise test" / "Bakınca deneme", the launcher's name of SettingsMoreRows from now on).
- [ ] **Step 1b:** Defaults for the least battery (the owner, 2026-11-23): Always-on off (`CONFIG_WATCH_ALWAYS_ON` default n in `main/Kconfig.projbuild`, and wherever `sdkconfig.defaults` or `configs/*` set it on purpose keep their value), RaiseWake off. Saved settings keep their values; the release notes say that new installs and a factory reset start without the always-on face.
- [ ] **Step 2:** The settings part: five rows of 66 px with 8 px gaps (mock E) in `SettingsRows`; Screen and Raise show the value and a chevron and open the picker (values from `Settings`' item info, texts formatted as the row shows them); Always-on and Night mode a switch (Night mode on = its auto value); Wrist a selector (a tap takes the other side). `SettingsMoreRows` is left empty here (Task 12 fills it). Language, On USB, Auto-off, Development and BOOT counter rows go; their values stay in the portal; Language's restart on change stays with the portal's save.
- [ ] **Step 2b:** `createRow`'s height (`s_rowHeight`, 96 px) becomes 66 px for every row it makes: besides the settings, the setup part's two rows (portal on/off, new password) and the reset row (the owner's scan of 2026-11-23: no other part uses the large rows; alarms, converter, lists and cycle settings have their own smaller rows). The setup part's portal row shows a switch (Task 4 uses the same helper).
- [ ] **Step 3:** The picker in `Display`: BOOT and the back chevron close it first (no change); the page swipe and the tile swipe stop while it is open (`updatePageSwipe`); a choice saves (`SaveSettings`) and redraws the row.
- [ ] **Step 4:** Portal: a "Motion" / "Hareket" box with Raise (select), Wrist (select) and Auto-off (moved from where it is); help.html's settings section lists what moved; `tools/portal_preview.py` sends the two new defaults and the new item count.
- [ ] **Step 5:** Build and host tests: `idf.py build` (no warnings), `sh tests/run_host_tests.sh` (FaceConfigTest reads `tools/portal_preview.py`) → pass.
- [ ] **Step 6: Board check:** flash; `python tools/screenshot.py --port <3C:DC> 14` and the picker open (`B open 0` via a development command added to the settings part) in both languages; compare with mock E and F; tap through on the watch: a choice saves and survives a reset (`Y`-free: reset with RTS and read the row); Cancel and BOOT change nothing. Portal preview: `tools/portal_preview.py --shot <scratchpad>/portal.png --language 1`.
- [ ] **Step 7:** CLAUDE.md: the settings page's rows, the picker, the moved settings. Commit Tasks 1-3: `git commit -m "Add a list picker and switches; keep five settings on the watch"`.

## Stage B: selections elsewhere

### Task 4: Switches and selectors on other pages

**Files:** `main/ClockPages.cpp` (each alarm's on/off, the countdown's Timer/Regatta title), `main/Display.cpp` (the setup part's portal row), `main/CycleParts.cpp`, `main/CyclePages.cpp` (the PIN row; its tap still opens the PIN entry), `main/NavParts.cpp` (the aiming title Dish/Panel).

- [ ] **Step 1:** Replace each on/off text with `Selection::createSwitch`/`setSwitch` and each two-way title with `createSelector`/`setSelector`; the taps and their development commands (`B regatta`, `B aim`, ...) keep working.
- [ ] **Step 2:** Build; host tests.
- [ ] **Step 3: Board check:** screenshots 3 (timer and `--views` 3-timer-2), 23 (alarms), 16 (setup), 39 (aiming), 49 (cycle settings) in both languages; nothing cut in Turkish.
- [ ] **Step 4:** Commit: "Show on/off as switches and two-way choices as selectors".

### Task 5: The list picker elsewhere

**Files:** `main/CyclePages.cpp`/`CycleParts.cpp` (adolescent mode: Off/On/Auto), `main/NavParts.cpp` (satellite; almanac body), `main/ObservingPages.cpp` (astrolabe mode), `main/OpticsParts.cpp` (eyepiece, with its magnification in the text; photo calculator).

- [ ] **Step 1:** Each tap that stepped a value opens the picker with the names (the astrolabe's mode keeps its title button, which now opens the list); the RTC-memory state and the development commands (`B satellite`, `B body`, `B mode`, `B eyepiece`, `B calc`, `B teen`) still step, so that screenshots and tests keep working.
- [ ] **Step 2:** Build; host tests.
- [ ] **Step 3: Board check:** screenshots of the parts and one open list each (`B open` development command per part), both languages; the satellite list (8 values) scrolls.
- [ ] **Step 4:** Commit: "Choose from a list on the cycle, aiming, almanac, astrolabe and optics parts". Refresh `docs/screenshots` and `site/` texts where these parts are described.

## Stage C: USB dimming

### Task 6: Dim after the display timeout while USB keeps active mode on

**Files:** `main/main.cpp` (`runActiveMode`), `main/Display.h/.cpp`

**Interfaces:** Produces `void Display::setIdleDim( bool dim )`: brightness to the always-on face's present level (`Settings::AodDayBrightness` or `AodNightBrightness` by `Corners::night` as the face uses) or back to `Settings::Brightness`; the torch and the QR code keep theirs (`updateBrightness` decides).

- [ ] **Step 1:** In `runActiveMode`, where USB stay-on resets `activeMs`, track the time since the last touch or host command; past the display timeout call `setIdleDim( true )`, at the next touch `setIdleDim( false )` (the touch only undims: it does not press what is under the finger? It does, as today: no new rule).
- [ ] **Step 2:** Build. **Board check:** `Y 4 1` (stay on), wait past the timeout: the panel dims (eye check, or `S 0` before and after shows the same picture, the brightness is the panel's); a touch brings it back.
- [ ] **Step 3:** Commit: "Dim the screen while USB keeps active mode on".

## Stage D: raise to wake

### Task 7: The right-wrist measurement (the owner)

- [ ] **Step 1:** The owner runs `python tools/guided_test.py raise` with the watch on the right wrist (the dominant hand), then once on the left wrist with Settings::Mirror on (`Y <mirror item> 1` first, put back after).
- [ ] **Step 2:** Convert the three logs into test data: `tools/make_raise_reference.py test-logs/<log> > tests/raise_<left|right|left_mirror>.csv` (columns `ms,x,y,z,step` where `step` is `look`, `move` or `still` from the prompts' labels; a new small script, plain Python). The data are accelerometer samples only.
- [ ] **Step 3:** Commit the script and the three CSV files.

### Task 8: RaiseDetect

**Files:** Create `main/RaiseDetect.h`, `main/RaiseDetect.cpp`, `tests/RaiseDetectTest.cpp`; modify `tests/run_host_tests.sh`.

**Interfaces:**
- Produces:
  - `struct RaiseDetect::Params { int womMg; int coneDeg; int holdMs; int firstBackoffS; };` and `static Params RaiseDetect::params( int sensitivity )` (1 low, 2 medium, 3 high): `{ 48, 20, 300, 4 }`, `{ 32, 25, 200, 2 }`, `{ 24, 30, 150, 1 }` (spec's table; the outer limit 45 degrees and the arming window 1500 ms are constants).
  - `void RaiseDetect::reset( int sensitivity, bool rightWrist, bool mirrored )`; `bool RaiseDetect::add( int64_t ms, const int16_t mg[3] )` (true once per look); `bool RaiseDetect::inside() const`; `void RaiseDetect::dial( int &x, int &y ) const` (the attitude in tenths of a degree in the look frame, for the test part's dot).
  - The look axis: 30 degrees from screen-up (z = -1 g) toward +x for the left wrist; the right wrist and Mirror as measured in Task 7 (spec: until measured, right wrist mirrors x, Mirror turns x and y).

- [ ] **Step 1: Write the failing test** reading the CSV files of Task 7 (as `tests/TideTest.cpp` reads its data; file paths as arguments in `run_host_tests.sh`):

```cpp
// Medium, each data set in its own arrangement: every look step with movement found,
// at most 1 detection in the other steps, each found within 3 s of the step's start.
check( "leftLooks", looksFound( leftData, 2, false, false ), lookSteps( leftData ) );
check( "leftFalse", falseDetections( leftData, 2, false, false ) <= 1, 1 );
check( "rightLooks", looksFound( rightData, 2, true, false ), lookSteps( rightData ) );
check( "mirrorLooks", looksFound( mirrorData, 2, false, true ), lookSteps( mirrorData ) );
// The wrong wrist finds (almost) nothing: the setting matters.
check( "wrongWristMisses", looksFound( leftData, 2, true, false ) <= 2, 1 );
// Sensitivity orders the false detections.
check( "lowNotMoreFalse", falseDetections( leftData, 1, false, false ) <= falseDetections( leftData, 3, false, false ), 1 );
check( "params", RaiseDetect::params( 2 ).womMg, 32 );
```

(`looksFound`, `falseDetections` and `lookSteps` are test helpers; a look step "with movement" is one whose samples change by more than 100 mg.)
- [ ] **Step 2:** Run → FAIL (no RaiseDetect).
- [ ] **Step 3:** Implement per the spec's detector (the prototype `raise_detect.py` in the research notes is the reference); integer or float math, no heap.
- [ ] **Step 4:** Run → pass; if the right-wrist or mirror data need another axis than the spec's guess, take the measured one and write it into the spec.
- [ ] **Step 5:** Commit: "Add the raise detector, tested on recorded wrist movements".

### Task 9: Back-off rule

**Files:** `main/RaiseDetect.h/.cpp` (a struct of its own), `tests/RaiseDetectTest.cpp`.

**Interfaces:** Produces `struct RaiseBackoff { int failures; int64_t quietSinceS; }` and `static int RaiseDetect::backoffSeconds( int failures, int sensitivity )` (0 failures: 0; then `firstBackoffS` doubled per further failure, at most 60), `static bool RaiseDetect::backoffResets( int64_t lastWomWakeS, int64_t nowS )` (true when at least 60 s passed without a WoM wake).

- [ ] **Step 1: Failing tests:**

```cpp
check( "noFailure", RaiseDetect::backoffSeconds( 0, 2 ), 0 );
check( "mediumFirst", RaiseDetect::backoffSeconds( 1, 2 ), 2 );
check( "mediumDoubles", RaiseDetect::backoffSeconds( 3, 2 ), 8 );
check( "capped", RaiseDetect::backoffSeconds( 9, 2 ), 60 );
check( "lowFirst", RaiseDetect::backoffSeconds( 1, 1 ), 4 );
check( "backoffResetsAfterQuietMinute", RaiseDetect::backoffResets( 1000, 1060 ), 1 );
check( "notBeforeAMinute", RaiseDetect::backoffResets( 1000, 1059 ), 0 );
```

- [ ] **Step 2:** Run → FAIL; implement; run → pass. Commit with Task 8 or on its own.

### Task 10: WoM in the product build

**Files:** `main/Motion.h/.cpp`, `main/DeepSleep.h/.cpp`, `main/main.cpp`, `main/Peripherals.*` (unchanged API: `holdSleepLines( true )` already keeps GPIO21).

**Interfaces:**
- Consumes: `Motion::armWakeOnMotion( uint8_t )`, `Motion::endWakeOnMotion()`, `Motion::readWakeStatus( bool & )` (exist), `DeepSleep::enter( timerUs, ext0Gpio, ext0Level )` (exists).
- Produces: `DeepSleep::Event::WakeMotion` (an EXT0 wake; `onBoot` tells it from WakeOther); `static int armedLevel()` in `main.cpp`: reads GPIO21 after the last STATUS1 read and returns the EXT0 level to wait for (the other one).

- [ ] **Step 1:** `Motion::stillTooLong()` callers: when WoM is armed, end it before the reading and arm it again after (`womArmed` kept in RTC memory).
- [ ] **Step 2:** Development command `"r"` (lowercase; the capitals are taken): prints GPIO21, STATUS1 and the EXT0 level `armedLevel()` would choose; check with the watch still and after a shake that the level is always the other one.
- [ ] **Step 3:** Build (dev, release, `configs/womwake`): no warnings. Commit.

### Task 11: Raise flows in always-on and the dark mode

**Files:** `main/main.cpp`, `main/AlwaysOn.h/.cpp` (a brightened draw), `main/EventLog.h/.cpp`.

**Interfaces:**
- Consumes: Tasks 8-10.
- Produces: `WakePurpose` values `WakeRaiseDark` (dark mode) and `WakeRaiseShown` (a look's face on show); `static void raiseWindow( i2c_master_bus_handle_t bus )` (stream up to 1.5 s at about 56 Hz into `RaiseDetect`, returns whether a look was found; a PWR level seen meanwhile returns at once into the PWR path); `EventLog` counts per always-on period: raise wakes, looks, back-offs.

- [ ] **Step 1:** Sleep entries: with RaiseWake on, every always-on sleep entry and every dark sleep entry arms EXT0 at `armedLevel()` unless the back-off holds (`RaiseDetect::backoffSeconds`, state in RTC memory); `enterAlwaysOn` with Always-on off and Raise on goes to the dark sleep (panel to deep standby as `enterPendingSleep` does, ALDO2 off, a timer for the motion check every `CONFIG_WATCH_MOTION_CHECK_MIN`) instead of `powerOff`; Auto-off and the battery limit still power off from there.
- [ ] **Step 2:** The WakeMotion path: `raiseWindow`; a look: dark mode draws the always-on face (the panel opened as an always-on wake does) at `Settings::Brightness`, always-on raises the panel's brightness to `Settings::Brightness`; either holds for `Settings::DisplayTimeout` seconds (a timer wake), then dark again or dim again. No look: back-off one more failure. A quiet minute resets the back-off.
- [ ] **Step 3: Board checks** (the owner wearing the watch; development build with the event log):
  - Always-on on, Raise Medium: a look brightens the face within about 1 s of the arm stopping; lowering the arm dims it after the timeout; typing for a minute leaves the face dim (event log: back-offs grow, no look).
  - Always-on off, Raise Medium: the screen is dark; a look shows the face; PWR still starts active mode; a PWR press during a raise window starts active mode at once.
  - Left on the desk: powers off after Auto-off (`configs/motionquick` for a 3 min check).
- [ ] **Step 4:** Meter readings (the owner, CLAUDE.md "Power evaluation"): dark mode between wakes, always-on with Raise on against off; recorded in `docs/hardware.md` as measured currents.
- [ ] **Step 5:** CLAUDE.md ("Power Management Rules": the deep-sleep wake sources now include EXT0 on GPIO21 with Raise on; the dark mode; "Motion does not wake the watch" rewritten), `docs/hardware.md`. Commit: "Wake on a raised wrist: the always-on face brightened or out of the dark".

### Task 12: The raise test part

**Files:** Create `main/RaiseTestPart.h`, `main/RaiseTestPart.cpp`; modify `main/Display.*` (build it into `SettingsMoreRows`, stream while shown as `updateBrightness` does for the level), `main/Language.*`.

**Interfaces:** Consumes `RaiseDetect`, `ListPicker`, `Motion::setStreaming/readLatest`. Produces `void RaiseTestPart::build( lv_obj_t *part, Settings &settings, Motion *motion, ListPicker &picker )`, `void RaiseTestPart::setShown( bool shown )`, `bool RaiseTestPart::press( const char *name )` (`"sens"` opens the picker).

- [ ] **Step 1:** Mock G: the title button "Sensitivity: Medium" / "Hassasiyet: Orta" opens the picker (Off, Low, Medium, High; saved at once); the dial (screen-up "+" at the centre, the cone ring green while `inside()`, the 45-degree limit dashed, the dot from `dial()`), the line "Raise your wrist, look" / "Bileğini kaldır, bak" or "Found (n)" / "Algılandı (n)" in green, the hint "white dot: the watch's attitude" / "beyaz nokta: saatin duruşu". 25 updates a second like the level; the accelerometer off when the part, the page or active mode ends.
- [ ] **Step 2:** Build; host tests. **Board check:** screenshot (`S` of the part) both languages; the owner tries it on both wrists with the Wrist setting.
- [ ] **Step 3:** Commit; screenshots, `site/` (the settings and the new part's notes, `since: 'v0.0.11'`), help.html's raise section.

---

Self-review notes: the spec's "show the always-on face at active brightness" for both raise modes is this plan's reading of "brightened" (always-on) and "shown" (dark): Task 11 step 2; the spec's sensitivity table is Task 8's `params`; the right-wrist axis waits for Task 7 and is checked by `rightLooks` and `wrongWristMisses`.
