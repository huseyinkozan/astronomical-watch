# Raise with the No-Motion engine Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Raise finds a look by a still wake inside the cone, with no back-off.

**Architecture:** `RaiseWake` keeps a phase in RTC memory: motion (WoM armed) or still (No-Motion
armed). A WoM wake switches to still; a still wake takes one reading: a look inside the cone, else
back to motion. `RaiseDetect` gives the angle to the look axis.

**Tech Stack:** ESP-IDF v6.1, C++17, host tests with g++ (`sh tests/run_host_tests.sh`).

**Spec:** `docs/superpowers/specs/2026-12-17-raise-nomotion-design.md`

## Global Constraints

- No-Motion: CTRL2 `0x0D` (low power 21 Hz), threshold byte `0x02` (62.5 mg), window 6 samples.
- WoM threshold per sensitivity stays 48/32/24 mg; cone 20/25/30 degrees (`RaiseDetect::params`).
- One engine at a time: the other ended first; CTRL8 cleared before WoM is armed.
- No back-off; the window log keeps 160 entries in RTC memory and its PWR marks.
- Project code style (CLAUDE.md); product code never aborts on an I2C error.

## Review Focus

- A failed arm (I2C error): the watch still sleeps with the timer and PWR, and tries again at the next sleep.
- The motion check's reading (`checkDue`) in the still phase: both engines must be off for it, then the phase re-arms.
- A look while the still phase is armed: No-Motion ended at the look, so the face's seconds have no engine running.
- PWR while the still phase is armed: active mode starts with the engine ended (`disarm` at power-off, pending sleep, after reset).
- A still wake right at sleep entry (INT1 HIGH during a pulse): wakes at once, which is the intended still wake.

---

### Task 1: Angle to the look axis; the back-off goes

**Files:** Modify `main/RaiseDetect.h`, `main/RaiseDetect.cpp`, `tests/RaiseDetectTest.cpp`

**Interfaces:** Produces `static int RaiseDetect::lookAngle( const int16_t mg[3], bool turned )`:
whole degrees between gravity and the look axis. Removes `backoffSeconds`, `backoffResets`,
`Params::firstBackoffS`.

- [ ] Tests: `lookAngle({500,0,-866},false) == 0`, `({0,0,-1000},false) == 30`, `({1000,0,0},false) == 60`,
  `({-500,0,-866},true) == 0`; the back-off checks removed.
- [ ] Run `sh tests/run_host_tests.sh`: fails to compile (no `lookAngle`).
- [ ] Implement; `add()` uses the same computation.
- [ ] Run the host tests: pass. Commit.

### Task 2: Phases in RaiseWake

**Files:** Modify `main/RaiseWake.h`, `main/RaiseWake.cpp`, `main/Motion.cpp`, `main/main.cpp`,
`tools/read_events.py`, `docs/power.md`, `docs/hardware.md`

**Interfaces:** Consumes `RaiseDetect::lookAngle`, `Motion::armNoMotion/readNoMotion/endNoMotion`.
Produces `Result RaiseWake::wake( Motion &motion )` (`NoLook`, `Look`; `KeyPressed` goes) in place of
`window()`; `prepareSleep()` returns 1 in the still phase; `disarm()` ends whichever engine is armed.

- [ ] `Motion::armWakeOnMotion` writes CTRL8 `0x00` first.
- [ ] `wake()`: motion phase: end WoM, arm No-Motion, wait 60 ms, one reading for the log, phase
  still, `NoLook`. Still phase: one reading; angle < cone: end No-Motion, phase motion, `Look`;
  else end No-Motion, phase motion, `NoLook`.
- [ ] Log entry per wake: phase, angle, result, app ms; printed as
  `RAISE ago= phase=wom|still angle= ms= result=`; PWR marks as before; `read_events.py` reads it.
- [ ] `alwaysOnTick` calls `wake()`; the rest path in `sleepAlwaysOn` goes.
- [ ] Build the dev and the release variant without warnings; host tests pass.
- [ ] `docs/power.md` Raise paragraph and `docs/hardware.md` "Raise to wake in the product" updated. Commit.

### Task 3: On the board

- [ ] Flash the release build; the owner wears it, presses PWR at each look; afterwards
  `python tools/read_events.py` and the analysis go to `docs/hardware.md`.
