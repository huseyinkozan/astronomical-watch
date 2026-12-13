# Raise to wake, a simpler settings page and a list picker (design, 2026-11-23)

The owner's requests of 2026-11-23, agreed in the conversation of that day; mock-ups in
`2026-11-23-raise-wake/` (`mock2.py`: E settings, F list, G motion test). Research notes:
`research/raise-to-wake-survey.md` (not in git): other watches, the measurements, the prototype.

## Intent

- Show the time when the wearer raises the wrist and looks, as most watches do (the always-on
  face, brightened or out of the dark; the face pages stay on PWR), without giving up the
  battery's priority: off by default, a sensitivity the wearer
  picks by trying it, a back-off that stops a walk or typing from keeping the CPU awake.
- Keep on the watch only the settings changed during the day; the rest live in the portal.
- One list picker for every choice among several named values, instead of a tap that steps
  through values the wearer cannot see.
- Less burn-in while USB keeps active mode on (development).

Non-goals: raise-to-wake from off mode (the AXP2101 powers the IMU off; a watch left on the desk
for 30 min powers off and waits for PWR, accepted by the owner), a gyroscope, a sleep-on-lower
gesture, tap-to-wake.

## Facts it builds on (docs/hardware.md, section QMI8658)

- WoM (low power 21 Hz) toggles INT1 at each event; a STATUS1 read does not reset it. The wake is
  EXT0 on GPIO21 at the level opposite to INT1's present one (validated, `configs/womwake`).
- WoM survives ESP32 resets and stops the data output; the watch ends it once after each reset.
- On a desk left alone 32 and 64 mg gave no false wake (2 min each); every raise and lowering
  fires 15-30 events at 32 mg; typing and walking fire hundreds in 30 s.
- On the wrist (left, the owner's non-dominant hand): a look has gravity 12-39 degrees from
  screen-up toward +x; a forearm on the desk or typing tilts toward -x. The prototype (look axis
  30 degrees toward +x, cone 25 degrees, still 200 ms, outside 45 degrees within 1.5 s before)
  found every look made and gave one false detection in 4 min of varied movement.

## Defaults

For the least battery (the owner, 2026-11-23): Always-on off (a change from today's default on)
and Raise off; the wearer turns either on. The look's display time is the existing display
timeout (default 10 s). Saved settings keep their values.

## The settings page (mock E)

One part of four rows (66 px, 8 px apart), in this order (mock E has a fifth, Wrist, removed on
2026-12-13: both wrists have the same look axis):

| Row | Values | Look |
|---|---|---|
| Screen (DisplayTimeout) | 5, 10, 20, 30, 60 s | value and a chevron: opens the list |
| Always-on (AlwaysOnFace) | off, on | a switch (green, knob right: on) |
| Night mode (NightMode) | off, auto | a switch (on: auto) |
| Raise (RaiseWake, new) | Off, Low, Medium, High | value and a chevron: list |

Language, On USB, Auto-off, Development mode and the BOOT counter leave the watch and stay in the
portal. The rows are listed explicitly (an array of `Settings::Item`), no longer "the items before
UtcOffset". A change still saves at once (`Display::SaveSettings`); Language's restart moves with
it to the portal's save. The chevron and the list's mark are drawn with lines (the watch font has
neither character). Turkish row names fit the width ("Bakınca" for Raise).

The settings page's second part (SettingsMoreRows, its number kept for the saved orders) becomes
the motion test part (mock G); the launcher names it "Raise test" / "Bakınca deneme".

The rows made by `Display::createRow` (the settings, the setup part's two rows, the reset row)
all become 66 px high; no other part uses the large rows.

## The list picker (mock F)

A class of its own (`ListPicker`), opened over the shown part: the setting's name at the top as
the page name, under it the values as rows (52 px), the present one with a white outline and a
green check, and a Cancel button (amber) at the bottom. The rows between the name and Cancel
scroll with momentum when they do not fit, as the launcher's list does (no count limit), with a
scroll mark at the right edge; the list opens scrolled so that the present value shows. A tap on
a value chooses it, closes the list and reports it to the owner of the list (a callback with the
index); Cancel, the back chevron and BOOT close it without a change. While it shows, the page's
vertical swipe and the tile swipe stop. Values are given as texts (built by the caller in the
watch's language).

Used first by the settings rows above, then (a second step, the owner's table of 2026-11-23) by
the cycle settings' adolescent mode, the aiming part's satellite, the almanac's body, the
astrolabe's mode, and possibly the eyepiece and the photo calculator. The torch, the converter's
kind, the level's mode, the metronome's beats, the polar flip, the regatta and dish/panel keep
their tap.

## Raise to wake

Settings: `RaiseWake` 0 off (default), 1 low, 2 medium, 3 high, on the watch and in the portal (a "Motion" box with Auto-off).

What a look shows depends on the existing Always-on setting (the owner, 2026-11-23); active mode
(the face pages) starts only with PWR, as today:

| Always-on | Raise | Behaviour |
|---|---|---|
| off | off | as today: active mode ends in off mode (AXP2101 power-off, about 40 uA) |
| off | on | dark: deep sleep with the panel off and WoM armed; a look shows the always-on face for the display timeout, then dark again; no minute wakes while dark |
| on | off | as today: the dim always-on face |
| on | on | the dim always-on face; a look raises its brightness to active mode's for the display timeout |

The dark mode costs the deep-sleep floor (about 1.2 mA measured, runs H and R) instead of off
mode's 40 uA; the wearer chooses it by turning Raise on. The no-motion power-off (Auto-off) applies
to both raise modes. WoM is armed at each sleep entry with GPIO21 as an EXT0 wake at the level
opposite to INT1's; the motion check (every 10 min, `Motion::stillTooLong`) ends WoM, takes its
reading and arms WoM again. An EXT0 wake:

1. stream the accelerometer (about 56 Hz) for up to 1.5 s and feed the detector;
2. a look: the face is drawn (dark mode) or brightened (always-on), held for the display timeout,
   then dark or dim again (a timer wake);
   the motion wake counts as the movement before the look (the boot would hide it);
3. no look: the screen is left as it is, WoM stays armed, and the next sleep leaves EXT0 out for a
   back-off: 2 s after the first failed window, doubling after each further one, at most 60 s;
   a look, a PWR press or a minute without any WoM wake resets it. The minute timer of
   always-on goes on meanwhile.

The detector (`RaiseDetect`, plain C++, host-tested against the recorded `raise` log as test data
in `tests/`): gravity from the samples; the look axis 30 degrees from screen-up toward +x for the
left wrist; a look is "inside the cone and still for the hold time, after being outside the outer
limit within 1.5 s". Sensitivity sets (provisional, to be checked with the right-wrist run):

| | WoM threshold | cone | hold | first back-off |
|---|---|---|---|---|
| Low | 48 mg | 20 degrees | 300 ms | 4 s |
| Medium | 32 mg | 25 degrees | 200 ms | 2 s |
| High | 24 mg | 30 degrees | 150 ms | 1 s |

Measured on 2026-12-13 (the guided test `raise` on the right wrist, `tests/raise_right.csv`): the
right wrist has the same look axis as the left, 2-9 degrees from it in every look, because the
watch is read upright on both; only y (along the forearm) changes its sign, and the detector does
not depend on it. So the detector takes no wrist. With Settings::Mirror 3 (the picture turned 180
degrees, the watch worn the other way round) x and y change their signs: computed from the
recordings, not measured (the owner's choice).

The motion test part (mock G): while it shows the accelerometer streams (as the spirit level) and
runs the same detector with the chosen sensitivity: the dial shows screen-up at the
centre, the cone as a ring (green while a look is found), the outer limit dashed and the present
attitude as a dot; under it "Raise your wrist, look" or "Found (n)". Its title button names the
sensitivity and opens the list picker for it (saved at once).

Power, to be measured with the meter before calling it low-power: the IMU in low-power WoM (about
42 uA at 1.8 V by the datasheet against 6 uA powered down), the ESP32's RTC peripherals kept on for
EXT0, the wakes themselves (about 0.3 s boot and up to 1.5 s of streaming each).

## USB: dim instead of staying bright

With On USB set to stay on, active mode does not end; after the display timeout without a touch
the brightness drops to the always-on face's present level (day or night), a touch brings it
back. The red night mode and the torch keep their own rules.

## Switches and two-part selectors elsewhere (the owner's review of the scan, 2026-11-23)

One drawing helper for both, used by: the settings rows Always-on and Night mode (its two values
Off and Auto: on = Auto) as switches; each alarm's on/off on the clock
page's Alarms part, the setup portal's on/off on the setup part and the cycle settings' PIN row
(its tap still opens the PIN entry) as switches; the countdown's Timer/Regatta title and the aiming
part's Dish/Panel title as selectors. The polar reticle's flip and the calculator's DEG/RAD keep
their look. With the list picker's second step this is the "selection" step after the settings.

## Left to the builder

The row and list geometry within the mock-ups, the texts in both languages (short enough for the
rows), the event log entries (raise wakes and false windows per always-on period, for the battery
evaluation), the portal's layout of the new box, development commands for the picker and the
detector, the screenshots and the site's texts.
