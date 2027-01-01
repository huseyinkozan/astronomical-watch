---
name: screenshots
description: Refreshing the published screenshots, GIFs and portal pictures in docs/screenshots from the board. Use before a push that changes what the watch shows, and for a release.
---

# Screenshots

Before a push that changes what the watch shows, refresh `docs/screenshots/en/` and `tr/` from
the board with the development build, once per language (`--language 0` or `1` sets the watch's language
and restarts it before the fixed scene; put back the one it had). Each picture is saved only while the watch says that the
fixed scene is on: on 2027-01-01 a restart had ended it and a whole run held the owner's place, emergency card and alarms
(seen before the commit, deleted). Take them into a scratch folder first and look at each:
`python tools/screenshot.py --out docs/screenshots/<en|tr> --send P --after P --after N` (all
pages, every face page and its always-on face; the watch's saved face pages and corner gauges
are what it shows, so load the default pages and faces in the portal first; the setup portal on for its page, then off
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

The cycle page's parts are hidden by default (the watch then shows the world clock in their place) and the tide needs its
interval: before pages 43 to 50 send `Y 61 0` and `Y 62 85`, note the "was" values the watch prints, and put them back after
(defaults `Y 61 127`, `Y 62 -1`). `--views` takes the parts' other views (the cycle's legend and entry among them).

`tools/screenshot.py` can also be used during development to check a layout without the tester
(`--live` for the watch's own time and settings).

## The example faces

`tools/screenshot.py` takes the 24 default faces by itself (`FACES`). The site and the pictures' page also show faces that are on no
default page (`site/faces.js`, `face-<name>.png` with `always-on-<name>.png`). Each is one face page put together with `H 1 <number> <value>` for its 34 numbers (`docs/face.md`),
then `F 1` with `S 0`, and `A 1` for the always-on face; nothing is saved. The first 21 numbers of the "Digits and arcs" set, all
followed by `<always-on bits>,0,1,0,0,3,2,1,1,1,4,0,0` (template, clock, digits, hands, flags, items, parameters):

| Name | Numbers | Always-on bits |
|---|---|---|
| `full-arcs` | `1,0,1,0,6,2,4,0,20,2,0,1,17` + eight 0 | 25 |
| `tide` | as `full-arcs`, 19 in place of the last 2; `Y 62 85` before (it is saved: note the owner's value first, put it back) | 25 |
| `cycle` | `2,0,0,0,6,0,0,0,20,2,8,18,17` + eight 0 | 88 |
| `seven-segment` | `0,0,1,0,0,2,5,0,20,2,8,1,17` + eight 0 | 89 |

The geometry faces, all `0,<clock>,0,0,<flags>,<top>,0,0,2` + twelve 0, then `9,0,1,0,0,<six colours>,0,0`; `D` and 2.5 s before each, or the
picture may show the watch's own time:

| Name | Clock | Flags | Top | Colours |
|---|---|---|---|---|
| `rings-hijri` | 13 | 65 | 12 | `3,2,1,12,4,1` |
| `sunflower-line` | 14 | 65 | 0 | `3,4,1,4,1,1` |
