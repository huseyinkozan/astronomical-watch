#pragma once

#include "Weather.h"

// The last forecast in NVS (namespace "weather", one blob of about 570 bytes), written after an update
// that brought one (at most eight times a day): a watch that powers off between looks starts with it.
class WeatherStore
{
public:
    // No data when nothing (or a blob of another size) is saved.
    static void load( Weather &weather );
    static void save( const Weather &weather );
};
