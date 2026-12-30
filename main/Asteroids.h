#pragma once

#include <cstdint>

// The asteroids that pass near the Earth, from the last internet update (docs/internet.md). Plain C++ for the host tests.
struct Asteroids
{
    static const int MaxCount = 12;
    static const int Rows = 5;              // of its page
    static const int MostMoonDistances = 10;
    static const int Days = 30;             // looked ahead
    static const int MaxAgeHours = 7 * 24;  // their ways are known long before

    struct Pass
    {
        int64_t time;       // Unix time, of the nearest moment
        char name[14];      // "2026 XO9"
        uint16_t distance;  // from the Earth's centre, hundredths of the Moon's mean distance
        uint16_t metres;    // across, estimated from the brightness; 0: unknown
    };

    int64_t takenAt;  // Unix time, 0: none
    uint8_t count;
    Pass list[MaxCount];  // by time

    // The page's first row: the last two passes that are over stay while there are enough to come.
    int first( int64_t now, int rows ) const;
    bool isFresh( int64_t now ) const;

    // Across, from the absolute magnitude: how bright it would be at a standard distance. Between a dark and a bright
    // surface the answer differs by a factor of about two.
    static uint16_t metresOf( double magnitude );
};
