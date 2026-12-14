# Observing Page

## Parts and modules

The observing page (polar alignment, Milky Way window, deep-sky finder, eyepieces, night photo, nautical almanac,
astrolabe, aiming; the almanac and aiming hidden by default; `main/ObservingPages.*` with the astrolabe,
`main/SkyParts.*`, `main/OpticsParts.*` and `main/NavParts.*` with the others; the astrolabe's geometry and
the alidade's answers in `main/Astrolabe.*`, the pole star, darkness, Milky Way window and Messier list in
`main/Observing.*` and `main/Messier.*`, the formulas in `main/Optics.*`, the almanac in `main/Almanac.*`, the
dish, the Sun's direction and the panel in `main/Aiming.*`, the magnetic variation in `main/Magnetic.*`
(WMM2025, NOAA's coefficients, `tools/make_wmm_table.py`), all host-tested, the sky against Skyfield
(`tools/make_astrolabe_reference.py`, `tools/make_observing_reference.py`,
`tools/make_navigation_reference.py`), WMM against NOAA's test values; a page whose part list is empty stays
out of the launcher and the portal's lists by itself).

## Astrolabe

The astrolabe has five modes, stepped by a tap on the title: the dial (a northern astrolabe's stereographic
projection: the plate for the location with the horizon, almucantars every 15 degrees, the equator and the
tropics, cut at the far tropic; the rete with the ecliptic, the Sun and 20 bright stars of a J2000 table
precessed to the date, white above the horizon, grey below; south of the equator the signs change; no star
names), where a sideways drag turns the time by 4 min a pixel up to a day either way and a tap returns to now
(the page swipe stops in this mode: `ObservingPages::swipesSideways`, asked again after a mode change through
the tile's LV_EVENT_VALUE_CHANGED); the alidade on the Sun (the top edge's altitude, aimed by its shadow,
gives the local time, the morning or afternoon solution nearest the clock; geometric, no refraction) and on
Polaris (the latitude, corrected by its hour angle); both read the accelerometer like the level and only in
these modes, a tap holds the angle; a horizontal sundial (hour lines 6 to 18, the shadow of now, solar and
clock time); the analemma (the year's declination against the equation of time, today marked, the noon
altitude). The plate's lines are computed once per latitude into a buffer allocated while the page is built.

## Polar alignment and Milky Way window

Polar alignment draws a polar scope's reticle as a 12-hour clock with the pole star (Polaris, sigma Octantis
south of the equator; precessed, no nutation or aberration: within 0.6 degree of hour angle), inverted by
default as most polar scopes show it; a tap flips it upright (RTC memory). The Milky Way window: astronomical
darkness from the Sun's hour angle, the galactic centre 10 degrees up, the Moon's centre down or under 10 %
lit (sampled every 5 min), at least 30 min; on a 16:00 to 08:00 bar, with the centre's highest, the Moon and
the next night with a window (up to 120 nights; from late November at 41 degrees north the next is in March).
It is computed only while its part shows, asked for 0.4 s after it slid in (`lv_timer`), once a night and
place, in the main task like the planets' day (131 ms measured for a June night at 41 degrees; the longest
searches about ten times that, by the host's ratio).

## Deep-sky finder

The deep-sky finder lists the 110 Messier objects (NASA HEASARC, public domain; `tools/make_messier_table.py`,
packed in 660 bytes; common names in `Language::messierName`) 10 degrees up, highest first, with the altitude
and the best time in tonight's darkness, again each minute while shown. Its list is the pages' second vertical
scroll after the launcher's: one drawn object in a scrolling container without elastic ends; a drag of 60 px
past either end steps the part (`StackPage::step`), and a list that fits leaves its swipes to the page.

## Eyepieces and night photo

The eyepiece and photo parts (`TablePart`) read the equipment from the settings each time they show (the
portal's "Observing equipment" box: telescope focal and aperture, four eyepieces in tenths of a mm with their
apparent fields, the lens's focal and f-number, a sensor preset with its crop and pixel pitch, the ND
calculator's base shutter and stops, a star-trail series' length and interval); a tap steps the eyepiece, a
tap on the photo part's title its calculator (no star trails: 500 and NPF rules; ND filter; star trails:
frames and arc), both kept in RTC memory.

## Nautical almanac

The nautical almanac (`TablePart`, updated each second while shown) shows one body, a tap steps it (the Sun,
the Moon, Venus, Mars, Jupiter, Saturn: the navigational planets): GHA and declination at the UTC second as an
almanac writes them ("112° 34.1'", "N 23° 26.2'", Turkish K/G), the Sun's semi-diameter, local apparent noon
and noon altitude, the Moon's semi-diameter, horizontal parallax and meridian passage, a planet's SHA and
meridian passage (within 0.4' for the Sun, 2.6' for the Moon, 1.1' for the planets).

## Aiming

Aiming (`TablePart`, once a minute while shown): a tap on the title steps dish and panel; the dish's satellite
(a tap on its row: Türksat 42° E and 31° E, Astra 19.2° E, Hotbird 13° E, Astra 28.2° E, Nilesat 7° W, and the
portal's own longitude first when it is not one of them, `Settings::SatelliteLongitude`): elevation, true
azimuth, the magnetic variation, the compass bearing (true minus variation) and the time the Sun stands in the
dish's direction today; the panel facing the equator: the latitude as the year's tilt, 90 minus the noon
altitude as today's (negative when the Sun passes on the other side of the zenith), its azimuth and compass
bearing. The variation and the Sun's time are computed again for a new day, place or satellite; the choices
are kept in RTC memory. Development commands "B flip", "B scroll <px>", "B eyepiece", "B calc", "B body", "B
aim", "B satellite".
