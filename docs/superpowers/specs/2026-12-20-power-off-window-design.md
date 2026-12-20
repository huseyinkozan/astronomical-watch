# Power-off window and power sounds (short design, 2026-12-20)

## Why

Holding PWR for 6 s gave no sign that the watch was about to go off, or that it had. With always-on and
Raise off and no alarm set it did not even stay off: the press ended active mode with a power-off, and the key,
still held, switched the watch on again (event log, docs/hardware.md).

## Goals, non-goals

- Goal: holding the key shows what will happen and how long it takes; releasing it cancels.
- Goal: a sound tells power-on and power-off apart without looking: three rising notes, the same falling.
- Goal: with an alarm set, the window says that it will not ring.
- Non-goal: sounds at wakes, at the display timeout or at the battery limit.

## Approaches

1. A bar in a box, like the brightness window.
2. **A ring round the power symbol (chosen by the owner).** Understood without reading, and not mistaken for
   the brightness window.

## Decisions

- The window comes after 1 s (2 s for the press that woke the watch), the ring is full at 4.5 s.
- The AXP2101's own cut-off at 6 s stays as it is: it also works when the firmware hangs.
- C6, E6, G6 (1047 to 1568 Hz, the speaker's loudest region) at the alarm's lowest level (-18 dB). From six families the
  owner chose a small bell for them and a marimba phrase for the alarm (`main/Melody.*`, computed on the watch). A sound
  for taps (about 20 mA while the codec and amplifier are on) and a level setting were dropped.
- One setting for both sounds, on by default, in the portal: the watch's page keeps only what changes by day.
