# Geometry faces: design

Agreed with the owner on 2026-12-29, after four rounds of mock-ups: `2026-12-29-geometry-faces/` (the scripts build on each other
and on the time faces' `mock.py`), with the owner's own drawing of the flower, `owner-flower.svg`.

## Intent

Faces that read the time from shapes known as sacred geometry and from nature. The shape must tell the time, not decorate
it. Three new time faces beside the nine of `2026-12-25-time-faces-design.md`, chosen in the portal like them.

## The faces

**Flower of life** (sheet 9, after the owner's drawing). 42 petals between the 19 points of the lattice; empty ones are outlines.
- Inner flower, amber, the hours: six petals round it, two hours each, fill gradually clockwise from 12. Each of the six petals
  from the centre lights as the hour reaches its corner (12, 2, 4, 6, 8, 10); the one at 12 is always lit.
- Outer part, white, the minutes: twelve petals round it, five minutes each, fill in the same way. The petals between the inner
  corners and an outer corner light together as the minute reaches that corner; the one at 12 is always lit.
- A lit petal is not filled. Those towards a corner are leaves: the rim, a midrib and five pairs of veins (sheet 12). Those along the
  rings lie across that direction and are coffee beans instead: the rim and one bent line (the owner, while it was built). Filled petals would light 19 % of
  the panel at 12:00, the veins 6 %, as few as tiles.
- At 12:00 and 0:00 everything is lit for that minute. At every other full hour the whole outer part is (60 minutes), then it starts again.

**Rings of time** (sheet 10). Five rings, each turn of one is one part of the next: seconds (60), minutes (60), hours (24), days (the
month's length), months (12), round the Sun. Passed parts filled, the present one amber, those to come outlines, a disc with
the number at now, the year's in blue.
- A setting per page gives the order: the year outside (default, the owner after seeing it on the watch) or the seconds outside.
- Another setting takes the months and days of the Hijri calendar instead of the Gregorian one: the year ring then has the twelve
  lunar months, the day ring the Moon's cycle. It follows the watch's Hijri method and start of the day; the Moon stands in the middle.
- Flat fill, without gradients. The passed parts are tiled, one lit pixel in four, as large grey areas shimmered on the Tower.
- The seconds ring is on the active face only, and follows the page's seconds setting.

**Sunflower** (sheet 11). About 960 seeds at the golden angle (137.508 degrees). The seeds under the hands are filled, the hour
hand amber and wider, the minute hand white and longer; all others are small dim rings. The hour hand lies on top: when both
point the same way, the minute hand's outer third still shows. No seconds.
The owner added after the trial: the time in digits of lit seeds as a setting, in two rows (offered first) or one; the hands stay the default.

**Left out: a line for the Sun's way round the Milky Way.** The Sun moves on by about 6.4 milliarcseconds a year (the apparent motion of
Sagittarius A*, Reid and Brunthaler 2020, ApJ 892, 39), a turn in some 200 million years: on a ring of 190 px one pixel takes about
170,000 years. The orbit has no natural start either, so the line would be a picture that never moves.

## Goals and limits

- Always-on for all three. The sunflower's other seeds become single pixels there; the flower stays as it is, being lines only.
- The slots work as on the other time faces: the faces take the free circle, and slots they have no room for are not offered.
- Not in the default pages (there are eight, the most there can be); the owner adds them in the portal.
- Left out by the owner: the Venus rose, both tori, the wild rose, the honeycomb, the platonic solids, the merkaba.

## Approaches

1. Everything from the parts that exist. The rings fit (about 190 sectors; the fullest face has 214 parts). The petals would
   need far more polygon points than the always-on list holds (96), and 960 seeds do not fit its 496 shapes.
2. **Two new part kinds, chosen here:** a petal (two points and how much is filled), and the seeds as one part that knows the two hands and
   works out its dots while drawing, as the globe does. The lists do not grow.
3. Pictures in flash: quick to draw, but fixed sizes, and none of it follows the page's colours.

## Checks

- Host tests: which petals are lit at 19:19 (the owner's drawing), 22:45, 12:00, 12:01 and 19:00; each ring's part at the ends of a
  minute, day, month (28 to 31 days) and year, in both orders; the hands' seeds at 13:05; the list limits.
- On the board: drawing time of the active and the always-on face; the current of the flower at 12:00 and of the sunflower, with the meter.
- By the owner: shimmer of the seeds' dim rings and of the tiled rings.
