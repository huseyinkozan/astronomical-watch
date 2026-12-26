---
name: release
description: Steps of a release of the watch - tag, pictures, release build, images, release pages, sites. Use only when the owner asks for a release or a version tag.
---

# Release

Pushing and publishing need the owner's approval. The pictures: the `screenshots` skill.

Versions are annotated git tags `vX.Y.Z` (from v0.0.1): ESP-IDF names the image with
`git describe`, which takes only annotated tags, so a release shows `v0.0.1` and later
development builds `v0.0.1-3-gabc1234-dirty`. A new release is a new tag, pushed with approval.

A release: the commits pushed, an annotated tag `vX.Y.Z` on the last one (pushed to both
remotes), the About page and the portal pictures captured again from a clean build of the tag
(they show the version), then the release build of the tag (`build-release`, `CLAUDE.md`, Build) gives
`astronomical_watch-vX.Y.Z.bin` (the update through the portal) and, with
`esptool --chip esp32s3 merge-bin -o astronomical_watch-vX.Y.Z-full.bin @flash_args` in the
build directory, the full image for a first install over USB. The turned picture's build
(`docs/display.md`) gives the same two files, named `astronomical_watch_landscape-vX.Y.Z...`:

    idf.py -B build-release-landscape -D SDKCONFIG=build-release-landscape/sdkconfig \
           -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;configs/release;configs/landscape" build

All four go on the release pages of GitLab and GitHub with the notes, which say which is which
("Turned picture: for a watch worn turned by 90 degrees on the arm. If in doubt, take the upright
one."); the sites install the upright one only (they look for `astronomical_watch-v`) and mention
the turned one once its files are there. The sites then take the new full image and version by themselves:
GitHub Pages on the release's publication, GitLab Pages at its next pipeline (run it by hand, or
its schedule); only a new feature needs its text in `site/` (and its pictures, `tools/screenshot.py`).
