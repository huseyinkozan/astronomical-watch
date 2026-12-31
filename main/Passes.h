#pragma once

#include <cstdint>

#include "Astronomy.h"
#include "Satellite.h"

// The coming passes of a space station that the eye can see: higher than 10 degrees, the sky dark, the station in the Sun
// (docs/internet.md). Searched in slices, as a week takes a while on the watch. Plain C++ for the host tests.
class Passes
{
public:
    static const int Days = 7;
    static const int MaxAgeDays = 7;  // of the elements: older ones miss by too much
    static const int MaxCount = 14;

    // The stations in orbit with a crew.
    enum StationId
    {
        Iss,
        Tiangong,
        StationCount
    };
    static const int TrackCount = 9;

    // On the sky as seen from below, a circle of radius 100: north on top, east on the left.
    struct Point
    {
        int8_t x;
        int8_t y;
    };

    enum Moment
    {
        Appears,
        Highest,
        Vanishes,
        MomentCount
    };

    struct Pass
    {
        int32_t times[MomentCount];     // seconds after List::from
        uint8_t altitudes[MomentCount]; // degrees
        uint8_t winds[MomentCount];     // 0 north, 1 north-east, ... 7
        Point whole[TrackCount];        // over 10 degrees, also in the shadow
        Point seen[TrackCount];
    };

    struct List
    {
        int64_t from;  // Unix time of the search's start, 0: none
        int count;
        Pass passes[MaxCount];

        // The first pass not over at `now`, -1: none.
        int next( int64_t now ) const;
    };

    // What is kept, in RTC memory and in NVS (WeatherStore), as it is: the elements and the passes found with them.
    struct Station
    {
        Satellite::Elements elements;
        int16_t latitude;  // of the passes, tenths of a degree (Weather::tenths)
        int16_t longitude;
        List list;
    };

    // A pass of one of the stations.
    struct Coming
    {
        int station;
        int pass;
    };

    // The next passes of all stations by their time, up to `most`; `stations` holds StationCount of them, null: not known.
    static int coming( const Station *const *stations, int64_t now, Coming *found, int most );

    // Starts a search from `now`; false without usable elements.
    bool start( const Satellite::Elements &elements, const Astronomy::Observer &observer, int64_t now );
    // One slice, half a day of the sky; true when the search is over.
    bool step();
    const List &list() const;

private:
    double altitude( int64_t time ) const;
    bool visible( int64_t time ) const;
    // The last second from `good` towards `bad` that keeps the pass visible (or, without `lit`, over the lowest altitude).
    int64_t edge( int64_t good, int64_t bad, bool lit ) const;
    void addPass( int64_t rise, int64_t set );
    void track( int64_t from, int64_t to, Point *points ) const;

    Satellite m_satellite;
    Astronomy::Observer m_observer = {};
    int64_t m_at = 0;
    int64_t m_end = 0;
    int64_t m_sunAt = 0;  // the next look at the Sun
    Satellite::Direction m_sun = {};
    List m_list = {};
};
