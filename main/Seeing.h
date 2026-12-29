#pragma once

#include <cstdint>

// The air's steadiness (seeing) and clearness (transparency) of the watch's place in the coming days, for looking at the
// sky (docs/internet.md). The watch's own grades: only a source's reader (SevenTimer) knows its numbers. Plain C++ for
// the host tests; kept in RTC memory and in NVS (WeatherStore) as it is, so it holds no pointers.
class Seeing
{
public:
    enum Grade : uint8_t
    {
        Excellent,
        Good,
        Fair,
        Poor,
        Unknown
    };

    struct Step
    {
        Grade seeing;
        Grade transparency;
    };

    static const int StepCount = 24;  // 3 days of 3 hours
    static const int MaxAgeHours = 48;

    int64_t takenAt;    // Unix time, 0: none
    int64_t firstStep;  // Unix time
    int16_t latitude;   // tenths of a degree, as asked
    int16_t longitude;
    uint8_t stepHours;
    uint8_t count;
    Step steps[StepCount];

    void clear();

    // The step nearest to `time`, as known at `now`; Unknown ones without data, when it is too old or ends before.
    Step at( int64_t time, int64_t now ) const;
};
