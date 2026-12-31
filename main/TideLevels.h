#pragma once

#include <cstdint>

#include "Tide.h"

// The tide of a sea model (OpenMeteoTide), kept as its high and low waters; between two of them the level follows a cosine.
// Plain C++ for the host tests (tests/TideTest.cpp).
class TideLevels
{
public:
    // Yesterday to a week ahead (UTC), four waters a day and a few to spare.
    static const int HourCount = 9 * 24;
    static const int MaxWaters = 40;
    static const int16_t Unknown = INT16_MIN;

    struct Water
    {
        int32_t minute;       // Unix time / 60
        int16_t centimetres;  // from the mean of the asked days: the model's own zero is up to a metre off the coast's
        bool high;
    };

    int64_t takenAt;  // Unix time, 0: none
    int16_t latitude;  // tenths of a degree
    int16_t longitude;
    uint8_t count;
    Water waters[MaxWaters];

    // Finds the waters in `hours` hourly levels in centimetres from `firstHour` on; Unknown ends them (no sea at the place).
    void fill( const int16_t *hours, int hourCount, int64_t firstHour );

    // Whether the sea has a tide worth showing: not where nothing but the weather moves it, nor on land.
    bool tidal() const;

    // As Tide::at; not valid before the first water and after the last.
    Tide::State at( int64_t now ) const;
    // The level then; Unknown outside the waters.
    int centimetresAt( int64_t now ) const;
    // Of all waters.
    void range( int &lowest, int &highest ) const;
    // The first water at or after `time`; `count` when there is none.
    int waterFrom( int64_t time ) const;

private:
    int before( int64_t now ) const;
};
