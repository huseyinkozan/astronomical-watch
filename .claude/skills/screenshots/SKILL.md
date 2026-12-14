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
