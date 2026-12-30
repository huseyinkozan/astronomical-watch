#pragma once

#include <cstdint>

#include "Astronomy.h"

// The brightest comet of the coming night, if binoculars show one, from the last internet update (docs/internet.md).
// Plain C++ for the host tests.
struct Comet
{
    static const int FaintestMagnitude = 8;  // for binoculars under a dark sky
    static const int LowestDegrees = 10;
    static const int MaxAgeHours = 72;       // it moves a few degrees a day at most

    // Its highest moment in the dark.
    struct Best
    {
        int64_t time;
        int altitude;  // degrees
        int wind;      // the direction, 0 (north) to 7 (north-west), clockwise
    };

    int64_t takenAt;    // Unix time, 0: never asked
    int16_t latitude;   // of the place asked for, tenths of a degree
    int16_t longitude;
    bool exists;
    int16_t magnitude;  // tenths
    float rightAscension;  // hours, J2000
    float declination;     // degrees
    char name[20];         // "Tsuchinshan-ATLAS"

    // Asked for lately, and there is one.
    bool isShown( int64_t now ) const { return exists && takenAt != 0 && now - takenAt < MaxAgeHours * 3600; }

    // From `now` to the end of this or the coming night; false when it does not get dark or the comet stays low.
    bool best( int64_t now, const Astronomy::Observer &observer, Best &best ) const;
};
