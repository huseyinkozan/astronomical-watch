# Setup Portal

## Network and lifetime

Setup portal (M9, `main/Portal.*`, `main/portal/`): a row on the watch's Setup page starts it (not every
charge); the same row stops it, and it stops by itself 2 min after the last browser request (the pages ping it
every 10 s while they are visible; a page switched away has 2 min to come back) or when the page saves (not
after a face page's "show on the watch", which saves the faces, shows that page and keeps the portal on for
the next change). The watch opens a WPA2 soft AP with a captive portal (DNS answers every name with the
watch's address, so phones and computers open the page by themselves; otherwise the IP address shown on the
watch is typed in). The password is four random digits, each written twice (e.g. 33556688, easy to type), made
on the watch, kept in NVS and shown on the Setup page; a "New password" button replaces it. The part below it
shows the network as a Wi-Fi QR code (`WIFI:T:WPA;...`) while the portal runs, for a phone's camera: 297 px on
a mid-grey ground with the panel at 40 % while it shows (a white ground at the face's brightness glared, and a
phone's Wi-Fi QR reader failed), drawn by one object from qrcodegen's module table (LVGL's qrcode widget kept
a 13 KB bitmap the portal's Wi-Fi needs).

## What the page sets

The page sends the browser's UTC time (the shortest of five round trips measured, the RTC started on the true
second) and UTC offset (with the zone's next two clock changes; later ones come with the next visit or an internet update), a location
(country/city list from GeoNames, or coordinates pasted as map apps copy them; no map; browsers give no
geolocation to a plain HTTP page) with a name for it (shown on the Sun and prayer pages) and every setting;
the world clock shows three of the up to four cities NVS keeps. The faces show local time.
"Load the default pages" sets the order and the hidden parts of every page to the watch's defaults, like "Load the default faces"; Save sends them. The defaults come
with the state (`Settings::defaultValue`), so that they are only in `Settings.cpp`.

The Wi-Fi networks of the internet updates (`docs/internet.md`) have their own request, `/api/wifi`, before the save; the
watch answers with the names and whether a password is stored, never the password, and an empty password field keeps the stored one. `/api/scan` lists the networks in reach
(about 3 s, the phone stays joined), so that a long name need not be typed.

`main/PortalForm.*` reads the forms, without ESP-IDF, so that the host tests feed it damaged ones (`docs/development.md`). A value that cannot
be right is left out as if it had not been sent; a form longer than the buffer (9.7 KB) is refused, since cut off it would be saved in part.

## Firmware update and downloads

An upload that goes silent for 60 s is given up: a phone that left never closes its connection, and the portal could not stop until then (up to
v0.0.14 the watch would have stayed on with its Wi-Fi).


The page also takes a new application image (on USB or at least 30 % battery; only this project's images, and of the same
build: the turned picture's has another project name, `docs/display.md`): two
application slots (`partitions.csv`; nvs and phy_init keep their offsets, so settings survive a change of the
table), and the bootloader's rollback: a new image is confirmed once active mode has drawn its pages, a reset
before that returns to the old one, and the update ends with a full restart because deep-sleep wakes skip that
check. The page offers the event log and the core dump for download (`tools/read_events.py --file`).

## Help pages and size

Besides the setup page, help.html explains the watch and tools.html (`/tools`, "?tr" for Turkish) each tool of
the Tools and Observing pages, in the launcher's order; a new tool gets its section there. The pages go into
the image gzipped at build time (`main/CMakeLists.txt`), sent with `Content-Encoding: gzip`: 51 KB with the
city list. The Wi-Fi stack stays out of IRAM (sdkconfig.defaults) so that the deep-sleep wakes load little
more; if they still grow too much, a build option (`CONFIG_WATCH_SETUP_PORTAL`) removes the portal and the
watch's own settings page remains.
