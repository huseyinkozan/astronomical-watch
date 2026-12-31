#pragma once

#include <cstdint>

#include "Astronomy.h"

// The large yearly meteor showers, for a place without the internet: the Earth crosses each stream at the same ecliptic
// longitude of the Sun every year. A night goes from local noon to local noon and is the one the peak falls in.
class MeteorShowers
{
public:
    enum Shower
    {
        Quadrantids,
        Lyrids,
        EtaAquariids,
        DeltaAquariids,
        Perseids,
        Orionids,
        Leonids,
        Geminids,
        Ursids,
        ShowerCount
    };

    struct Night
    {
        Shower shower;
        int64_t noon;  // the local noon it begins with
        int moon;      // the Moon's lit part at its middle, percent
    };

    // When the radiant stands highest while it is dark.
    struct Best
    {
        bool occurs;  // false: no dark, or the radiant stays down in it
        int64_t time;
        Astronomy::Position radiant;
    };

    // Meteors an hour with the radiant overhead under a perfect sky (ZHR).
    static int hourlyRate( Shower shower );

    static int64_t nextPeak( Shower shower, int64_t after );

    // The next `count` (up to ShowerCount) nights, the one that lasts included; showers whose radiant never climbs 10 degrees
    // at this place are left out. Returns how many were found.
    static int comingNights( int64_t now, int utcOffsetMinutes, const Astronomy::Observer &observer, Night *nights, int count );

    static Best best( const Night &night, const Astronomy::Observer &observer );
};
