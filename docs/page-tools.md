# Tools Page

## Parts and modules

The tools page (torch, calculator, unit converter, spirit level, counter, random, metronome, emergency card; the
metronome hidden by default, the card while it is empty; `main/ToolPages.*`, the last two in
`main/ToolParts.*`, the counter's rules in `main/Tally.*`, the SOS timing in `main/Morse.*`, the calculator's
expressions in `main/Calculator.*`, the conversions in `main/Units.*` and the level's angles in `main/Tilt.*`,
all host-tested; plan: `docs/superpowers/plans/2026-11-21-tools.md`).

## Torch and counter

The torch fills the screen (the page name hides): red, amber, white, SOS, SOS with beeps (`Ringer::startSos`,
the alarm's lowest level, on the light's clock; an alarm stops them); a tap on its title steps the colour
(round the list), so does a long press, then a sideways drag; up or down after the long press the panel's
brightness while it shows (kept in RTC memory; `Display::updateBrightness` also dims the QR code); the
night-red mode leaves it as it is. The counter's count, target and first minute are settings written when
active mode ends, not at each count; a long press on the count resets it.

## Calculator and unit converter

The calculator types an expression on a keypad drawn by one object (`main/Keypad.*`, 5 rows of 4 keys of 78 x
58 px, C and = in amber), its live result in grey above it, the result after "="; fn steps digits, functions,
inverse functions (fn keeps its place); degrees by default, DEG/RAD on the functions; a function key brings
the digits back; parentheses left open close at the end; errors show "Error". Its text and modes stay in RTC
memory. The unit converter shows one kind (angle and time, distance, temperature), stepped by a tap on its
title; a tap on a value opens the same keypad over the part (h:m:s: the point key writes ":"; C or "=" on
nothing goes back, a part swipe too). No speed-time-distance solver (the calculator does it in one line).

## Spirit level

The spirit level reads the accelerometer 25 times a second only while its part shows (`Motion::setStreaming`,
about 56 Hz; powered down when the part, the page or active mode ends; `Display::updateBrightness` decides it
with the torch), filtered (`Tilt`, a quarter per sample) and in the picture's directions (the sensor's axes,
docs/hardware.md, flipped with Settings::Mirror). Its modes, stepped by a tap on the title: the level (a
bubble on rings of 1, 5, 15, 30 and 45 degrees, square-root scale, the 30-45 degree band in dark amber; pitch,
roll and the slope, amber in the band) and sighting along the top edge (the edge's altitude, the same from
either end): a height from a distance or a distance from a height, entered with the keypad over the part
(metres, from eye level, kept in RTC memory); a tap on the angle holds the value from the moment the finger
touched.

## Metronome and emergency card

The metronome (30-240 bpm; - and +, a long press steps by 5; a CPR key sets 110; a tap on the dots steps the
beats in a bar: none, 2, 3, 4, the first beat at 1500 Hz) beats through `Ringer::startBeats` at the alarm's
lowest level (the sound task plays each beat by its time, a new tempo only moves the clock; the codec runs
only while it plays). It stops when its part is left or active mode ends. The emergency card
(`main/EmergencyCard.*`, an NVS blob of seven 31-byte texts in the watch font's letters) is a centred
`TablePart` under a red title; the portal reads and writes it with its own request (`/api/card`, before the
save: the save's form and the state answer are near the 4 KB buffer). Development commands "B beat", "B bar",
"B cpr", "B tempo <bpm>".
