#pragma once

#include <cstdint>

// Deep-sleep entry, wake-source classification and wake statistics kept in RTC memory.
// Statistics stand in for current measurement (see docs/power.md, power evaluation).
class DeepSleep
{
public:
    enum class Event : uint8_t
    {
        PowerOn,
        WakePowerKey,
        WakeTimer,
        WakeOther,
        PowerKeyPressed,
        SleepPowerKey,
        SleepFallbackTimer,
        WakeMotion,  // the QMI8658's INT1 (EXT0)
    };

    // Classifies the wake cause, updates and logs the statistics and the recent events.
    // Returns the wake event (PowerOn, WakePowerKey, WakeTimer, WakeMotion or WakeOther).
    Event onBoot();

    // Events are kept in RTC memory, so they survive a lost log line.
    void addEvent( Event event );

    // Configures the wake sources (PWR key, and a timer when timerUs > 0) and enters deep
    // sleep. Does not return. `ext0Gpio` (>= 0): an RTC pin that also wakes at `ext0Level` (the
    // QMI8658's INT1, which toggles at each event: the level opposite
    // to its present one).
    [[noreturn]] void enter( uint64_t timerUs = 0, int ext0Gpio = -1, int ext0Level = 1 );

    // The ESP32's internal pull-up on the PWR key line, for a board whose pull-up resistor (R11)
    // is missing (docs/hardware.md). Applied at once and kept in RTC memory for the sleep entry
    // of the minute wakes, which do not read the settings.
    void setPowerKeyPullUp( bool on );

    // For the event log: boots since power-on, and the longest timer wake (app run time) since
    // clearLongestTimerWake().
    uint32_t bootCount() const;
    uint32_t longestTimerWakeMs() const;
    void clearLongestTimerWake();

    // A timer wake that starts active mode (an alarm): its session is not a short timer wake,
    // so it stays out of the timer wake statistics and flushes the console like a PWR wake.
    void activeModeStarted();

    // This wake does more than a minute's work (the first drawing, an internet update): it stays out
    // of the timer wake statistics, or it would hide how long the usual ones take.
    void leaveOutThisWake();
};
