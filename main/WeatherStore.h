#pragma once

#include "Passes.h"
#include "Sea.h"
#include "Seeing.h"
#include "SpaceWeather.h"
#include "Weather.h"

// The last forecast (about 570 bytes), seeing (80), sea (310), space station (900), Sun (80) and magnetic field (64) in an NVS
// partition of their own (a blob each), written after an update that brought one (at most eight times a day): a watch that powers off between looks starts with it.
class WeatherStore
{
public:
    // No data when nothing (or a blob of another size) is saved.
    static void load( Weather &weather, Seeing &seeing, Sea &sea, Passes::Station &station, SpaceWeather::Sun &sun,
                      SpaceWeather::Magnetic &magnetic );
    static void save( const Weather &weather );
    static void save( const Seeing &seeing );
    static void save( const Sea &sea );
    static void save( const Passes::Station &station );
    static void save( const SpaceWeather::Sun &sun );
    static void save( const SpaceWeather::Magnetic &magnetic );
    // For the factory reset.
    static void erase();
};
