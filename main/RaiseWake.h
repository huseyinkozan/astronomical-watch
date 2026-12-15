#pragma once

#include <cstdint>

#include "Motion.h"

// Raise to wake while the ESP32 sleeps (docs/superpowers/specs/2026-11-23-raise-wake-design.md):
// the QMI8658's wake-on-motion through INT1 (GPIO21), and after such a wake a short window in
// which RaiseDetect looks for a raised wrist. The state is kept in RTC memory.
class RaiseWake
{
public:
    enum Result
    {
        NoLook,
        Look,
        KeyPressed  // the PWR key went down meanwhile: active mode
    };

    // When active mode ends: `sensitivity` is Settings::RaiseWake (0: off), `turned` the watch
    // worn the other way round.
    void begin( int sensitivity, bool turned );
    bool isOn() const;

    // After a motion wake: watches the accelerometer for up to 1.5 s. Without a look the motion
    // wake rests for a back-off (RaiseDetect::backoffSeconds).
    Result window( Motion &motion, int keyGpio );

    // Before a sleep of `sleepUs`: arms the wake-on-motion and returns the INT1 level to wake on,
    // or -1 when motion must not wake now (off, or resting: `sleepUs` then ends with the rest).
    int prepareSleep( Motion &motion, uint64_t &sleepUs );
    static const int IntGpio = 21;

    // Ends the wake-on-motion, which stops the accelerometer's data, before any other reading.
    void disarm( Motion &motion );

    // Motion wakes and looks since begin(), for the event log.
    int wakes() const;
    int looks() const;

    // The last motion windows, kept in RTC memory until a power-off, for debugging Raise: printed
    // over USB ("r", tools/read_events.py) as "RAISE ..." lines.
    static void printWindows();
    // A PWR wake from always-on, in the same log: the owner presses PWR at each look, so that a
    // miss shows (`lit`: the face was brightened by a look then).
    static void markPowerKey( bool lit );
};
