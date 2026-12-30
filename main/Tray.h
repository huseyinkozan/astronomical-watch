#pragma once

#include <cstdint>

#include "FaceConfig.h"
#include "Quakes.h"
#include "SpaceWeather.h"
#include "Weather.h"

// The small signs beside the face's top line (docs/face.md): what is new or runs, until the wearer opened its page. The same on
// the active and the always-on face. Plain C++ for the host tests.
class Tray
{
public:
    // The most important first; Seen is saved by these numbers.
    enum Sign : uint8_t
    {
        QuakeSign,
        SpaceSign,   // a magnetic storm or a strong flare
        StormSign,   // a thunderstorm, heavy rain or snow, or a gale in the coming hours
        TimerSign,   // the countdown or the stopwatch runs
        UpdateSign,  // no internet update for days
        SignCount
    };
    static const int MaxSigns = 4;

    // By sign: what happened up to this Unix time was looked at.
    struct Seen
    {
        int64_t until[SignCount];
    };

    // Null: no such data, or its part is not shown.
    struct Input
    {
        const Quakes *quakes;
        const SpaceWeather::Magnetic *magnetic;
        const SpaceWeather::Sun *sun;
        const Weather *weather;
        Seen *seen;
        int64_t updateLateAt;  // from then on the updates count as failing, 0: never
        bool timerRunning;
        uint8_t forced;        // development: these signs (a bit each), whatever the rest says
    };

    // When what the sign tells of happened, 0: nothing to tell.
    static int64_t event( Sign sign, const Input &input, int64_t now );

    // The signs for a face page, the most important first. A corner icon of the page that says the same makes a sign needless.
    static int list( const Input &input, const FaceConfig::Page &page, int64_t now, Sign signs[MaxSigns] );

    // The wearer looks at the sign's page. True when that changed `seen`.
    static bool look( Sign sign, const Input &input, int64_t now );

    // The top line's room beside signs, and `text` cut to it. Beside a long text stand only two signs: returns how many of `count`.
    static const int MostLetters = 9;
    static int fit( char *text, int size, int count, int &letters );

    // The middle of the sign `index` of `count` beside a text of `letters` (0: none), the first nearest to it: left, right, left, right,
    // the outer ones lower along the corner's arc.
    static void place( int index, int count, int letters, int &x, int &y );

    // The sign as lines around (0, 0), about 24 by 22 px: the points of its line `line`, 0 when it has no more.
    static const int MaxPoints = 8;
    static int points( Sign sign, int line, int8_t x[MaxPoints], int8_t y[MaxPoints] );
};
