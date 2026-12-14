# Cycle Page

The cycle page (menstrual cycle tracking, every part hidden by default so that the page stays out of the
launcher until shown in the portal; design `docs/superpowers/specs/2026-11-22-cycle-page-design.md`): a year's
log of a byte a day (`main/CycleLog.*`, NVS namespace `cycle` by `main/CycleStore.*`: flow, intercourse, a
make-up fast kept; the page's PIN hash, adolescent mode and make-up balance), the rules host-tested
(`main/Cycle.*`: periods, the next start's range, the fertile window, warnings; `main/Hayiz.*`: Diyanet's
hayız rulings), drawn by `main/CyclePages.cpp` and `main/CycleParts.cpp` with the symbols of
`main/CycleDraw.*` (boxes days, drops bleeding, rings fertile days, the open ring with a sperm intercourse;
shapes, not colours, carry the meaning for the red night mode). Its parts: the spiral (a turn per Moon month),
calendar, history rows, Moon rows, pregnancy estimate, hayız, settings; a day's entry opens over the part from
the spiral's middle (the day's number), today's box or a calendar day; the "?" at the spiral's top right shows
the legend; an optional PIN (off by default, set on the page's settings part; the calculator's keypad) locks
the page until active mode ends; the corner gauge and icon (`CycleGauge`, `CycleIcon`) are neutral grey while
it is locked and on the always-on face; the portal never shows its data, only deletes it
(`/api/cycle/delete`); the main task adds an ended Ramadan's hayız days (Hijri months cost seconds).
