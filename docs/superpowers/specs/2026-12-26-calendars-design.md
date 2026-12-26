# Calendar page and the start of the Hijri day: design

Agreed in parts with the owner on 2026-12-26; this document waits for the owner's approval. Mock-ups: `2026-12-26-calendars/sheet.png`
(made by its `mock.py`).

## Intent

The time faces brought other counts of the hours; this page brings the other counts of the day and the year, for users anywhere. And the
Hijri date may change when the Hijri day really does: at sunset.

Not wanted: the weekday, alarms, day counters or gauges of the civil year moving with the sunset; fortunes of the animal years; weather forecasts from
the folk calendar.

## The start of the Hijri day

- A setting "Hijri day begins": **at sunset (default, the owner's choice)** or at midnight; in the portal beside the Hijri method.
- It moves the Hijri date texts and month gauge of both faces, the Moon part's Hijri row, and on the Hijri calendar the ring of today and the
  Ramadan count. From sunset until midnight they show the next day's.
- It does not move: the civil date, the weekday and its planet, alarms, day counters, the cycle page, and the religious days, which Diyanet dates by
  the civil evening on which a kandil begins.
- Without a location, or on a day without a sunset, the day changes at midnight.
- `FaceTable` also gets tomorrow's Hijri date, as the evening of a 29th needs it.
- The release notes say that the date now changes at sunset.

## The Calendar page

An eighth page of the launcher, its last; its parts can be ordered and hidden as on the others. Eight is the limit of `PartOrder`. An order
saved with seven pages keeps its order and gets the new page at its end.

1. **Today**: the date in eight counts.
   | Row | Rule | Day begins |
   |---|---|---|
   | Hijri | the watch's method | the setting |
   | Rumi | Julian day and month, year = Gregorian year - 584 (Julian year from 1 March; from 1 January since 1918) | midnight |
   | Iran | year from the March equinox before or after noon in Tehran | midnight |
   | Hebrew | the fixed arithmetic calendar | sunset |
   | Chinese | month and day by Beijing's new moons, leap month marked | midnight |
   | Indian | the national Saka calendar | midnight |
   | Ethiopian | 12 months of 30 days and 5 or 6 days | midnight |
   | Julian day | the day number that begins at noon UTC | noon UTC |
2. **Animal calendar**: a ring of the twelve animals. In the middle the year's animal by three year starts, each in its row: 21 March (the later Turkic
   one), 22 December (the older one), the Chinese new year with its element; and the animal of the double hour (Rat 23 to 1). The two Turkic
   years are framed on the ring; they differ from 22 December to 20 March.
3. **Planetary hours**: the hour now, the two before and the five after it, with beginning and planet. Needs a location.
4. **Old hours**: ezani, Italian, Babylonian, seasonal, Japanese, Chinese and Turkic double hour, Ethiopian, decimal. Rows that need the Sun show
   "--" without a location.
5. **Folk calendar** (of Anatolia): the half of the year and its day, the old month and its day, then what lasts now (amber) and the next days with
   date and days left.

   | Day or period | Date |
   |---|---|
   | Hizir days / Kasim days | 6 May to 7 November / 8 November to 5 May |
   | Zemheri (Erbain, 40 days) / Hamsin (50 days) | 22 December to 30 January / 31 January to 21 March |
   | Cemre: air, water, earth | 20 February, 27 February, 6 March |
   | Storks arrive / vines are pruned | 28 February / 9 March |
   | Kocakari cold / Sitte-i sevir | 11 to 17 March / 21 to 26 April |
   | Nevruz (barley is sown) / Hidirellez | 21 March / 6 May |
   | Solstice / Eyyam-i bahur | 21 June / 1 to 8 August |
   | Vintage / Pastirma summer | 19 October / 11 to 26 November |

   Old months begin on the 14th (Rumi months): Zemheri, Gucuk, Mart, Abrul, Mayis, Kiraz, Orak, Harman, Ilkguz, Ortaguz, Koc, Karakis.
   Names vary from place to place; the help says so, and that the dates are tradition, not a forecast.

## Approaches

- **Where:** a page of its own (chosen); more parts on the clock page (it has seven of at most eight); on the information page (it would mix
  reference tables with the day's sky data).
- **Chinese months:** a table made on the computer (chosen: four bytes a year, no computation on the watch, checked against known leap months); or new moons and
  solar terms on the watch (seconds of computation, and wrong near a midnight in Beijing).

## Code

- `main/Calendars.*`: dates from a day number, the animals, the folk calendar; plain C++, host-tested. `main/ChineseMonths.*`: the generated table, 2020 to 2060, from
  `tools/make_chinese_months.py`; outside it the row shows "--".
- `main/CalendarPages.*`: the page as `PlanetPages`; four `TablePart`s and one drawn object. Built when opened, freed as the others. The
  hours come from `Corners` and `TimeFaces` where they exist already.
- Texts in English and Turkish, portal and help, site row with `since`.
- No new wake and no new task: everything follows the active mode's update, the always-on face only reads the Hijri date.

## Tests

- Each calendar against known dates, among them leap years and new years: Chinese leap 6 of 2025 and leap 11 of 2033, the new year of 6 February 2027 (a
  new moon minutes before midnight in Beijing), Nowruz 1404 (an equinox after noon), Hebrew years of all lengths.
- Hijri day: before and after sunset, a 29th and a 30th, no location, no sunset, after midnight on the always-on face.
- An order saved with seven pages. On the board: both languages, heap with the portal open, the always-on date at a sunset.

## Sources

- Folk calendar: the study of Uzunkopru's folk calendar and temperature (dergipark.org.tr, article 864528, its table of almanac dates); K. Ozen, Sivas folk
  calendar (kutluozen.com); B. Tezcan Aksu (dergipark.org.tr, article 490546), who gives the cemres by their Rumi dates, for the old months and the vintage.
  Left out, as the sources disagree: koc katimi (5 October to 20 November) and the storms.
- Year starts of the animal calendar: Aksu. The double hours: van Dalen, Kennedy, Saiyid 1997 (Tusi's Zij-i Ilkhani).
