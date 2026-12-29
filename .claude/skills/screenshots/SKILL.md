---
name: screenshots
description: Refreshing the published screenshots, GIFs and portal pictures in docs/screenshots from the board. Use before a push that changes what the watch shows, and for a release.
---

# Screenshots

Before a push that changes what the watch shows, refresh `docs/screenshots/en/` and `tr/` from
the board with the development build, once per language (host command `L 0` or `L 1` switches
the watch's language; put back the one it had):
`python tools/screenshot.py --out docs/screenshots/<en|tr> --send P --after P --after N` (all
pages, every face page and its always-on face; the watch's saved face pages and corner gauges
are what it shows, so the defaults; the setup portal on for its page, then off
with a new password, so that the published one is not in use; the portal stops 2 min after it
started, before its pages are reached, and "P" then starts it again and "N" does nothing while it
runs: capture pages 17 and 19 on their own right after "P", and look at each picture, the
emergency card's above all, before the commit), then
`tools/.venv/bin/python tools/make_gifs.py --dir docs/screenshots/<en|tr>` and the portal
pictures `tools/portal_preview.py --shot docs/screenshots/<en|tr>/<portal|portal-faces|update>.png
--language <0|1> [--page /#faces | /update]`, their empty lower part cut off. Each language has its page of them
(`docs/screenshots/<en|tr>/README.md`, the watch's pages as columns, their parts below each
other); the README shows only the animations. The pages show a fixed scene (Istanbul,
2026-06-21 19:19), so that the published pictures stay comparable and never show the watch's
real location.

`tools/screenshot.py` can also be used during development to check a layout without the tester
(`--live` for the watch's own time and settings).

## The example faces

The site and the pictures' page also show faces that are on no default page (`site/faces.js`, `face-<name>.png` with
`always-on-<name>.png`). Each is one face page put together with `H 1 <number> <value>` for its 34 numbers (`docs/face.md`),
then `F 1` with `S 0`, and `A 1` for the always-on face; nothing is saved. The first 21 numbers of the "Digits and arcs" set, all
followed by `<always-on bits>,0,1,0,0,3,2,1,1,1,4,0,0` (template, clock, digits, hands, flags, items, parameters):

| Name | Numbers | Always-on bits |
|---|---|---|
| `full-arcs` | `1,0,1,0,6,2,4,0,20,2,0,1,17` + eight 0 | 25 |
| `tide` | as `full-arcs`, 19 in place of the last 2; `Y 62 85` before (it is saved: note the owner's value first, put it back) | 25 |
| `cycle` | `2,0,0,0,6,0,0,0,20,2,8,18,17` + eight 0 | 88 |
| `large` | `0,0,0,0,0,0,2,4,20,0,0,0,0` + eight 0 | 8 |
| `seven-segment` | `0,0,1,0,0,2,5,0,20,2,8,1,17` + eight 0 | 89 |
| `two-lines` | as `seven-segment`, the first number 3 | 89 |

The geometry faces, all `0,<clock>,0,0,<flags>,<top>,0,0,2` + twelve 0, then `9,0,1,0,0,<six colours>,0,0`; `D` and 2.5 s before each, or the
picture may show the watch's own time:

| Name | Clock | Flags | Top | Colours |
|---|---|---|---|---|
| `flower` | 12 | 1 | 12 | `3,2,1,4,1,1` |
| `rings`, `rings-hijri` | 13 | 1, 65 | 12 | `3,2,1,12,4,1` |
| `sunflower` | 14 | 1 | 12 | `3,4,1,4,1,1` |
| `sunflower-rows`, `sunflower-line` | 14 | 33, 65 | 0 | `3,4,1,4,1,1` |
