#pragma once

#if __has_include( "sdkconfig.h" )
#include "sdkconfig.h"
#endif

// The picture's size, for the code that the host tests build too (they have no sdkconfig.h).
class Screen
{
public:
#if CONFIG_WATCH_LANDSCAPE
    static constexpr bool Landscape = true;
    static constexpr int Width = 502;
    static constexpr int Height = 410;
#else
    static constexpr bool Landscape = false;
    static constexpr int Width = 410;
    static constexpr int Height = 502;
#endif

    // A place or size on a page: `upright`, or `turned` in the turned picture.
    static constexpr int fit( int upright, int turned )
    {
        return Landscape ? turned : upright;
    }
};
