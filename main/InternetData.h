#pragma once

#include "Air.h"
#include "Asteroids.h"
#include "Comet.h"
#include "FmList.h"
#include "ShortList.h"
#include "Launches.h"
#include "Passes.h"
#include "Quakes.h"
#include "Sea.h"
#include "TideLevels.h"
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
    const Air *air;
    const TideLevels *tide;  // with waters, and the wearer wants them in place of the watch's own rule (Tide)
    Tonight::Data *tonight;
    const Passes::Station *stations[Passes::StationCount];
    const SpaceWeather::Sun *sun;
    const SpaceWeather::Magnetic *magnetic;
    const Quakes *quakes;
    const Asteroids *asteroids;
    const Launches *launches;
    const Comet *comet;  // one that is shown now
    bool fmOn;         // a country is chosen for the FM stations
    const FmList *fm;
    const ShortList *shortWave;
    Tray::Input tray;
};
