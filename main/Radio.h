#pragma once

#include <cstdint>

#include "Astronomy.h"

// Which broadcasts of long and short wave can be heard, by day and night (docs/pages.md): by day the lowest layer of the
// ionosphere (D) swallows the long waves' way through the sky, and the shorter bands of the short wave are open; at night it is
// gone, and the longer ones are. Plain C++ for the host tests.
class Radio
{
public:
    // The countries with a transmitter on long wave.
    enum Country
    {
        Romania,
        Poland,
        Algeria,
        Morocco,
        Mongolia,
        CountryCount
    };

    struct Heard
    {
        uint16_t khz;
        Country country;
        int km;
        int wind;  // towards it: 0 north, 1 north-east, ... 7
        bool now;
    };

    struct Band
    {
        int metres;
        int from;  // kHz
        int to;
        bool night;
    };

    static const int FarthestKm = 3500;
    static const int GroundKm = 1000;  // heard by day too, along the ground
    static const int BandCount = 6;

    static bool isNight( int64_t now, const Astronomy::Observer &observer );
    // When the night or the day ends, to the minute; false when it lasts over a day.
    static bool nextChange( int64_t now, const Astronomy::Observer &observer, int64_t &time );

    // The long wave stations by their distance, up to `most`; returns how many.
    static int longWave( int64_t now, const Astronomy::Observer &observer, Heard *heard, int most );

    static const Band &band( int index );
};
