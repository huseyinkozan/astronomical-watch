#pragma once

#include "Air.h"
#include "Asteroids.h"
#include "Comet.h"
#include "FmList.h"
#include "ShortList.h"
#include "Launches.h"
#include "NetworkLog.h"
#include "Passes.h"
#include "Quakes.h"
#include "Sea.h"
#include "Seeing.h"
#include "TideLevels.h"
#include "SpaceWeather.h"
#include "SyncRules.h"
#include "Tray.h"
#include "Weather.h"

// The last forecast (about 570 bytes), seeing (80), sea (310), air (600), tide (340), space stations (900 each), Sun (80), magnetic field (64), earthquakes (140), asteroids (400), launches (520) and comet (50) in an NVS
// partition of their own (a blob each), written after an update that brought one (at most eight times a day): a watch that powers off between looks starts with it.
class WeatherStore
{
public:
    // No data when nothing (or a blob of another size) is saved.
    static void load( Weather &weather, Seeing &seeing, Sea &sea, Air &air, Passes::Station *stations, SpaceWeather::Sun &sun,
                      SpaceWeather::Magnetic &magnetic, Quakes &quakes, Asteroids &asteroids, Launches &launches, Comet &comet, TideLevels &tide );
    static void save( const Weather &weather );
    static void save( const Seeing &seeing );
    static void save( const Sea &sea );
    static void save( const Air &air );
    static void save( const TideLevels &tide );
    static void save( const Passes::Station &station, int id );  // Passes::StationId
    static void save( const SpaceWeather::Sun &sun );
    static void save( const SpaceWeather::Magnetic &magnetic );
    static void save( const Quakes &quakes );
    static void save( const Asteroids &asteroids );
    static void save( const Launches &launches );
    static void save( const Comet &comet );
    // The FM stations (3.1 KB); false: none.
    static bool load( FmList &fm );
    static void save( const FmList &fm );
    // The short wave broadcasts (up to 18 KB, in a partition of their own); false: none.
    static bool load( ShortList &list );
    static void save( const ShortList &list );
    // The networks' channels, saved when one changed.
    static void load( SyncRules::Channels &channels );
    static void save( const SyncRules::Channels &channels );
    // What of the tray's signs was looked at, saved when it changed.
    static void load( Tray::Seen &seen );
    static void save( const Tray::Seen &seen );
    // Adds an update to the network log (2.7 KB), or goes on with its newest entry, kept in RTC memory: tries without a
    // network are written once an hour, with their scan of all channels.
    static void log( const NetworkLog::Entry &entry );
    // The network log's lines, each handed to `write`.
    static void writeLog( int utcOffsetMinutes, void ( *write )( const char *line, void *user ), void *user );
    // For the factory reset.
    static void erase();
};
