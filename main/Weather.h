#pragma once

#include <cstdint>

// The weather forecast of the watch's place (docs/internet.md): hours and days as the last internet
// update brought them. Everything shown comes from the hour it is shown in, so that an older update
// still gives this hour's values. These are the watch's own kinds and units: only a source's reader (OpenMeteo)
// knows its names, units and codes. Plain C++ for the host tests; kept in RTC memory and in NVS
// (WeatherStore) as it is, so it holds no pointers.
class Weather
{
public:
    enum Kind : uint8_t
    {
        Clear,
        MostlyClear,
        PartlyCloudy,
        Overcast,
        Fog,
        Drizzle,
        Rain,
        Snow,
        Showers,
        SnowShowers,
        Thunderstorm,
        KindCount
    };

    // A value the source did not give: shown as "--".
    static const uint8_t Unknown = 255;
    static const int8_t UnknownDegrees = -128;

    struct Hour
    {
        int16_t temperature;  // tenths of a degree Celsius (the hours' curve is stepped with whole ones)
        int8_t feels;         // degrees
        Kind kind;
        bool night : 1;
        bool heavy : 1;       // heavy rain or snow
        uint8_t rain;        // probability, percent
        uint8_t wind;        // km/h
        uint8_t direction;   // the wind comes from: 0 north, 1 north-east, ... 7
        uint8_t humidity;    // percent
        uint8_t cloud;       // percent
        int16_t pressure;    // hPa at sea level, 0: unknown
    };

    struct Day
    {
        int8_t lowest;
        int8_t highest;
        Kind kind;
        uint8_t rain;
    };

    // A day ahead for an update up to a day old.
    static const int HourCount = 49;
    static const int DayCount = 7;
    static const int MaxAgeHours = 36;

    int64_t takenAt;    // Unix time, 0: none
    int64_t firstHour;  // Unix time
    int32_t firstDay;   // days since 1970-01-01, local
    int16_t latitude;   // tenths of a degree, as asked: the place never leaves the watch more exactly
    int16_t longitude;
    uint8_t hourCount;
    uint8_t dayCount;
    Hour hours[HourCount];
    Day days[DayCount];

    // No data, every value unknown.
    void clear();
    static int16_t tenths( double degrees );
    static int wholeDegrees( int tenths );

    // The index of the hour nearest to `now`; -1 without data, when it is too old or ends before.
    int hourAt( int64_t now ) const;
    // The index of local day `day` in `days`, -1 when it is not there or the data is too old.
    int dayAt( int day, int64_t now ) const;

private:
    bool fresh( int64_t now ) const;
};
