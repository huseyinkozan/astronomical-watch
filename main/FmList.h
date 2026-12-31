#pragma once

#include <cstdint>

// The FM stations around the place, by their frequency (docs/internet.md).
struct FmList
{
    static const int MaxCount = 120;
    static const int NameSize = 24;
    static const int RadiusKm = 35;

    struct Station
    {
        uint16_t frequency;  // in 10 kHz
        char name[NameSize]; // in the watch's letters
    };

    int64_t takenAt;    // Unix time
    int32_t area;       // FMbassy::area
    int16_t latitude;   // tenths of a degree (Weather::tenths)
    int16_t longitude;
    int32_t count;
    Station stations[MaxCount];
};
