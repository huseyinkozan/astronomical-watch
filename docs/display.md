# Display, LVGL and Memory

Starting the panel, brightness, the red night mode, how pages are built and the visible area.

## Starting the panel and LVGL

Always-on wakes never start the BSP display (it resets the panel and would blank the image); they open the
panel directly, redraw only what changed and hold the panel pins again (`main/Panel.*`, `main/AlwaysOn.*`).
Active mode starts LVGL in `main/Display.cpp`, not with `bsp_display_start()`: the BSP adds the QSPI panel as
an RGB panel, so LVGL draws into the buffer while it is still being sent (docs/hardware.md, Display). It opens
the panel with `Panel::openForLvgl`, not `bsp_display_new()`, whose last init command sets full brightness and
flashed the old always-on image; the panel stays dark until LVGL's first frame. LVGL renders only in its own
task (the main task's stack overflows), and allocates from the ESP-IDF heap, which is in
PSRAM; its draw buffers must stay in internal RAM (`buff_dma`, docs/hardware.md, PSRAM).

## Brightness and mirroring

Brightness: active mode has one level, the always-on face one by day and one by night, switched at sunrise and
sunset (`Corners::night`; no light sensor on the board). A long press on the watch face shows both levels it
can set, the active one with a vertical bar and the always-on one of the moment with a horizontal bar; the
first 20 px of the drag choose one and hide the other. The portal sets all three. A PWR press while that drag
is held (its direction chosen) mirrors the picture along it instead of ending active mode (Settings::Mirror,
also in the portal; both directions turn it around): the panel's own MADCTL bits, the touch points mirrored to
match (docs/hardware.md, Display).

## The turned picture (a build variant)

For the new case (`docs/case.md`) the picture lies along the arm, 502 x 410. The owner's choice (2026-12-26): a build
of its own with its own install file (`configs/landscape`, `CONFIG_WATCH_LANDSCAPE`), not a setting; the upright
build stays as it is.

```bash
idf.py -B build-turned -D SDKCONFIG=build-turned/sdkconfig \
       -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;configs/landscape" build
```

- The panel cannot swap its axes (MADCTL has only MX and MY), so the picture is turned in software: LVGL's display
  rotation band by band in active mode, `Panel::draw` on the always-on face. Picture (x, y) is panel (y, 501 - x).
  A swipe's frame takes 116 ms instead of 109 (development build at -O2), and the heap was 10 KB
  smaller, 8 of them the always-on turning buffer, now taken only at its first draw.
- `lv_display_set_rotation` needs the LVGL lock: without it the start crashed now and then.
- The build has a project name of its own, `astronomical_watch_landscape` (`CMakeLists.txt`): its files carry it, and
  the portal refuses the other build's image, in released versions too, as it compares the names. Changing between
  the two needs USB (`idf.py flash` keeps the settings).
- 270 degrees (the strap the other way round) is the turned build with Settings::Mirror 3; no option of its own. The
  mirror setting stays in the picture's terms, `applyMirror` swaps the panel's bits.
- `Motion` gives its readings in the picture's axes, so Raise, the level and the sights need to know nothing of it.
- The face page's texts keep their slots; only the default faces have fewer of them.
- Pages: a part keeps its 410 px width as a column in the middle (`StackPage::PartWidth`); heights that differ are
  written as `Screen::fit( upright, turned )`. The keypad's keys are 50 px high instead of 58, the tables' rows 34
  apart instead of 38; the converter's hint and the astrolabe's are left out. The cycle page draws on the whole
  screen, its shared places in `CycleLayout.h`, the spiral on the left and its texts on the right.
- A new page or part is checked in both builds.

## Red night mode

Red night mode (Settings::NightMode, Auto by default, on the settings page and in the portal): from civil dusk
to civil dawn (the Sun below -6 degrees, `Corners::dark`, its events kept with the always-on face) everything
is shown in red of the same brightness, so that the eye stays used to the dark; never without a location.
Active mode converts each band just before it is sent (`NightRed`, host-tested, after the night palette of
mkvesala/ESP32-Waveshare-SkippersWatch, MIT), except while the Wi-Fi QR code shows; the always-on face draws
every lit pixel in idle-mode red. Development command "I 1" forces it on, "I 0" back to the setting.

## Building pages and memory

Only the watch face and the launcher are built at a PWR wake; the opened page is built when the launcher is
shown and freed at the face, and only one stacked page is built at a time (`Display::keepPages`, `ensureApp`;
a page's values, timers and part survive its objects): a glance at the time built 1.6 s of pages before the
lazy build, and the built pages left too little heap for the portal's Wi-Fi. Their tables are one object per
part (`main/TablePart.*`) and repeated looks share their styles (`main/Styles.*`), so that the internal heap
stays free (docs/hardware.md).

## Visible area

Large dark-grey areas shimmer on this panel; use black with outlines. The panel hides each corner outside a
quarter circle of about 120 px radius (docs/hardware.md, Visible area); keep content inside it.
