# The New Case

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
is published on the site for anyone; the strap is described there as a do-it-yourself. Nothing is drawn or printed yet.

- Rounded outline instead of the stock case's upright sides. The stock screws and strap are not needed: what replaces the
  screws is open, the speaker may move and a larger cell may go in. Measured when the owner next opens the watch.
- **Strap:** 24 wide leather without a buckle; each end is folded round a rod and slides from the side into a channel.
  For a wrist of 190: 155 to 170 from rod to rod and 26 for each fold, 21 to 22 cm in all (calculated).
- **One channel, exchangeable rods,** as users find neither leather nor rods in fixed sizes: fold 6.0, channel 6.8, mouth 3.4,
  for leather of 1.2 to 1.5. The rod is 6.0 less twice the leather: 3.6 for 1.2, 3.4 for 1.3, 3.0 for 1.5. Users print
  theirs; a thin metal pin can go inside as a core.
- **Rod shape, to be tried:** round against a hexagon with rounded corners. The hexagon prints lying on a flat without
  supports and should roll less in the fold, but the fold is thinner across its flats and sharp corners would wear the leather.
- First print: only the channel and some rods, pulled with a strip of the owner's leather (1.3).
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
