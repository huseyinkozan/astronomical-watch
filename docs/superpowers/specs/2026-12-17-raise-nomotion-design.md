# Raise to wake with the No-Motion engine (short design, 2026-12-17)

## Why

On the wrist the present Raise is blind most of the time: a motion window without a look starts a
back-off of 2 to 60 s, and a worn, walking watch moves at almost any moment, so the rest stays at
60 s and motion is seen in about 1.6 s of every 62 s (docs/hardware.md, "Raise to wake in the
product"). All nine looks the owner made in that recording fell into a rest.

The QMI8658A's No-Motion engine tells when the wrist becomes still, from deep sleep through INT1:
worn, 3 of 3 looks woke inside the medium cone 1.9-3.2 s after the prompt, walking gave no wake in
the cone (docs/hardware.md, "No-Motion engine").

## Goals, non-goals

- Goal: a look is found whenever it comes, also while walking; no back-off.
- Goal: the owner wears it for a day, presses PWR at each look, and the window log tells hits and
  misses afterwards.
- Non-goal: a new screen or setting; the sensitivity setting keeps its three values.
- Anti-goal: a still watch outside the cone must not keep the ESP32 awake (No-Motion pulses every
  44 ms while still: a wake every 0.3 s).

## Approaches

1. **WoM, then No-Motion, then one reading (chosen by the owner).** A motion wake arms No-Motion and
   sleeps; the still wake takes one reading: a look inside the cone, else back to WoM.
2. The present window with a shorter back-off cap: simulated, it finds more looks but keeps the
   ESP32 awake 15-23 % more of the time, and still misses looks within a rest.
3. No-Motion alone, always armed: a still watch would wake every 0.3 s.

## Design

- Two phases in RTC memory: **motion** (WoM armed, EXT0 on the level opposite INT1's, as today)
  and **still** (No-Motion armed: low power 21 Hz, threshold byte 0x02 = 62.5 mg, 6 samples, EXT0
  on INT1 HIGH).
- Motion wake in the motion phase: end WoM (DS 12.6), arm No-Motion, take one reading for the log,
  sleep in the still phase.
- Wake in the still phase: one reading. Inside the sensitivity's cone (20/25/30 degrees,
  RaiseDetect's look axis): a look, the face brightened as today. Otherwise: end No-Motion, arm
  WoM, sleep in the motion phase.
- After a look the face shows for its time without motion wakes (as today); then the motion phase.
- The back-off goes; the WoM threshold per sensitivity stays (48/32/24 mg).
- Changing engines: the other one is ended first; CTRL8 is cleared before WoM is armed.
- The window log (160 entries, "r") records each wake: phase, angle of the reading, result; PWR
  marks stay.
- Worn on a release build (no USB wait at PWR wakes).

## Left to the builder

- Whether RaiseDetect's back-off functions and tests go or stay unused.
- The log's field layout, and tools/read_events.py's reading of it.
