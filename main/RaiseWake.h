#pragma once

#include <cstdint>

#include "Motion.h"

// Raise to wake while the ESP32 sleeps (docs/superpowers/specs/2026-12-17-raise-nomotion-design.md):
// the QMI8658's wake-on-motion through INT1 (GPIO21); after such a wake its No-Motion engine,
// which wakes the ESP32 when the wrist is still, and one reading tells a look. The state is kept
// in RTC memory.
class RaiseWake
{
public:
    enum Result
    {
        NoLook,
        Look
    };

    // When active mode ends: `sensitivity` is Settings::RaiseWake (0: off), `turned` the watch
    // worn the other way round.
    void begin( int sensitivity, bool turned );
    bool isOn() const;

    // After an INT1 wake. A motion wake arms the No-Motion engine (the still phase); a still wake
    // takes one reading: a look inside the sensitivity's cone, else wake-on-motion again.
    Result wake( Motion &motion );

    // Before a sleep: arms the phase's engine and returns the INT1 level to wake on, or -1 when
    // motion must not wake (off, or the engine failed: tried again at the next sleep).
    int prepareSleep( Motion &motion );
    static const int IntGpio = 21;

    // Ends the armed engine, which stops the accelerometer's data, before any other reading.
    void disarm( Motion &motion );

    // Motion and still wakes (at most 65535) and looks since begin(), for the event log.
    int wakes() const;
    int looks() const;

    // The last looks and PWR presses, kept in RTC memory, for debugging Raise: printed over USB
    // ("r", tools/read_events.py) as "RAISE ..." lines, after those saved at the last power-off.
    static void printWindows();
    // At a power-off: the windows go to NVS (`utcTime` of the save, 0 when unknown).
    static void save( uint32_t utcTime );
    // A PWR wake from always-on, in the same log: the owner presses PWR at each look, so that a
    // miss shows (`lit`: the face was brightened by a look then).
    static void markPowerKey( bool lit );
};
