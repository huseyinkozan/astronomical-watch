#pragma once

#include <cstdint>

// The air at the watch's place (docs/internet.md): the quality index, fine dust, desert dust, UV and pollen of three days by the
// hour, as the last internet update brought them. The watch's own units: only a source's reader (OpenMeteoAir) knows its
// names. Plain C++ for the host tests; kept in RTC memory and in NVS (WeatherStore) as it is, so it holds no pointers.
class Air
{
public:
    // The European air quality index's bands: up to 20, 40, 60, 80, 100 and above.
    enum Band : uint8_t
    {
        Good,
        Fair,
        Moderate,
        Poor,
        VeryPoor,
        Extreme,
        BandCount
    };

    enum Plant : uint8_t
    {
        Alder,
        Birch,
        Grass,
        Mugwort,
        Olive,
        Ragweed,
        PlantCount
    };

    static const uint8_t Unknown = 255;
    static const uint16_t UnknownDust = 65535;

    struct Hour
    {
        uint8_t index;    // the quality index, at most 254
        uint8_t uv;       // tenths
        uint8_t pollen;   // grains a cubic metre of the plant with the most, at most 254; Unknown outside Europe
        uint8_t plant;
        uint16_t fine;    // PM2.5, micrograms a cubic metre
        uint16_t desert;  // likewise
    };

    // A day's highest UV and pollen, Unknown where no hour has them.
    struct Day
    {
        uint8_t uv;
        uint8_t uvHour;  // local
        uint8_t pollen;
        uint8_t plant;
    };

    static const int HourCount = 72;
    static const int MaxAgeHours = 36;

    int64_t takenAt;    // Unix time, 0: never asked
    int64_t firstHour;  // Unix time
    int16_t latitude;   // tenths of a degree, as asked
    int16_t longitude;
    uint8_t count;
    Hour hours[HourCount];

    // No data, every value unknown.
    void clear();

    // The index of the hour nearest to `now`; -1 when the data is too old or ends before.
    int hourAt( int64_t now ) const;
    // Local day `day` (days since 1970-01-01).
    Day dayOf( int day, int utcOffsetMinutes ) const;

    static Band bandOf( uint8_t index );
};
