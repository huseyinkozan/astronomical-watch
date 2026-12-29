#pragma once

#include <cstdint>

#include "Astronomy.h"
#include "Seeing.h"
#include "Weather.h"

// How good this night is for looking at the sky (docs/internet.md): the dark hours and the Moon computed on the watch, the
// clouds from the forecast (Weather), the seeing and the transparency (Seeing). Plain C++ for the host tests.
class Tonight
{
public:
    enum Verdict : uint8_t
    {
        NoVerdict,  // no forecast
        Suitable,
        Partly,
        Unsuitable
    };

    enum Moon : uint8_t
    {
        MoonDown,   // all the dark time
        MoonUp,
        MoonRises,  // at Night::moonTime
        MoonSets
    };

    // The running night until its darkness ends, then the next one.
    struct Night
    {
        int64_t noon;  // the place's mean noon before it, 0: not computed
        float latitude;
        float longitude;
        bool dark;    // the Sun goes 18 degrees below the horizon
        bool usable;  // ... or at least 6: `start` to `end` are then the four hours around the darkest moment
        int64_t start;
        int64_t end;
        uint8_t moonPercent;  // lit
        Moon moon;
        int64_t moonTime;
    };

    // What is kept between two updates, also over the deep sleep.
    struct Data
    {
        Night night;
        Seeing seeing;
    };

    static const int ClearCloud = 25;  // percent: an hour with no more counts as clear
    static const int MaxCells = 28;    // a polar night, with an hour before and after

    struct Forecast
    {
        Verdict verdict;
        int64_t firstCell;  // the hours from the one before the dark time to the one after it
        int cellCount;
        uint8_t clouds[MaxCells];  // percent, Weather::Unknown
        int64_t clearStart;  // the longest clear stretch of the dark hours left, in whole hours; 0, 0: none
        int64_t clearEnd;
        Seeing::Step air;    // in its middle, else in the middle of the dark time left
    };

    // Computes the night anew when it is over or the place changed (about a hundred Moon positions); true then.
    static bool follow( Night &night, int64_t now, const Astronomy::Observer &observer );

    // Quick: also for every second. `weather` null: none.
    static Forecast judge( const Data &data, const Weather *weather, int64_t now );
};
