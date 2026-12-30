# Power Modes and Power Evaluation

How the watch saves the battery: its modes, wake sources and limits, the runtime flow, and how consumption is
measured. The measurements themselves are in `docs/hardware.md`.

## Rules and modes

- Bluetooth stays disabled. GPS is not used. Wi-Fi runs only for the internet updates (`docs/internet.md`; off by
  default, a few seconds every 3 to 24 hours, not below 20 % battery; an estimate, not measured: about 0.15 mAh for 5 s at
  100 mA) and for the setup portal: started by the user on the watch, on battery or USB power, for a limited time (a soft AP draws roughly 100–150 mA, so a 5 min setup
  costs about 6–8 % of the cell, which is labelled 400 mAh but behaves like about 150 mAh (docs/hardware.md,
  run R); an estimate).
- The watch has three modes, and a variant of off while an alarm is pending:
  - **Active**: display on, touch and pages. The PWR key enters it from the other two modes. After the display
    timeout without interaction (default 10 s; user-selectable 5, 10, 20, 30, 60 s) the watch goes to
    always-on, or straight to off when always-on is disabled in the settings. A PWR press in active mode does
    the same at once. Touch cannot wake the watch (GPIO38). A touch reported as pressed without a break for 60
    s ends active mode too (a stuck touch controller would keep the display on until the battery is flat).
    While the torch (tools page) shows, its own 2 min auto-off replaces the display timeout (a tap restarts
    it), and at 0:00 active mode ends as at a timeout; so does the running metronome, up to 10 min after the
    last tap on its part (`Display::toolSecondsLeft`).
  - **Always-on**: the panel keeps showing a dim, minimal face from its own memory while the ESP32 is in deep
    sleep; a timer wake once per minute updates it. At wide intervals (default every 10 min) the accelerometer
    is sampled once; when the watch has not moved for a while (default 30 min) it powers off. Shift the face
    by a few pixels each minute against AMOLED burn-in.
  - **Always-on with Raise** (`main/RaiseWake.*`, `alwaysOnTick` in `main.cpp`; off by default; design
    `docs/superpowers/specs/2026-12-17-raise-nomotion-design.md`): two phases on INT1 (GPIO21). In the motion
    phase the QMI8658's wake-on-motion (48/32/24 mg by sensitivity) wakes the ESP32; it then arms the No-Motion
    engine (low power 21 Hz, 62.5 mg, 6 samples) and sleeps again at once. In the still phase the engine wakes
    it when the wrist has been still for about 0.29 s; one reading inside the sensitivity's cone (20/25/30
    degrees around `RaiseDetect`'s look axis) is a look, which brightens the always-on face to active mode's
    level for the display timeout; otherwise wake-on-motion again. The still phase never stays armed at rest:
    a still watch would wake every 0.3 s (docs/hardware.md). No back-off. A still wake counts only with STATUS1
    bit6 (the engine's still flag), and a No-Motion engine that cannot be armed falls back to wake-on-motion. With the always-on face off this is
    the **dark mode**: the panel in deep standby and ALDO2 off, the face only for a look, the motion and battery
    checks every 10 min; it powers off as always-on does. Only one engine is armed at a time, and it must end
    (`RaiseWake::disarm`) before any other accelerometer reading. By the meter the dark mode draws
    1.4 mA at rest, against 4.3 mA of always-on, both before the codec's suspend at power-on (`suspendCodec`), which took
    0.5 mA off the alarm sleep (1.4 to 0.9 mA); the average while worn is not measured. The event log counts the wakes (motion and still) and looks. Worn, the watch wakes about once a
    second, so the debug ring in RTC memory keeps only the last 160 looks (with their angle) and PWR presses;
    a software power-off saves it to flash (`RaiseWake::printWindows`, read by `tools/read_events.py`;
    `docs/development.md`). Each PWR wake from always-on with Raise adds a mark, with whether a look had lit
    the face and the angle and age of the two still wakes before it: the owner presses PWR at each look, so
    that misses show and why (BOOT cannot wake: EXT1 has one level for all its pins
    on the S3, and EXT0 is INT1's).
  - **Off**: the ESP32 powers the AXP2101 off (REG10 bit0). Every rail except RTCLDO is off (about 40 µA; the
    PCF85063 keeps time on VCC-RTC) and ESP32 RTC memory is lost, so settings live in NVS. The AXP2101 watches
    the PWR key and powers the watch on into active mode. The press must last at least 512 ms (REG27 ONLEVEL,
    kept while a battery is present), so a brief touch does not switch the watch on. Validated on the board,
    the PCF85063 keeping time and charging in the off state included (docs/hardware.md).
    **PWR held** in active mode powers the watch off whatever the settings (`runActiveMode`, `main/PowerOffWindow.*`;
    design `docs/superpowers/specs/2026-12-20-power-off-window-design.md`): after 1 s a ring fills, releasing the
    key cancels, at 4.5 s the falling sound plays and the watch is off once the key is released. The order is
    tight: the sound and the event log must end before the AXP2101 cuts the power itself at 6 s. A short press
    therefore acts at its release. `powerOff` always waits for the release, because a key still held switches the
    AXP2101 on again. No alarm rings from off; the window says so while one is set. The rising sound plays only at
    a real power-on (`ESP_RST_POWERON`), not at a wake; both have one setting, in the portal (`Settings::PowerSound`).
  - **Alarm pending**: while an alarm or countdown is set, the watch does not power off: nothing on the board
    can power the AXP2101 on at a set time (the PCF85063 INT reaches only GPIO39, which cannot wake from deep
    sleep either). Instead the ESP32 deep-sleeps with one timer wake for the next alarm, waking a little early
    (2 s and 0.2 % of the sleep) to re-read the PCF85063 because the internal RC timer drifts, and at least
    once an hour to read the battery. Every power-off but the battery floor becomes this sleep without the
    face: a wake 0.5 s later puts the panel to deep standby (`Panel::sleep`) and cuts ALDO2. In always-on the
    minute wake checks the due times and ends always-on for them. The due times are planned in active mode and
    kept in RTC memory (`main.cpp`, `s_plan`); the ones rung or skipped in RTC_NOINIT memory, so that a reset
    in the alarm minute neither loses nor repeats it.
  - **Battery limit**: at 10 % or less on battery the watch powers off instead of entering or keeping
    always-on, so that the cell keeps the RTC running for days (off state about 40 µA, about 1 mAh a day; an
    estimate). VBAT must also be at most 3.65 V, because the gauge reads too low for a while after a power
    cycle; VBAT at most 3.45 V alone is enough, for a gauge that stays high (`main/BatteryLimit.*`,
    host-tested). Below that the AXP2101 powers itself off at VSYS 3.0 V (REG24, set at each active start)
    should the firmware never get there. The PWR key still starts active mode, and the watch powers off again
    when it ends. The battery gauge shows red at the limit. Battery-log builds ignore the limit. With an alarm
    pending the watch goes on below the limit without the face, down to 2 % with VBAT at most 3.50 V (or VBAT
    at most 3.40 V), then powers off (the owner, 2026-11-14: the RTC must keep its time).
- Always-on must use the lowest-power approach the panel allows (low brightness, few lit pixels, idle or
  partial mode where they help), never a CPU that stays awake. Do not call any mode low-power without evidence
  from the board (see "Power evaluation").
- Deep-sleep wake sources: the PWR key (GPIO10, active high, EXT1), the minute timer in always-on and the
  alarm timer while an alarm is pending. In off mode the AXP2101 itself powers the watch on from the PWR key.
  With Raise on (Settings::RaiseWake), the QMI8658's wake-on-motion wakes it too in always-on (INT1 on GPIO21,
  EXT0, at the level opposite to the present one: INT1 only toggles); otherwise the QMI8658 is powered down
  between motion checks (and in active mode except while the spirit level, the alidade or the raise test
  shows). Touch (GPIO38) and the RTC interrupt (GPIO39) cannot wake from deep sleep. A board whose PWR line
  lacks its pull-up resistor (R11) is found by the AXP2101's key flags in active mode and gets the internal
  pull-up from then on (docs/hardware.md). A PWR wake from always-on or the alarm sleep that the AXP2101 did
  not latch as a press (REG49 bit1) while the key is up is a pulse on GPIO10 alone: the watch goes back to
  that sleep without the display (seen on another project's board, not on ours).
- Avoid periodic wakeups and background tasks unless they provide a necessary function.
- Settings are persistent, simple and limited to meaningful user-facing trade-offs.

## Runtime flow

Intended runtime flow: wake → initialise only what is needed → read time from the RTC → by wake source:
- PWR key: active mode → update astronomy data when required → render → handle touch → after the timeout draw
  the always-on face and dim the panel.
- Motion (Raise on): look for a raised wrist; show or brighten the always-on face, else sleep on.
- Minute timer: update the always-on face; when due, check motion and power off if the watch has not moved.
- Alarm timer: re-read the time; when an alarm is due, ring and show it, otherwise sleep the remaining
  seconds.

Then deep sleep with the minute timer (always-on) or the alarm timer (alarm pending), or power off through the
AXP2101 (off mode).

## Power evaluation

The AXP2101 cannot measure battery current. The owner has a meter (Mastech MY64, DC ranges 2,
20 and 200 mA) that measures it in series with the battery's + lead, with a clip lead bridging
the meter while the watch boots or wakes (docs/hardware.md, "Battery current measured with a
meter"). The owner connects it; ask for a reading of a steady state: off, always-on between
the minute wakes, active mode. It cannot follow the wakes themselves (a few hundred ms at tens
of milliamps), so on-board data stay in use for averages over time:

- Wake statistics kept in RTC memory: wakes per source, awake time per wake
  (`esp_timer`), refused sleep entries.
- Battery voltage and gauge percentage logged over long runs on battery only (USB charges the battery).
- An energy budget from the measured currents, datasheet values and the measured awake time.

Report meter readings as measured currents; slopes and budgets as estimates.

Battery drain runs use separate builds, so the committed `sdkconfig` stays unchanged
(`configs/battery` enables the timer log; add `configs/noquiesce` for a baseline run):

```bash
idf.py -B build-battery -D SDKCONFIG=build-battery/sdkconfig \
       -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;configs/battery" build flash
```

Power-cycle the watch (hold PWR 6 s, then press) so that the log and all chips start from their
power-on state, unplug USB for the run, then plug it in and read the log with
`python tools/guided_test.py battery` (this test does not reset the board).
