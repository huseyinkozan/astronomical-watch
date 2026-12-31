# Sources of the calendars, the hours and the time faces

What each rule, date or name on the watch rests on. Hardware sources are in `docs/hardware.md`, data and licences in `README.md`,
formulas beside their code. **Read**: the page or paper itself was read; **summary**: only a search summary or a short excerpt, so check it before building more
on it. Links checked on 2026-12-26. Add a row in the change that adds the feature.

## Time faces and dials (v0.0.13)

| Feature | What was taken | Source | |
|---|---|---|---|
| Sundial | hour lines: tan(angle) = sin(latitude) x tan(hour angle) | [Wikipedia, Sundial](https://en.wikipedia.org/wiki/Sundial) | summary |
| Star clock (nocturnal) | the line from Polaris through the Dipper's pointers on a 24-hour dial turned by the date | [mysundial.ca](http://www.mysundial.ca/tsp/nocturnal.html) | summary |
| Italian, Babylonian hours | equal hours from sunset and from sunrise; 24 less the Italian hour is the daylight left | [mysundial.ca](http://www.mysundial.ca/tsp/hours.html) | summary |
| Japanese hours | six parts of the day and six of the night, named by animals | [Wikipedia, Japanese clock](https://en.wikipedia.org/wiki/Japanese_clock) | read |
| 24-hour dial | one hand, noon at the top, a band for day and night | [Wikipedia](https://en.wikipedia.org/wiki/24-hour_analog_dial) | summary |
| Ezani time | 12:00 at sunset; ended by law 697 (in force 1926), whose first article starts the day at midnight | [TBMM, law 697](https://www5.tbmm.gov.tr/tutanaklar/KANUNLAR_KARARLAR/kanuntbmmc004/kanuntbmmc004/kanuntbmmc00400697.pdf) | summary |
| Base-twelve digits ↊ ↋ | Isaac Pitman, 1857: 2 and 3 turned by 180 degrees; in Unicode 8.0 (2015) | [Wikipedia, Duodecimal](https://en.wikipedia.org/wiki/Duodecimal) | read in part |
| Binary clock | a digit in 8-4-2-1, or the hours and minutes as whole numbers | [Xfce's panel clock](https://github.com/xfce-mirror/xfce4-panel/blob/master/plugins/clock/clock-binary.c), modes decimal and sexagesimal | read |
| Time in words | the idea only: a clock that says "quarter to eight" | [Xfce](https://docs.xfce.org/xfce/xfce4-panel/clock), KDE and GNOME's "fuzzy clock"; words and the table of letters our own | summary |
| Base 16 clock | the hours and minutes in base 16 | [wmhexaclock](https://www.dockapps.net/category/time) | summary |
| Planet of the hour, of the weekday | the order Saturn to Moon; 24 hours leave 3 over, which gives the weekdays their planets; hours from sunrise | [Wikipedia, Planetary hours](https://en.wikipedia.org/wiki/Planetary_hours) | read in part |
| Meteor showers: the Sun's longitude at the peak, radiant, meteors an hour | table 5; its hour for the Eta Aquariids (09 h) does not fit its own longitude, which is used | [IMO, Meteor Shower Calendar 2027](https://www.imo.net/files/meteor-shower/cal2027.pdf) | read in part |
| Long wave stations on air, short wave bands open by day and by night | stations of 2026; Morocco from one source, Algeria not always on air | [Wikipedia, Longwave](https://en.wikipedia.org/wiki/Longwave), [Shortwave bands](https://en.wikipedia.org/wiki/Shortwave_bands) | read in part |
| The rain radar's map | coasts and borders 1:50m, simplified to 2 km | [Natural Earth](https://www.naturalearthdata.com/) | data |
| The Earth's picture | land 1:110m | [Natural Earth](https://www.naturalearthdata.com/) | data |

Division, Calendar, Hourglass, Sand star, Spiral, Tower and the Sun's day are our own designs. Why the day has 24 hours (background, not used
in code): [Hour](https://en.wikipedia.org/wiki/Hour), [Decan](https://en.wikipedia.org/wiki/Decan); the word "saat":
[Nisanyan](https://www.nisanyansozluk.com/kelime/saat).

## Hijri months and prayer times

| Feature | What was taken | Source | |
|---|---|---|---|
| Local crescent | the visibility criterion | M. Sh. Odeh, Experimental Astronomy 18 (2004) | in the code |
| Diyanet's months | the 1978 Istanbul rule; checked against its published month starts | `tests/diyanet_month_starts.csv` | tested |
| Prayer times | Diyanet's angles and safety margins (temkin) | [Diyanet](https://vakithesaplama.diyanet.gov.tr/temkin.php), [criteria](https://awqatsalah.com/sub/34/tespit-kriterleri) | read |

## The start of the day

| Count | Day begins | Source | |
|---|---|---|---|
| Hijri, Hebrew | sunset | [Calendrical Calculations, notes](https://www.cs.tau.ac.il/~nachum/calendar-book/Warnings.html) | summary |
| Turks, before and after Islam | sunset | Aksu (below), section on the Celali calendar | read |
| Animal calendar of the astronomers | midnight; the Rat's double hour is 23 to 1 | van Dalen (below), section 4 | read |

## The Calendar page

| Part | What was taken | Source | |
|---|---|---|---|
| Rumi | the Julian calendar with a year 584 less, from 1 March (14 March); the state moved it to Gregorian days in 1917, the wall calendars' custom goes on | [Wikipedia](https://en.wikipedia.org/wiki/Rumi_calendar), Ozen (below) | read in part |
| Iran | the year begins on the day of the equinox if it falls before noon in Tehran, else the next | the 33-year cycle of leap years gives the same days from 2019 to 2060 (host test); M. Heydari-Malayeri, [A concise review of the Iranian calendar](https://arxiv.org/abs/astro-ph/0409620) (2004) | summary |
| Hebrew | the molad and the four postponements | [Wikipedia](https://en.wikipedia.org/wiki/Hebrew_calendar) | summary |
| Chinese | new moons by Beijing's date, the solstice in month 11, the leap month (GB/T 33661-2017); computed with Skyfield and JPL's DE440s into a table | [Y. T. Liu, Rules for the Chinese Calendar](https://ytliu0.github.io/ChineseCalendar/rules.html) | summary |
| Indian, Ethiopian | month lengths and leap years | [Indian national calendar](https://en.wikipedia.org/wiki/Indian_national_calendar), [Ethiopian calendar](https://en.wikipedia.org/wiki/Ethiopian_calendar) | read in part |
| Julian day, decimal time | definitions | [Julian day](https://en.wikipedia.org/wiki/Julian_day), [Decimal time](https://en.wikipedia.org/wiki/Decimal_time) | read in part |
| Animal years | the Turkic year from 22 December (older) and 21 March (later) | Aksu, citing Kafesoglu 1997 and Kulcu 2015 | read |
| Chinese element of the year | the cycle of 60 | [Sexagenary cycle](https://en.wikipedia.org/wiki/Sexagenary_cycle) | read in part |
| Folk calendar: periods | Hizir and Kasim days, zemheri, cemres, kocakari cold, eyyam-i bahur, pastirma summer: the column of almanac dates | Koc and Keskin (below), table 1 | read |
| Folk calendar: hamsin, sitte-i sevir, storks, vine pruning, barley | dates | Ozen (below) | read |
| Folk calendar: old month names, vintage | names in Anatolia, 19 October | Aksu | read |

- B. Tezcan Aksu, *Sekizinci Yuzyildan Gunumuze Takvimlerimiz*, Uluslararasi Turk Lehce Arastirmalari Dergisi 1/1 (2017), 1-14:
  [dergipark 490546](https://dergipark.org.tr/tr/download/article-file/490546)
- T. Koc, N. Keskin, *Uzunkopru'de Halk Takvimi ve Sicaklik Iliskisi*, Balikesir Universitesi Sosyal Bilimler Dergisi 5 (2001):
  [dergipark 864528](https://dergipark.org.tr/tr/download/article-file/864528)
- K. Ozen, *Sivas Halk Takvimi*: [kutluozen.com](https://kutluozen.com/sivas-halk-takvimi/)
- B. van Dalen, E. S. Kennedy, M. K. Saiyid, *The Chinese-Uighur Calendar in Tusi's Zij-i Ilkhani*, ZGAIW 11 (1997), 111-151:
  [bennovandalen.de](http://www.bennovandalen.de/Publications/van-Dalen-et-al.-1997---Chinese-Uighur-Calendar.pdf)

Where they disagree:

- Cemres: Aksu gives 7, 14 and 21 February, the Rumi dates; the other two 20 and 27 February and 6 March, which also fit Aksu's own count of Kasim days (105,
  112, 119).
- Sitte-i sevir: Ozen has 21 to 26 April in the almanac's list and 20 to 25 in the villages'; Aksu 20 to 25. The watch takes the first.
- Zemheri: 21, 22 or 23 December; Koc and Keskin's almanac column and Ozen have 22.
- Ram joining (koc katimi) and the storms differ by weeks: left out.

## Radio stations

The tables of `main/Radio.cpp`, winter of 2026/27. Check them with each new year.

| Part | What was taken | Source | |
|---|---|---|---|
| Medium wave: Europe, Middle East, Africa | hours, powers, places | the BDXC's [guides](https://bdxc.org.uk/) to medium wave in Europe, the Middle East, Africa and the UK, compared with [EiBi](http://www.eibispace.de/) | read |
| Medium wave: United States, Australia, Japan | places, powers | [FMbassy](https://github.com/cariacou/FMbassy)'s medium wave list | read |
| Medium wave: China (except 1521 kHz), Sri Lanka, India, Korea, Kyrgyzstan; Algeria's 531 kHz | hours from EiBi; the powers | not checked with a source: they only decide how far a station is shown | **unchecked** |

Saudi Arabia's and Iran's stations for their own country are left out: the BDXC's guide calls its data on them historical. Romania sends with half its power from 04 to 20 UTC.
