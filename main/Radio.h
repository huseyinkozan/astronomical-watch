#pragma once

#include <cstdint>

#include "Astronomy.h"
#include "ShortList.h"

// Which broadcasts of long, medium and short wave can be heard, by day and night (docs/pages.md): by day the lowest layer of the
// ionosphere (D) swallows the long waves' way through the sky, and the shorter bands of the short wave are open; at night it is
// gone, and the longer ones are. Plain C++ for the host tests.
class Radio
{
public:
    // The countries with a transmitter in the tables, as Language's from RadioRomania on.
    enum Country
    {
        Romania,
        Poland,
        Algeria,
        Morocco,
        Mongolia,
        Turkey,
        Moldova,
        Cyprus,
        Iran,
        Lithuania,
        Kuwait,
        China,
        Armenia,
        Oman,
        Hungary,
        Qatar,
        Tajikistan,
        Kyrgyzstan,
        SriLanka,
        India,
        Benin,
        Bonaire,
        Korea,
        Japan,
        Australia,
        UnitedStates,
        UnitedKingdom,
        Egypt,
        Tunisia,
        Eswatini,
        Vietnam,
        CountryCount
    };

    struct Heard
    {
        uint16_t khz;
        Country country;
        const char *name;      // instead of the country's, where one has many; else null
        const char *language;  // as EiBi's code; null: not said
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
    static const int MostMedium = 35;

    // By the great circle; `wind`: towards `to`, as Heard::wind.
    static int distance( const Astronomy::Observer &from, const Astronomy::Observer &to, int &wind );

    static bool isNight( int64_t now, const Astronomy::Observer &observer );
    // When the night or the day ends, to the minute; false when it lasts over a day.
    static bool nextChange( int64_t now, const Astronomy::Observer &observer, int64_t &time );

    // The long wave stations by their distance, up to `most`; returns how many.
    static int longWave( int64_t now, const Astronomy::Observer &observer, Heard *heard, int most );

    // The medium wave stations that can be heard now, by their distance: those near by day, the strong ones far away at
    // night, while they are on the air.
    static int mediumWave( int64_t now, const Astronomy::Observer &observer, Heard *heard, int most );

    static const Band &band( int index );

    // The rows of the list on the air now in the bands that are open, up to `most`; returns how many.
    static int shortWave( int64_t now, bool night, const ShortList &list, uint16_t *rows, int most );
};
