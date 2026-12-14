---
name: hardware-work
description: Documentation-first steps for hardware work on the watch. Use before implementing, changing or debugging a peripheral, a register, a driver, sleep, wake or power behaviour (AXP2101, PCF85063, QMI8658, CO5300, FT3168, ES8311, deep sleep).
---

# Hardware work: documentation first

**Read the part's sections of `docs/hardware.md` before any hardware work.** The file is about 100 KB: list its
headings (`grep -n '^#' docs/hardware.md`), then read only the sections of the part, its pins (section 1) and the
open questions that name it; search the rest with `grep`. It records what is proven by the schematic,
the datasheets, reference software and measurements on this board, and what is still unknown.
Local copies of the datasheets, the Waveshare repositories, SensorLib and XPowersLib may be available
through the additional directories in `.claude/settings.local.json`; prefer them over web fetches.

Before implementing or debugging a peripheral or low-power feature:

1. Check the schematic: pins, interrupts, buses, pull-ups, power rails, shared signals.
2. Read the relevant datasheet sections: register semantics, state transitions, interrupt
   acknowledgement, timing, low-power behaviour.
3. Inspect the BSP, installed components and reference code for this exact board.
4. Compare the three views; record facts, assumptions, contradictions and open questions.
5. Write the smallest possible validator, only for the open questions.
6. Test on the board and record the measured result.
7. Update `docs/hardware.md` (and `CLAUDE.md` or `docs/power.md` if a rule changes).

Do not use trial-and-error register changes as the first debugging method. Do not copy register
values from examples without decoding them for this device, mode and wiring. When the datasheet and
the observed behaviour disagree, keep both and design a focused test.

Do not tune the motion-check threshold or interval without a hardware measurement that justifies
the change.
