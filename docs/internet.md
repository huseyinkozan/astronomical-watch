# Internet Updates

`main/Internet.*` (joining and asking), `main/SyncRules.*` (when, and what is believed; host tests), `main/WifiNetworks.*`
(the list), `main.cpp` (`syncIfDue`, `startSync`, `applySync`, `weatherHere`), `main/Weather.*` (the forecast), `main/Sea.*` (the sea), `main/Air.*` (the air quality), `main/TideLevels.*` (the tide), `main/OpenMeteo.*` (its
source), `main/WeatherStore.*`, `main/WeatherPages.*`, `main/WeatherSymbol.*`; `main/Seeing.*`, `main/SevenTimer.*` (its source),
`main/Tonight.*` (the verdict), `main/CelesTrak.*`, `main/Satellite.*`, `main/Passes.*` (the space station), `main/SpaceWeather.*`, `main/NoaaSwpc.*` (its source), `main/KpSymbol.*`, `main/Quakes.*`, `main/Emsc.*` (its source), `main/Asteroids.*`, `main/JplCad.*` (its source), `main/Launches.*`, `main/LaunchLibrary.*` (its source), `main/Comet.*`, `main/Cobs.*` (its source), `main/SkyNewsPages.*`, `main/StarSymbol.*`, `main/InternetData.h` (what the pages and the face are given); `main/JsonReader.*` (reads both sources' answers in
pieces), `main/PageDraw.*` (what both pages draw with). The whole plan with the later steps (the rest of the sky): `docs/superpowers/specs/2026-12-29-internet-design.md`.

## What the owner decided

- Off by default. The watch joins a known network itself; no phone application and no Bluetooth (the ESP32-S3 has no
  Bluetooth Classic, which calls and messages need, and a phone gives a watch no internet without an application).
- Up to five networks, entered in the setup portal, passwords kept on the watch. An update every 3, 6 (default), 12 or
  24 hours; the switch and "Update now" are also on the watch (the Wi-Fi part), the interval only in the portal.
- While an update runs, the Wi-Fi part shows its step in words, "5/9" and the name (the owner, 2026-12-30). No bar: the steps
  differ in length, and the words also tell where it waits. The total counts only what this update asks for.
- Never at the same time as the portal: a tap on the portal's row ends an update first.
- Only services without an account, a key or a permission; one that would be of great use is told to the owner first, not added. The place never leaves the watch more exactly than 0.1
  degrees (about 10 km); the time and offset need no place at all.
- The consumption is not measured with the meter: the event log keeps each update's length and the battery. What the
  documents say about it is an estimate, never "low-power".

## When one runs

- **Always-on and the dark mode:** in a minute (or 10 min) wake, after the face is drawn, so that the face is never
  late. Not during a look, nor within the last minute before an alarm. PWR during it restarts into active mode (`restartOnKey`:
  the shortest deep sleep, taken for a PWR wake; it ends the radio with everything it holds). A raised wrist is not seen
  during these seconds.
- **Always-on off:** the watch never wakes by itself, so a due update goes before the power-off or the alarm sleep, the
  screen dark. The hourly wakes of the alarm sleep make none.
- **Active mode:** by hand; when switched on or after a save in the portal, if one is due or the last one failed (a wrong
  password is seen at once, a right one too); by itself
  only while USB keeps active mode on. It keeps active mode on until it ends.
- Not below 20 % battery without USB power.
- With no known network in reach every 10 minutes (the owner, 2026-12-30: half an hour at home after hours outside must be enough); after another failure
  (a wrong password, no answer) 10, 20, 40, ... minutes, up to the interval; the last try is kept in NVS, so that a watch that powers
  off between looks does not try at each of them. While the clock is not set, three tries.
- "Wrong password" only after two tries: a packet lost while joining ends with the same reason (15) as a wrong password (seen on 2026-12-30, the next try was good).
- No answer can fill the memory: it is read in pieces of 256 bytes into places of fixed size, what is too much is passed over, and after 512 KB or 30 s the rest is
  left. On 2026-12-30 every reader got altered, cut and overlong answers under the address and undefined-behaviour checks of g++ (over 2 million): it found the radar picture's
  reader reading past its row for a place within half a degree of a pole (now refused beyond 85 degrees) and numbers too large for an int (now passed over).
- An `Internet::Outcome` holds every service's data (about 5 KB) and grows with each: never on a stack. On 2027-01-01 the event log showed 188 bytes of
  the main task's 8 KB left after an update with the screen off; with it on the heap 5196. A stack frame over 2 KB in `main/` is a build error since.
- No queue of single questions (weighed 2026-12-30): a service that did not answer in an otherwise good update waits for the next one. Its last answer
  stays on the pages for a day or more, and a radio start of its own would cost more than the answer is worth.

## What an update does

1. Looking for a known network (`Internet::join`, the owner's order, 2026-12-30): the one joined last, called by its name on its last channel, then the
   others of the list on theirs, 0.1 to 0.2 s each; the first one found is joined. Then a scan of all channels (2.5 s), at most once an hour (`SyncRules::scansAll`), which joins the
   strongest known network, then the next (20 s in all); where some hide their names, each stored one not found is called by its name on those channels. The names are
   sent in the clear by this, as any device does for a hidden network. The channels, also of a network too weak to join, are in RTC memory and in NVS (written when one changes).
   Active mode and USB power scan all channels at once, which refreshes the list, and take any signal. On battery with the screen off a network
   under -65 dBm counts as not in reach (the owner); without an update for two intervals the limit is -80 (`SyncRules::weakestSignal`), as the watch may live in a room with a weak signal.
   No scan of its own to refresh the channels: a channel that changed is found by the next scan of all, within the hour.
   A network whose security does not fit the stored
   password (open, or one is missing) is not joined. Capitals in a name do not matter (the owner's own first try had them wrong). 5 GHz is beyond the ESP32-S3; a
   sign-in page gives "No answer".
2. The time: NTP with its own small client (`Internet::askTime`), as ESP-IDF's would set the system clock, which times
   the always-on wakes. `time.cloudflare.com`, then `time.google.com`: public services; `pool.ntp.org` asks makers for a
   zone of their own. The clock is set when it is wrong by half a second or more, or two days after it was last set: the
   rate correction (`correctRtcRate`) needs two days between two settings.
3. The UTC offset now of the own zone's name, from Open-Meteo over plain HTTP (TLS costs heap and time; there is
   nothing secret in it). The portal's two next clock changes stay the first source: for a day around one the answer is
   ignored. So the internet takes over after a year without the portal, or when a country changes its rules. The world
   clock's other cities still need the portal. Without a zone name (an offset set by hand) nothing is asked.

4. The weather, in the same question as the offset, once a location is set (rounded to 0.1 degrees).
5. The seeing, from 7Timer, only while the Tonight part is ticked or a face has the observing icon. Without it the update still counts as done.
6. The sea, from Open-Meteo's marine service, only while one of its two parts is ticked, and not again by itself where there is none.
7. The air quality, from Open-Meteo's service for it, while its part is ticked or a face has its icon, or a corner its gauge or the UV index'.
8. The tide, from Open-Meteo's marine service, once a day, while the portal's setting asks for it and its part is ticked or a face has its icon or a corner its gauge.
9. The orbits of the space stations, from CelesTrak, a question each, while one of the two parts is ticked and the last one is older than 12 hours: both also for a face's station icon, the gauge or a face with the Earth, Tiangong only while its setting is on. The passes are then computed with the radio off.
10. The magnetic field, from NOAA, while its part is ticked or a face has the Kp icon or a corner the gauge; the Sun, likewise, while its part is ticked. Over HTTPS, below.
11. The earthquakes, from EMSC, while their part is ticked. Likewise.
12. The asteroids, from NASA JPL, and the launches, from The Space Devs, each while its part is ticked. Likewise.
13. The bright comet, from COBS, while the asteroids' part is ticked. Likewise.
14. The FM stations, from FMbassy, once a country is chosen in the portal and while the radio part is ticked. Likewise, seldom.
15. The short wave broadcasts, from EiBi, while the radio part is ticked: once a season, over plain HTTP.

What each costs, measured on 2027-01-01 (development build, five updates by hand, -53 dBm): the weather 0.25 s, the seeing 0.2 s, the sea 0.25 s,
the air 0.3 s, the tide 0.25 s, the magnetic field 0.8 to 1.3 s (with the first secure connection), the Sun 0.5 to 0.7 s, the earthquakes 1.7 s,
the asteroids 1.8 s, the launches 3.6 s, the comet 5.5 s.
**"A face" is one that is not hidden** (the owner, 2027-01-01): each of them can be swiped to away from any network, so its icons have
their data ready. Asking only for the chosen face was tried and left the icon empty there. With the default faces, all shown, the seeing, the air,
the magnetic field and the stations are so asked for even when their parts are hidden: 7 to 9 s a day at the 6 h interval.

## The weather

- **A service's own form stays in one file** (the owner, 2026-12-29: a change of a source's format should touch as little code as
  possible). `Weather` holds the watch's own kinds and units; the address, names, units and weather codes of Open-Meteo are only in
  `main/OpenMeteo.*`. A second source is another reader that fills a `Weather`. The reader does not care about the order of the
  fields and passes over unknown ones. A value that stops coming shows as "--" (or no rain) and the rest works; without the times, the temperatures
  or the weather codes the answer is refused, the last forecast stays and the update counts as "No answer".
  `tests/open_meteo_answer.json` is a real answer: after a change of format, take a new one and let the test say what is missing.
- 49 hours and 7 days in one answer of 3.4 KB, read in pieces of 256 bytes. Every value is hourly, also those of "Now": the page
  shows the hour it is looked at in, not the moment of the update hours ago. The nearest hour counts.
- Kept in RTC memory (the always-on face reads it at its minute wakes) and in an NVS partition of its own (`main/WeatherStore.cpp`, `docs/development.md`; written after an update that brought one, erased by the factory reset). Not shown
  when older than 36 hours, when the location has changed since (a save in the portal then asks at once), or while the internet is off.
- The place's name stands over the source on every part (the owner's wish), as the portal saved it; without one the coordinates asked for.
- The place is the watch's location in tenths of a degree; the days are those of the watch's zone, of the place when no zone name is set.
- Terms: Open-Meteo is free without a key for non-commercial use, up to 10,000 questions a day, its data under CC BY 4.0: the name stands
  under every part, the link in the help page and the README.
- Temperatures only in degrees Celsius, the wind in km/h.
- The nearest airport's measurement was left out (the owner, 2026-12-30): `docs/superpowers/specs/2026-12-29-internet-design.md`.

## The sea

- Two parts of the weather page: now (wave height, the way the waves go, period, water, current, the next 24 hours' waves) and six days
  (the highest wave, the water). Ticked by default, but **shown only where the service has a sea** (the owner, 2026-12-30): inland they are out of the
  page and the launcher whatever the settings say, and come by themselves after the first update at a place with a sea
  (`Display::decodeOrder`). The watch has no GPS: the place is the one set in the portal.
- `Sea::exists` is false when all wave heights are null. The watch remembers this with the place and does not ask again until the place changes;
  "Update now" asks. Some towns a few kilometres inland get the nearest sea (Serik, Tarsus), others none (Selçuk): the service's grid decides.
- Seven days in steps of three hours (`temporal_resolution=hourly_3`): one answer of 2.4 KB, 310 bytes in RTC memory; the days are made from the steps on the watch.
- The words for the waves follow the heights of the Douglas scale (0.1, 0.5, 1.25, 2.5, 4 m). The arrow points where the waves go, the row says where they come from.
- Real answers for the host test: `tests/open_meteo_sea_answer.json` (Nice), `tests/open_meteo_no_sea_answer.json` (Madrid).

## The air quality

- A part of the weather page, ticked by default (mock-up approved by the owner, 2026-12-31): the European index with its word and colour, the next
  24 hours as bars, the day's highest UV, PM2.5, desert dust, the plant with the most pollen of the day.
- From Open-Meteo's air quality service over plain HTTP (`OpenMeteoAir`), with the weather: three days by the hour, 4.4 KB, 600 bytes in the fast RTC memory.
  The models are Copernicus' (CAMS): 11 km in Europe, 45 km elsewhere; its name must stand beside Open-Meteo's.
- Pollen comes only for Europe (Ankara and Istanbul are in, Sydney is not) and in its season: "--" where unknown, "None" at 0.
- The same European index everywhere, whatever a country uses itself.
- A real answer: `tests/open_meteo_air_answer.json`.

## The tide

- A setting of the portal's location box, the watch's own rule by default (the owner, 2026-12-31): the rule needs an interval from a tide table and
  knows no heights, the sea model needs nothing and has them. Where the model has nothing the own rule stays, if its interval is set.
- Open-Meteo's `sea_level_height_msl` by the hour (`OpenMeteoTide`), yesterday and eight days, 3.7 KB over plain HTTP. Kept are only the high and low
  waters (`TideLevels`, 340 bytes): the tops of parabolas through the hours, a cosine between them. Once a day is enough: a week without a network still has a tide.
- Heights are from the mean of the nine days: the model's zero is 0.2 to 1 m off the coast's. In centimetres where the tide is under a metre. A turn of less than
  5 cm is no water; with less than one water a day the sea counts as one without a tide (as land, all null), and is not asked about again by itself.
- Compared with NOAA's tables for ten coasts of the USA (2026-12-31): the times off by 2 to 68 min (median of each place), mostly under 30 on open coasts and the most in
  harbours, the range right within 0.1 to 0.4 m, one place (Seattle) without data. The own rule with the best interval: 8 to 16 min on regular coasts, 50 to 67 on mixed ones.
  So the help says up to an hour, and not for navigation.
- Real answers for the host test: `tests/open_meteo_tide_answer.json` (Brest), `tests/open_meteo_no_tide_answer.json` (Ankara).

## The rain radar

- A part of the weather page, **hidden by default** (mock-up agreed on 2026-12-30): a circle of 150 km (122 in the turned picture), a pixel a kilometre, north on top,
  with rings, coasts and borders; the amber dot is the watch's own place. The text says whether it rains here, else how far and in which direction the nearest rain is.
- From RainViewer (`main/RainViewer.*`, no key, for personal use, its name shown; plain HTTP, as the check of its two servers' certificates took 7 s): a list of 13 pictures ten minutes apart, each a PNG of 512 x 512 around a place, 1 KB when
  dry to 65 KB, and one of where radars see. All of Turkey is covered; where none sees, thin stripes and "No radar here". Zoom 7 is its finest.
- **Asked for only by the part itself**, not with the updates: after a few hours a radar picture says nothing. When the part has been shown for a second and its
  picture is older than 5 minutes, or at a tap; meanwhile a percentage by the measured times of the parts shows (the owner, 2026-12-30). A tap brings the last hour (7 pictures) and plays it, a further one plays it again. Each time the watch joins the
  network anew. Nothing is kept over a deep sleep. Such an update asks for nothing else and leaves the updates' state alone; the event log has it as "radar".
- Read row by row (`RadarPicture`), unpacked by the ROM's inflater, into cells of a kilometre in the PSRAM (0.8 MB with 7 pictures).
- Rain counts from RainViewer's first blue on (its sand colours are weak echoes, often dry air above the ground), and only four cells together: single ones are mostly not rain.
- The map (`main/Coasts.c`, `tools/make_coasts.py`): Natural Earth 1:50m, simplified to 2 km (the owner, 2026-12-30: less room and work): 100 KB of the image; at 3 km the coasts lost their shape.
- Measured on 2026-12-30, development build: the newest picture 4.0 s after the wish (joined after 2.3 s), the last hour 7.4 s; over HTTPS 11.3 s and 14.6 s. The task's stack
  5.6 KB free, least internal heap 67 KB, the map 60 ms, the image 108 KB larger. The picture's rows on the stack overflowed it: they are in the PSRAM too.
- Trial of 2026-12-30, one evening: against the reports of airports in and near Turkey the radar showed all 4 wet ones inside its cover (3 more lie in Armenia, Georgia
  and Iraq) and 2 of 25 dry ones as wet.
- **Lightning** (mock-up approved by the owner, 2026-12-31): bolts on the newest picture, one for each square of 20 km with flashes of the last half hour, and the nearest
  in the text when it is within 50 km or nearer than the rain. From the Lightning Imager of Europe's MTG-I satellite, layer `mtg_fd:li_afa` of EUMETSAT's EUMETView
  (`main/EumetView.*`): no account, no key, HTTPS only. The watch asks for the same square as RainViewer's, so the same reader serves. It is no radar: the satellite sees all of Europe, Africa and
  the Middle East, also where no radar stands.
- Licence: EUMETSAT's [Data Policy](https://www-cdn.eumetsat.int/files/2025-02/45173%20-%20Data_Policy(1442019%20V1).pdf) puts its core data and all pictures of its map service under CC BY 4.0
  and asks for "Contains modified EUMETSAT Meteosat data [year]" (in the help; the name on the page).
- A picture holds five minutes and is there after 12 to 17 minutes; a span of time in one question gives a single picture, so three are asked for, 15 to 25 minutes back.
- Not asked for beyond 65 degrees from (0, 0): near the edge of the satellite's view it reports flashes that are none (December had many over northern Russia, more in June).
- Compared with 90 reports of thunder at Turkish and Greek airports in June and December 2026: a flash within 25 km in the 20 minutes before for 82, within 50 km for 86. Of 2416 reports
  without thunder at the same moments 75 had one within 10 km. A real storm read by the watch's code gave the same places as the plain pictures.
- **The rain shows first**, the lightning is added when it comes (the owner, 2026-12-31: the percentage stood still while the other server was asked): the main task takes the radar while the
  update still runs (`Internet::takeRadar`), the flashes come with the outcome. At most 12 s are given to them.
- Measured on 2026-12-31, development build: the rain 3.8 s after the tap, the three pictures (4.7 KB each without lightning) 2.9 to 8.1 s more, of it 0.9 s for the secure connection; least internal heap
  55.4 KB, the task's stack 7.3 KB free.

## The sky tonight

- The dark hours and the Moon are computed on the watch, the cloud is the weather's, only the seeing and the transparency are
  asked for. `Tonight::follow` computes the night once and keeps it in RTC memory until its darkness ends or the place changes
  (47 ms), `Tonight::judge` gives the verdict from what is kept, so the always-on face shows it without the network.
- **Seeing** has four grades of the watch's own; 7Timer's eight steps are joined two by two, in `main/SevenTimer.*` only. 24 steps of
  3 hours, not shown when older than 48 hours. A real answer: `tests/seven_timer_answer.json`.
- 7Timer is asked over plain HTTP at `astro.php`; its documented `api.pl` sometimes redirects to HTTPS. Free, without a key.
- **The verdict** counts only the dark hours that are left, so it can fall during the night. An hour with at most 25 % cloud is clear.
  Suitable (a full star): at least 3 clear dark hours (or three quarters of what is left) and a seeing and transparency that are not poor.
  Partly (a half star): at least 1 hour, or half of what is left. Else not suitable (an outline). These limits are our own choice, not a standard.
- Where the Sun does not go 18 degrees below the horizon, the four hours around the darkest moment count, at most "partly".
- The Moon is shown but is not in the verdict: it spoils galaxies, not planets or itself.
- Without a forecast there is no verdict, and no star on the face; without the seeing the clouds alone decide.

## The space stations

- Two parts of the sky page, ticked by default: the next pass that the eye can see, and up to seven coming ones. Not in the icon tray (the owner,
  2026-12-30).
- The ISS and Tiangong, the only two in orbit (2026-12-31; a new one is a `Passes::StationId`, its catalogue number and its name), in one order of
  time (`Passes::coming`); the next pass goes by its station's name, in the list Tiangong's times are cyan (mock-up approved by the owner,
  2026-12-31). The portal's setting for Tiangong is on by default: it costs about 0.5 s of radio and 0.4 s of computing an update, measured on 2026-12-31.
- CelesTrak gives only the orbit (423 bytes of JSON over plain HTTP, `main/CelesTrak.*`), the watch finds the passes itself: **the location is never
  sent**. Asked for every 12 hours, by hand after 3: CelesTrak refuses the same question within about two hours. Without an answer the
  last orbit serves for up to 7 days. Not part of the update's result.
- `main/Satellite.*` is SGP4 for low orbits, the only model these elements fit. `main/Passes.*` searches seven days for passes at least 10 degrees high
  with the Sun below -6 degrees and the station outside the Earth's shadow; at most 14 are kept.
- Host test: `tests/pass_reference.csv` from the sgp4 package and Skyfield (`tools/make_pass_reference.py`): places within 6 m, moments within 1 s.
- The angles are in double, the rest in float, which the chip has in hardware: one place takes 74 us (473 us all in double), the week's search 0.65 s
  (4.4 s at first; also by longer steps while the station is far below the horizon, the Sun's direction computed once a pass, and larger slices: a
  wait of one tick between two costs 10 ms). Measured on the board on 2026-12-30: the question takes about 0.5 s,
  the task's stack (now 12 KB) keeps 7.7 KB free since the outcome is filled in place (2026-12-31). An estimate, not measured: under 0.1 mAh a day.
- The search runs in the update's task with the radio off, in slices, so that PWR can end it. The passes and the orbit (884 bytes a station) are in the
  **fast** RTC memory (`RTC_FAST_ATTR`): the slow one had only about 100 bytes left with them. Deep sleep keeps the fast one on anyway, as it is part of the heap.

- The next pass part shows one station; a sideways swipe changes to the other (the owner, 2026-12-31: with the earliest pass alone Tiangong was
  never seen there, as it often has one visible pass in a week). It starts with the one that comes first.

## The Sun and the magnetic field

- Two parts of the sky page, ticked by default (the owner, 2026-12-30): the Sun with its spots, the day's strongest flare, the
  solar wind; Kp of the day gone and the forecast of two days, NOAA's scales and whether an aurora can be seen from the place. The place is not
  sent. Nothing is shown from data older than 36 hours (`SpaceWeather::MaxAgeHours`).
- All from NOAA's Space Weather Prediction Center: public domain, no key. Kp and its forecast, the scales, the flares of 7 days, the solar wind and
  the regions; the last answer holds a month (92 KB), the newest day first, and is left after that day (`JsonReader::enough`).
- Whole Kp by rounding (4.67 is 5). Green to 3, yellow 4, orange 5 and 6, red from 7; the always-on face has no orange and takes yellow.
- The aurora is a rough rule: the highest Kp of the coming day against the magnetic latitude, "on the horizon" up to 10 degrees outside the oval's edge.
- The spots stand where NOAA saw them at the start of the day, the Sun's lean towards us included (0.4 degrees exact), its turning since then not.
- The Kp icon stands in the default face with the Sun's day and the Earth. From Kp 4 two pairs of the same lines stand around the Suns of the Sun's
  day and the rings, in the page's own colour of the Sun.
- Host test with real answers: `tests/SpaceWeatherTest.cpp`, `tests/swpc_*_answer.json`.

## The earthquakes

- A part of the sky page: up to seven of the last 14 days, the newest first: magnitude (orange from 4, red from 5), distance and direction, the day.
  No warning and no sound, only a sign in the face's tray (`docs/face.md`); the data is minutes to hours old.
- **Two rings** (the owner, 2026-12-30): all from M 3 within 300 km, and the strong ones from M 5 up to 600 km. All four numbers are set in the portal
  (`Quakes::Limits`); far 0 is off. The page's small line tells what was asked for.
- From the European-Mediterranean Seismological Centre (EMSC), no key; other services know the small ones only in their own country. It has no filter of the magnitude by
  the distance, but a smallest and a largest distance: two questions over one connection. The place is sent rounded to 0.1 degrees; the distances are
  computed on the watch from the exact one.
- Without a single earthquake the service answers 204 and no list: that counts as answered. It ignores `Range`; 60 events (32 KB) in one piece were
  read well on the board with the PSRAM. Explosions, mines and landslides are left out (`evtype`).
- In a long series the last row keeps the strongest of the older ones (`Quakes::add`): on 2026-12-30 Crete had 60 from M 3 in three days.
- Changed numbers or a new place ask again when the portal ends. Nothing is shown from data older than 36 hours.
- Measured on 2026-12-30: the whole HTTPS part with NOAA's questions 3.5 s, least internal heap 73.7 KB, the task's stack 2.8 KB free.
- Host test with a real answer: `tests/QuakesTest.cpp`, `tests/emsc_answer.json`.

## The asteroids and the launches

- The sky page's last two parts (mock-ups approved by the owner, 2026-12-30), **not ticked by default** (the owner, 2026-12-30: of little use every day, and the update gets
  shorter); all other parts of this page are. The same for every place: the location is not sent.
- **Asteroids** from NASA JPL's close approach service (`cad.api`, no key, 2.2 KB): 30 days ahead, up to 10 Moon distances, 12 kept, five shown; the last two that
  are over stay in grey while enough are to come. Passes whose time is uncertain by days (`t_sigma_f` with a `_`) are left out. The size is
  estimated from the brightness (a reflected part of 0.14), good to a factor of about two. Asked for once a day and by hand,
  shown up to 7 days old, as the ways are known long before.
- **Launches** from Launch Library 2 (no key, 15 questions an hour for each address, 7 KB for seven). Version 2.2.0 on purpose: the short list
  of 2.3.0 has no launch site, its long one takes 9 KB a launch. If 2.2.0 ends, change `main/LaunchLibrary.*` only. A launch is sure when its status is
  not "to be determined", "to be confirmed" or "hold" and its time is known to the minute; else it is grey, the day with a question mark.
  Asked for twice a day and by hand (the owner, 2026-12-30). Not shown when older than 36 hours: launches move often.
- Its server's certificate chain ends in GTS Root R4 signed by an old GlobalSign root that ESP-IDF's bundle no longer has; GTS Root R4 itself is in it.
  `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_CROSS_SIGNED_VERIFY` lets the check end there. Without it: "No matching trusted root certificate found".
- Measured on 2026-12-30, development build: the asteroids 1.8 s, the launches 2.8 s, each with a connection of its own; the whole HTTPS part 7.4 s,
  the update 12.8 s, least internal heap 68.7 KB. With both parts hidden and no comet asked for: 8.5 s by hand, against 19.3 s. The checks need more stack: the task has 12 KB now, 4.4 KB of it never used.
- Host test with real answers: `tests/AsteroidsTest.cpp`, `tests/jpl_cad_answer.json`, `tests/launch_library_answer.json`.

## The bright comet

- No part of its own (the owner, 2026-12-30): one that binoculars show takes the first row of the asteroids' part (name, magnitude, its best moment in the dark with
  direction and height) and is a sign on the Sun's orbit on the Earth face, in its direction (`TimeFaces::cometAt`), on both faces. Only the brightest.
- From the planner of COBS (`main/Cobs.*`, no key, HTTPS only; mock-up and source approved by the owner, 2026-12-30): to magnitude 8, at least 10 degrees high tonight, and observed in the last
  30 days (`filter=1`), as predictions alone can be wrong by magnitudes. Without `alt` the service ignores the place. The place is sent rounded to 0.1 degrees.
  MPC's elements (168 KB, predicted brightness) are not needed.
- Its data is under CC BY-NC-SA 4.0: not for a commercial use; the credit stands in the README and the help, "COBS" under the row.
- The best moment is computed on the watch, in steps of 10 minutes (Sun below -12 degrees), so that it stays right for the 72 hours the answer is shown. Asked for once a day and by hand,
  only while the asteroids' part is ticked, also for the face (the owner, 2026-12-30: comets are too rare to ask for each day otherwise).
- Measured on 2026-12-30, development build: 5.3 s, of which the server takes 1.5 s and the check of a chain of four certificates most of the rest; the update
  with everything by hand 19.3 s, least internal heap 68.4 KB, the task's stack 4.0 KB free.
- There is seldom one: the development command "y 32" shows a made-up one, also in the fixed scene. Host test: `tests/AsteroidsTest.cpp` with the
  service's answer of 2024-10-16 (C/2023 A3), `tests/cobs_answer.json`.

## The FM stations

- The first screens of the radio part (`docs/pages.md`): the stations within 35 km, by frequency, at most 120. Off by default; a country (a state in the
  United States and Brazil) is chosen in the portal, as its file is what is asked for. The place is not sent: the watch picks the stations itself.
- From the files of [FMbassy](https://github.com/cariacou/FMbassy) (`main/FMbassy.*`, read by `main/CsvReader.*`): the transmitters, then the stations'
  names. No key. Many countries are CC BY 4.0, the whole only non-commercial, Turkey's rows without a stated licence; the owner decided to use it with the source
  shown under the list (2026-12-31). The list does not ship with the firmware. FMLIST needs a written permission.
- **Seldom, as it hardly changes** (the owner, 2026-12-31): at once for a new place or country, else after 180 days, by hand after 30; only in active mode or on USB,
  as it is the longest answer of all. The server answers "not changed" (ETag), but each row has the date it was last seen, so each
  version of the list is another file: not used.
- The list (3.1 KB) is in the PSRAM and in NVS. The pages point at it, so a new one goes into the same memory with the display locked. An
  answer that did not come whole is dropped, the old list stays. This step may take 60 s beyond the update's 30.
- Measured on 2026-12-31, development build: Turkey 267 KB in 6.5 s, the whole update by hand 16.2 s, least internal heap 58.6 KB, the task's stack
  7.8 KB free. The longest file, Italy's 888 KB, would take about 25 s (an estimate).
- Host test: `tests/RadioTest.cpp` with cuts of the real files.

## The short wave broadcasts

- What is on air now on the radio part's short wave screens (mock-up approved by the owner, 2026-12-31). From the season's file of
  [EiBi](http://www.eibispace.de/) (`main/EiBi.*`): one file for the whole world, whose README allows the use in other software. The site has no HTTPS and nothing
  secret is asked. No service was found that filters it, so the watch does: it reads the file as it comes and keeps its own part (`main/ShortList.h`).
- Kept: broadcasts beamed to an area around the place (EiBi's area codes, each a circle of our own estimate), in the broadcast bands, on regular days. Left out:
  jammers, ships, digital (DRM) ones, and stations with their transmitter in the Netherlands, Finland, Denmark, Norway or Belgium: these are small hobby and pirate stations
  listed day and night on many frequencies, which filled half of the first screens.
- **Once a season**: the lists change on the last Sundays of March and October. Asked for at the change, for a place 300 km away or more, and by hand after 30 days; only in active mode or on USB.
  A new season's file may come late: the one before is taken then.
- Up to 160 names and 1200 rows (22 KB) in the PSRAM and in the flash partition "radio" (`docs/development.md`).
- Measured on 2026-12-31, development build: 488 KB in 8.1 and 11.4 s, 516 broadcasts of 44 stations for Anatolia, least internal heap 56.6 KB, the task's stack 7.8 KB free.
- Host test: `tests/RadioTest.cpp` with a cut of the winter file (`tests/eibi_b26.csv`).

## HTTPS

- Only where a service answers nothing else (NOAA sends plain HTTP on to HTTPS). The certificate is checked with ESP-IDF's bundle.
- A new connection takes about 0.9 s, a further question over the same one about 0.1 s: `fetch( ..., keep )`.
- **An answer is asked for in parts of 4 KB** (HTTP `Range`): a server encrypts up to 16 KB as one block, which has to be in the internal heap in one
  piece, and there was no such piece in active mode (the first try failed there). Since the PSRAM (docs/hardware.md, 2026-12-30) there is room;
  the parts stay, as they work. Of five services tried only one agrees to smaller blocks.
  A service that knows no parts (EMSC) sends its answer whole.
- `CONFIG_MBEDTLS_DYNAMIC_BUFFER` and its two companions keep the buffers and certificates in the heap only while needed.
- Measured on the board on 2026-12-30: both questions 1.3 to 1.4 s (35 KB), the whole update 6.6 to 6.8 s, least internal heap 11.9 KB, the task's
  stack (then 10 KB) 3.2 KB free; with the PSRAM 74 KB least internal heap. The image grew by 85 KB, mostly the certificates.

The Wi-Fi part shows the last outcome; the event log keeps each one (`EventLog::Internet`: the result, by itself or by
hand, the time until joined and in all). Host command (development build): `u` starts one.

## Measured

2026-12-29, development build: 2.5 s from the start to "no known network" (the scan of all channels), the task's stack
3.1 KB free of 6 KB. With the owner's network (-53 dBm): 4.6 to 5.0 s until joined, 4.9 to 5.4 s in all; a wrong password
ends after 5.9 s. In an always-on wake it set back a clock put 9 s wrong and an offset put 1 h wrong. The portal's search
takes 2.9 s, the computer joined to the watch stays joined. With the weather: joined after 4.6 to 4.7 s,
5.0 to 5.1 s in all, the task's stack 2.4 KB free. With the seeing too (5.4 KB): 5.5 s in all, 2.1 KB free; with the sea (2026-12-30) 5.7 to 6.2 s, 1.8 KB free. Not tried (the owner chose to skip it): a hidden network, PWR during an update, and an
update before the power-off with always-on off.

2026-12-30, the steps of joining, development build (-58 dBm, channel 10): the Wi-Fi's start 0.1 s; a scan of all channels 2.5 s (1.4 s with 40 ms a channel at
most, the known network still found); of one channel 0.1 s, with the default 120 ms 0.2 s; from the scan's end to an address 2.1 s.
With the known channel: no network 0.37 s in all (before 2.6 s), a whole update 4.4 to 4.5 s (all channels 6.6 to 7.7 s).
