#pragma once

#include <cstdint>

// The sea at the watch's place (docs/internet.md): seven days in steps of three hours, as the last internet update brought
// them, or the knowledge that there is no sea. The watch's own units: only a source's reader (OpenMeteoSea) knows its
// names. Plain C++ for the host tests; kept in RTC memory and in NVS (WeatherStore) as it is, so it holds no pointers.
class Sea
{
public:
    // How rough it is, by the wave height as in the Douglas sea scale.
    enum State : uint8_t
    {
        Calm,      // below 0.1 m
        Smooth,    // 0.5 m
        Slight,    // 1.25 m
        Moderate,  // 2.5 m
        Rough,     // 4 m
        VeryRough
    };

    static const uint8_t Unknown = 255;
    static const int8_t UnknownDegrees = -128;

    struct Step
    {
        uint8_t wave;       // height, tenths of a metre
        uint8_t direction;  // the waves come from: tens of degrees from north, clockwise
        uint8_t period;     // tenths of a second
        uint8_t current;    // tenths of km/h
        int8_t water;       // degrees Celsius
    };

    // A day's highest wave with its direction, and the water's mean temperature.
    struct Day
    {
        uint8_t wave;
        uint8_t direction;
        int8_t water;
    };

    static const int StepHours = 3;
    static const int StepCount = 56;
    static const int MaxAgeHours = 36;

    int64_t takenAt;    // Unix time, 0: never asked
    int64_t firstStep;  // Unix time
    int16_t latitude;   // tenths of a degree, as asked
    int16_t longitude;
    uint8_t count;
    bool exists;        // false: the service has no sea at this place
    Step steps[StepCount];

    // No data, every value unknown.
    void clear();

    // The index of the step nearest to `now`; -1 without a sea, when the data is too old or ends before.
    int stepAt( int64_t now ) const;
    // Local day `day` (days since 1970-01-01); unknown values where no step has them.
    Day dayOf( int day, int utcOffsetMinutes ) const;

    static State stateOf( uint8_t wave );
};
