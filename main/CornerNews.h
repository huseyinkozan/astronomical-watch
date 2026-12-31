#pragma once

#include <cstdint>

#include "Air.h"
#include "Corners.h"
#include "FaceConfig.h"
#include "FaceTable.h"
#include "Passes.h"
#include "SpaceWeather.h"
#include "WeatherSymbol.h"

// The corner icons with a small symbol and a text (the air quality, the next station pass, the next meteor shower) and the corner
// gauges of the internet's data, for the active and the always-on face alike. Plain C++ for the host tests (tests/CornerNewsTest.cpp).
class CornerNews
{
public:
    // The main program's own data, null: none.
    struct Source
    {
        const Air *air;
        const SpaceWeather::Magnetic *magnetic;
        const Passes::Station *stations[Passes::StationCount];
    };

    struct Note
    {
        char text[16];
        int band;  // Air::Band of the air quality, whose colour the whole icon has; -1: the symbol's own colours
        bool lit;  // the meteor shower: this is its night
    };

    // Heights around the corner's place.
    static const int AirTextY = -7;
    static const int SymbolY = -11;
    static const int TextY = 16;
    static const int HalfSize = 32;

    // A shower is announced this many days ahead.
    static const int ShowerDays = 7;

    static bool isNote( int cornerItem );
    // What the icon shows; false: nothing now.
    static bool note( int cornerItem, const Source &source, const FaceTable &table, int64_t now, int utcOffsetMinutes, Note &note );
    // The symbol's parts around the corner's place, in drawing order; returns how many.
    static int symbol( int cornerItem, bool lit, WeatherSymbol::Part parts[WeatherSymbol::MaxParts] );

    // The start of the next pass (or the one that lasts) within a day; 0: none.
    static int64_t nextPass( const Source &source, int64_t now );
    static void fill( const Source &source, int64_t now, Corners::Context &context );
};
