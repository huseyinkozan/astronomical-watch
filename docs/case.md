# The New Case

**Draft: do not print it for use.** Nothing has been tried on a watch yet, sizes are still provisional, and the case is not
shown to fit, to hold or to keep water out.

A slim 3D-printed case with a leather strap, to replace the stock case. State on 2026-12-20: **designed on paper;
nothing is printed or tried yet**. Sizes are in mm and come from the measurements in `docs/hardware.md`
("Mechanical dimensions"); walls and gaps are proposals.

| | Stock case | New case |
|---|---|---|
| Height | 13.6 | 9.0 |
| Round the wrist | 50.8 | 40.8 (44.8 at the speaker) |
| Along the arm | 42.0 | 62.3 |

## The upright case (since 2027-01-01)

The turned case below is put aside, not dropped. The owner now wants an upright one, his own design, whose printable model
is published on the site for anyone; the strap is described there as a do-it-yourself. State on 2027-01-01: a model with
provisional sizes (63.2 x 47.0, 15.2 high in the middle, the ends 5.0 lower); only the test piece is printed (2027-01-02). `case/make_case.py` builds it:
run inside FreeCAD it writes `upright-case.FCStd` and, with the parts pulled apart, `upright-case-open.FCStd` (both ignored).
`case/case_sums.py` holds the calculations.

- The stock screws and strap are not used; the channels take the screws' places. The speaker may move and a larger cell may
  go in.
- **The watch itself is measured by a 3D scan** (2027-01-02, the owner's; its file of 100 MB is not kept).
  `case/watch_model.py` (and `case/watch-model.stl`, which it writes) is the scan made simple: glass, frame, board, keys, USB-C and the parts on the board as boxes; the case is drawn
  round it. 1200 points each: the board's back with its parts lies within 0.02 of it (median; 0.14 for nine of ten), the sides 0.05.
  The glass mirrors, so the scanner saw only its edge: board's back to glass face is 6.1, given by the owner, and the
  outline is taken between the owner's caliper (46.45 x 37.6, screen taken out) and the scanned edge (about 46.9 x 38.0): 46.6 x 37.8, with an opening
  of 47.0 x 38.2. Waveshare's drawing says 46.8 x 38.1. The corner radius (10.5) is not certain.
- **One surface** runs from the glass over the strap holders to the strap; the holders are partly under the board's ends, which
  keeps the case short. The long sides bulge a little: room for screws, and softer to the eye.
- **Screen from inside:** the shell has a frame 1.0 over the glass edge (0.8 plastic, 0.4 pressed gasket); the back is a cover with
  a gasket. The joint (5.0 above the back) leaves through the strap's mouths, so the 46.8 glass passes between the outer hooks.
  A screen glued in from outside would be about 1 thinner, but each opening would mean loosening the glue.
- **Four M1.6 screws from the back,** one in each corner, outside the gasket; their heads sit 1.6 above the back's middle, as a wall of only
  0.3 to 0.5 was left beside deeper holes (found by a scan of the print files' walls, 2027-01-01); the corners run on a slant to the strap holders to
  make room for them. Between them a silicone gasket opens about 0.10, soft foam 0.02 (estimated). The screws: M1.6 x 6, countersunk,
  head at most 3.2 wide (the head's top at 1.6, joint at 5.0, hole's end at 9.5: 2.6 of thread in the shell; 8 long would touch the end). No heat-set nuts: one for M1.6 is
  about 2.5 wide and wants a hole of 2.2 with 1.3 of wall, so 2.4 round the hole's axis; the model has 2.1, and 1.2 on the keys' side. The screw cuts its
  thread in the plastic; the test piece shows how often it can be opened. Eight screws, four of
  them hidden in the strap channels, were tried in the model and are not needed by this estimate; the test print decides.
- **Shell and cover go into each other** (the owner's wish, 2027-01-02): along the straight part of both long sides a rib of the shell, 0.8 thick
  and 1.5 high, stands in a step of the cover with 0.15 beside it. It keeps the sides in line and the gasket from sliding inwards. No
  whole frame: at the strap's ends the channel lies 1.35 under the joint, at the corners the screws' holes are in the way.
- **Printing (filament):** the shell lies on its glass side, the cover on its joint, so both sealing faces are flat and clean;
  `print-shell.stl` and `print-cover.stl` lie so. Supports: below the first 2 of the slopes at the strap ends (sand them),
  inside the cover (not seen), and three tabs of 0.4 in each key's slot, part of the model, cut with a knife.
  Sliced on 2027-01-01 (PrusaSlicer, 0.2 nozzle, 0.10 layers, PETG, supports by themselves) and each layer compared with the model: all of it
  is printed but the sharp lips of the screws' holes at the skin and of the strap channel. The supports in the speaker's wedge and the sound's
  slot can be reached from outside. About 2 h and 13 g for the shell, 2 h and 11 g for the cover (estimated, a fast printer).
  Tilted by 5 or 10 degrees the shell needs twice the support and loses its flat start, while the layers turn too little to
  add strength; only about 45 would, at the cost of the clean faces. The strap's hook bends by about 3 N/mm² at a pull
  of 50 N (estimated), far below what PETG layers hold.
- **Cover held by a tongue at one end and two screws in the channel at the other** (the owner's idea): no screw would be seen, but
  the long sides have no screw for 52, so it needs a soft foam gasket, and a groove that fits. Kept for after the first print.
- **Hollow back of radius 60, for most wrists and not for the owner's alone.** Calculated on cross-sections with the published
  width, depth and circumference: the gap at the ends is 1.8 on a mean woman's wrist, 0.7 on a mean man's, 0.2 on a large
  man's (radius 83: 3.0, 1.8, 1.1); on a small woman's 3.3. A wrist narrower than about 60 is narrower than the case. A hollow
  flatter than the wrist rocks on its middle; a much tighter one presses with its ends. Sources: width and depth,
  Folia Morphologica 2019;78(1):182-190 (controls); circumference, ANSUR II, as quoted by secondary sites. No measured
  curvature of the wrist's back was found, and the bones are not in the model.
- **The bone on the little finger's side** (head of the ulna) lies near the 12 o'clock end, towards the hand: no sharp edge there.
  The case is the same for both arms, so all corners are rounded alike.
- **Keys:** the side wall itself bends. A tongue of 0.8, cut free on three sides, presses the key through a TPU sheet behind it,
  which keeps the water out: nothing slides and no part can be lost. The sheet is glued round its edge in a seat (B-7000). Estimated for PETG: 1.0 N more force at a travel of 0.25,
  strain 0.7 % (guides for printed clips allow 1.5 to 2.5 %). Places from the scan: middle 4.2 below the glass face, 10.5 to both sides of the
  USB-C socket. The keys lie 0.7 behind the glass's edge, 0.9 before a
  flat sheet, so the sheet (0.4, glued on a rim of 1.0) has a hollow dome of 0.85 that reaches the key, and the tongue's pip stands in it (the owner's idea, 2027-01-02,
  in place of a cap glued on the key). A flat sheet would have to stretch by the whole 0.9, far too stiff.
  The glass passes the domes on its way in and pushes them and the tongues out by 0.45, once at each opening: strain 1.1 % at
  the 12 o'clock key, 1.5 % at the other (estimated). To be tried: this, and how much harder the key gets by the dome.
- **USB-C:** a TPU plug in a seat that also takes the cable's body (12.35 x 6.5 at most). A cover sliding over the keys and the
  socket was considered: its gasket would rub at each use, and the keys, the only way to wake the watch, would need a
  lever through it anyway.
- **Magnetic USB-C tip, preferred to the plug if it fits** (owner's choice, not bought or tried yet): a small tip stays in the
  socket and the cable holds to it by magnet, so no plug is opened for charging. It must carry USB 2.0 data, or the watch
  cannot be flashed. Sealed with a glue that can be peeled off (B-7000): the tip goes through the shell into the socket, so
  the screen cannot be taken out before the tip. Its contacts stay open to sweat. A magnetic charging
  plug as of other watches would need wires soldered to the board. To change in the model once the tip is measured: the
  wall now stands 1.4 before the socket, so a tip or a cable would not go fully in; the seat must go through the wall.
- **Cell: the Huawei one that is in the watch now** (HB532729ECW, 450 mAh on the label at 3.85 V; 25.75 x 25.42 x 4.85 by one shop's
  list, to be measured). It lies at the 6 o'clock end, flat on the cover, with 0.9 free above it for swelling (0.55 before
  the scan: with that again the case would be 0.35 lower). It sets the
  height. Cells sold in Turkey (searched 2027-01-01) give nothing better: 502535 (400 mAh) is thicker for about the same charge at
  our 4.2 V; 303040 (300 mAh) is 40.5 long and meets the battery socket; 402530 (about 250 mAh) would make the case 0.85
  lower for a third less charge.
- **Wires:** the cell's flat cable and its MX1.25 lead have the corner beside the battery socket, about 15 x 13 and as high as the room,
  and 5 on both sides of the cell; above the speaker only 1.1 is free.
- **Speaker: the stock one** (15 x 10.5 x 4.0), at the 12 o'clock end between the battery socket and the keys' side, its sounding face to
  the cover. It lies with its foam ring on a flat ledge (1.5 wide, to be measured), which keeps the sound and the water
  out of the case. Below it the hollow back leaves a wedge that deepens towards 12 o'clock; from its deep end a flat passage
  (about 9 mm²) leads into the corner screw's hole beside it, made longer towards the middle as a slot of 3.2 x 9.8 (the owner's
  idea, 2027-01-01, in place of a mouth with ribs through the side): no opening of its own, easy to clean. The slot faces the wrist
  for its larger part and opens at the rounded side; a little less sound is accepted, tightness and few holes come first. If it is too
  quiet: the same to the other 12 o'clock screw, a passage of over 20 under the battery socket. TPU over the way out was
  calculated and left: 0.4 loses about 15 dB at 1.5 kHz, 0.2 about 9. A membrane goes under the foam ring. The antenna is at
  the other corner of that end. Heights and places of the parts on the board were checked with Waveshare's own model
  (only to measure against; it is not in the repository).
- **Water and shocks:** rain and hand washing; soft pads behind the board. Gaskets and pads are not drawn yet.
- **Strap:** 24 wide leather without a buckle; each end is folded round a rod and slides from the side into a channel.
  For a wrist of 190: 155 to 170 from rod to rod and 26 for each fold, 21 to 22 cm in all (calculated).
- **One channel, exchangeable rods,** as users find neither leather nor rods in fixed sizes: fold 6.0, channel 6.8, mouth 3.4,
  for leather of 1.2 to 1.5. The rod is 6.0 less twice the leather: 3.6 for 1.2, 3.4 for 1.3, 3.0 for 1.5. Users print
  theirs; a thin metal pin can go inside as a core. 28 long, 2 more than the strap at each end, to push and to hold them (the owner, 2027-01-02).
- **Rod shape: a hexagon with rounded corners** (chosen on the first print, 2027-01-02). It lies on a flat without supports; the round
  rods needed a flat to lie on and came out wider there. The thickest, for leather of 1.2 (3.6), fits the owner's stiff 1.3 leather best.
- **First print, the test piece** (`upright-case-test.FCStd`, `print-test-*.stl`): the 12 o'clock end with the whole strap
  channel, two screws and one key tongue, and hexagonal rods for leather of 1.2 (two of them), 1.3 and 1.5 (one, two, three
  notches). It answers: does the folded strap slide in and hold when pulled, does the cover close
  without a step, do the screws (holes of 1.3) hold, how does the key feel, how clean is the slope above its supports.
- **Results of the first print** (2027-01-02, probably ABS with a 0.4 nozzle, layers plainly seen; the next is asked for in PETG, with a 0.2 nozzle if the shop can, else 0.4; halves held together by hand, no screws yet): the folded strap of stiff leather
  (1.3, pressed 1.2) goes in with its rod and does not move when pulled by hand; the thickest rod (one notch) holds best. The key's
  tongue bends easily once its three tabs are cut, so its slots come out open with a 0.4 nozzle too (tried without the TPU sheet). The cover's
  face that lay on the bed has spread a little (sand it; next time the slicer's elephant foot compensation). Printed
  against the model: opening 38.4 / 38.5, from the cut to its end 17.2 / 17.4, outside 46.45 / 47.0 (the keys' tongue may give under the
  caliper). The screen goes in with about 1 of play in all, so the opening is now 38.2; no scaling is needed.
- **Next print: the whole case as a prototype, in the material of the finished one** (2027-01-02): PETG, as its tongues bend, the thread is cut in
  it and the sizes come from it; TPU 95A for the key sheets. ASA stands more heat and sun, but shrinks more and would need the trial
  again. Not in it yet: gaskets, pads, the speaker's membrane, the USB-C seat for the magnetic tip.
- Tool: FreeCAD, sizes in a spreadsheet of the model, so that measured values can replace the provisional ones.

## Decisions of the turned case

- **Turned by 90 degrees.** The long side lies along the arm, with the 12 o'clock end (the antenna) towards the hand, and
  the case grows towards the elbow. On a small wrist the stock size round the wrist looks and feels bulky. The text
  has to run along the arm, so the firmware needs a landscape picture (a build variant, `docs/display.md`).
- **One-piece shell.** The cell goes in first through the opening for the screen; the screen drops in like a lid and two
  screws hold it from the back.
- **Cell:** one Sertec 601230 (6 × 12 × 32 with its protection circuit, 200 mAh on the label), lying flat across the
  elbow end. The corners there have a radius of 6.1: a larger radius would leave an empty space behind the cell.
- **Battery socket:** it stays, its plastic ground down from 9.8 to 8.6, with a wall of 0.4 over it. It alone sets the
  height; the next part is the microphone at 7.3. Grinding cannot be undone, so it is done last.
- **Speaker:** today's part, upright in front of the card slot, outside the shell. Its metal body is the wall: it is held
  at its two ends and sounds outwards.
- **Strap:** 24 wide leather, no buckle and nothing hard under the wrist. One end is fixed to the case on the side of
  the keys and USB-C, under a thin flange, because a hook there would cover them. The other end is folded round a plastic
  rod of 3.0 and slides from the side into a hook on the card slot side.
- **Water:** rain and hand washing, not swimming. No holes for the microphones and the card; glue round the screen, under
  the screw heads and at the speaker's wires; flexible (TPU) key boots and a USB-C plug; a membrane on the speaker's port;
  the inside of the shell coated, as filament prints are porous. The first case is fitted without glue.
- **Print:** filament (PETG), back face down; the 0.4 wall is too thin for resin or powder printing.

## Dropped

- Cell or speaker over the board: 12.1 high at best.
- The cell on its edge: 14.4 high at that place.
- Cylindrical cells: not found in Turkish shops.
- The cell under the wrist with wires in the strap: a hard part there is uncomfortable.
- A 1.4 dome over the untouched socket, or wires soldered in its place: grinding needs neither.

## Not proven yet

- The 90-degree picture: as far as known the panel only mirrors (`docs/hardware.md`, MADCTL), so the firmware has to
  turn the picture, in active mode and in always-on. Speed and memory are to be tried before anything is printed.
- Comfort and balance on the arm with the strap at one end: the first print shows it (the owner skips a cardboard model).
- The rod joint (creeping or wet leather), the 0.4 wall, the Wi-Fi with the speaker about 10 from the antenna, and the
  seals.

## Next steps

1. A small trial firmware turns the picture by 90 degrees.
2. If it is good: buy the cell, the leather and the other parts, and measure them.
3. Measure the keys and screws with the caliper, draw the printable model, print a test and wear it.
4. Grind the socket when the case fits.
