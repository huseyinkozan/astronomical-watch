#pragma once

#include <cstdint>

#include "Astronomy.h"

// The earthquakes around a place, from the last internet update (docs/internet.md). Plain C++ for the host tests.
struct Quakes
{
    static const int Days = 14;
    static const int MaxCount = 7;  // the rows of its page
    static const int MaxAgeHours = 36;

    // Which ones count: all from `nearMagnitude` on up to `nearKm`, and the stronger ones from `farMagnitude` on up to `farKm`.
    struct Limits
    {
        uint16_t nearKm;
        uint16_t farKm;  // not more than `nearKm`: no second ring
        uint8_t nearMagnitude;
        uint8_t farMagnitude;

        bool hasFar() const;
        bool operator==( const Limits &other ) const;
    };

    struct Quake
    {
        int64_t time;       // Unix time
        int16_t latitude;   // hundredths of a degree
        int16_t longitude;
        uint8_t magnitude;  // tenths

        // From the observer; `wind` 0 (north) to 7 (north-west), clockwise.
        int distanceKm( const Astronomy::Observer &observer, int &wind ) const;
    };

    int64_t takenAt;    // Unix time, 0: none
    int64_t seenUntil;  // the newest one's time when the wearer last looked
    int16_t latitude;   // of the place asked for, tenths of a degree
    int16_t longitude;
    Limits limits;      // what was asked for
    uint8_t count;
    Quake list[MaxCount];  // the newest first

    // In any order. In a long series the last place goes to the strongest of the older ones, so that the main shock is not
    // pushed out by what follows it.
    void add( const Quake &quake );
    bool isFresh( int64_t now ) const;
    // One of the last day that the wearer has not looked at yet.
    bool hasNew( int64_t now ) const;
};
