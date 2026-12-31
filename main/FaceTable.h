#pragma once

#include <cstdint>

#include "Astronomy.h"
#include "Hijri.h"
#include "Sky.h"
#include "Tide.h"
#include "TideLevels.h"
#include "Zones.h"

// What the face slots need beyond the clock, taken when the sky day is computed: today's and
// tomorrow's sunrise, sunset and prayer times, today's and tomorrow's Hijri date, the day counters and the
// world clock cities. The always-on face keeps a copy in RTC memory (no pointers), so that the
// minute wakes show the next event without computing the sky day (about 0.9 s).
class FaceTable
{
public:
    // Kind of an event; a prayer is PrayerEvent + Sky::Prayer.
    enum Kind : uint8_t
    {
        SunriseEvent,
        SunsetEvent,
        PrayerEvent
    };

    struct Event
    {
        int64_t time;  // Unix time
        uint8_t kind;
    };

    static const int MaxEvents = 16;
    static const int CounterCount = 4;
    static const int CityCount = 3;
    static const int NameLength = 24;

    Event events[MaxEvents];
    int count;
    int64_t validUntil;  // the end of tomorrow: later events are not in the table
    int eventsDay;       // the first day of the events (days since 1970-01-01, local)
    int localDay;        // the day of the Hijri date (days since 1970-01-01, local)
    int hijriDay;        // 0: unknown
    int hijriMonth;      // 0: no date
    int hijriYear;
    Hijri::Date hijriNext;   // tomorrow's; its day 0: unknown
    bool hijriFromSunset;    // the Hijri day begins at sunset (Settings::HijriSunset), else at midnight
    int counterDays[CounterCount];
    char counterNames[CounterCount][NameLength];  // empty: no counter
    int counterSavedDays[CounterCount];            // the day each was saved, 0: unknown
    Zone cityZones[CityCount];
    char cityNames[CityCount][NameLength];        // empty: no city
    char bloodType[32];  // from the emergency card (EmergencyCard::FieldSize), empty: not filled in
    bool emergencyCard;          // the card has any field filled in
    // The menstrual cycle for its corner gauge and icon (CyclePages): the current cycle's first
    // day (0: none), its mean length, its bleeding days and fertile window (cycle days, 0: none).
    int32_t cycleStart;
    int16_t cycleLength;
    int8_t cyclePeriod;
    int8_t fertileFirst;
    int8_t fertileLast;
    // The tide for its gauge and icon (Tide): the Moon's upper transits from Sky::Day and the
    // place's interval (Tide::Off: not set).
    int64_t moonTransits[Tide::TransitCount];
    int16_t tideInterval;

    // The next night of a large meteor shower for its icon (CornerNews): the local noon it begins with, and its best hour, 0: none.
    int64_t showerNoon;
    int64_t showerBest;

    // The tide's inputs from the day: off without a location (at longitude 0 the times would be
    // hours off) or without the interval (Tide::Off).
    void setTide( const Sky::Day &day, int intervalMinutes, bool located );
    // The tide at `now` by `levels` (null: none), else by the own rule; not valid without the interval or the transits around it.
    Tide::State tide( int64_t now, const TideLevels *levels ) const;

    // Tomorrow's sun and prayer times are computed here (Astronomy::sunDay, Sky::prayerTimes),
    // not with a whole Sky::computeDay.
    void build( const Sky::Day &today, int utcOffsetMinutes, const Astronomy::Observer &observer, int ishaAngle );

    // On a local day other than the events' first (the always-on face's minute wake): the events
    // of `day` and the next, computed; the Hijri day moved on while the month certainly lasts (29
    // days), else unknown. The counters and the cities stay. True on such a new day.
    bool follow( int day, int utcOffsetMinutes, const Astronomy::Observer &observer, int ishaAngle );

    // Whether the next Hijri day has begun at `now`, on local day `today`: today's sunset is past and
    // the day counts from sunset. A sunset after midnight (high latitudes) does not count: the day
    // changes at midnight then, as without any sunset.
    bool hijriEvening( int today, int64_t now ) const;
    // The Hijri date at `now`; false when there is none. Its day is 0 when it is not known (after a
    // 29th that the always-on face reached by itself). `second`: seconds since that day began.
    bool hijri( int today, int64_t now, Hijri::Date &date, int &second ) const;

    void setCounter( int index, const char *name, int day, int savedDay = 0 );
    void setCity( int index, const char *name, const Zone &zone );

    // The first sunrise or sunset (`prayer` false), or prayer time (true), after `now`; false when
    // there is none in the table or `now` is past its end.
    bool next( int64_t now, bool prayer, Event &event ) const;
};
