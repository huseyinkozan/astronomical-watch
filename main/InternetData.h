#pragma once

#include "Passes.h"
#include "Quakes.h"
#include "Sea.h"
#include "SpaceWeather.h"
#include "Tonight.h"
#include "Tray.h"
#include "Weather.h"

// What the last internet update brought, for the pages and the face: main.cpp's own data, valid all the time and changed only
// under the display lock; null: none.
struct InternetData
{
    const Weather *weather;
    const Sea *sea;
    Tonight::Data *tonight;
    const Passes::Station *station;
    const SpaceWeather::Sun *sun;
    const SpaceWeather::Magnetic *magnetic;
    const Quakes *quakes;
    Tray::Input tray;
};
