#pragma once

#include <cstdint>

// A persistent log of notable events in flash (ExtraStore), for stability analysis on the wrist (USB cannot
// stay connected): boots with their reset reason, the end of each active session (touches,
// touch controller state), the end of always-on, power-offs. Each entry is written once, at the
// event, never at every minute wake; with the development mode setting on, always-on also adds a
// summary every 30 min. Read with tools/read_events.py (host command "E",
// CONFIG_WATCH_DEV_LOGGING).
class EventLog
{
public:
    enum Type : uint8_t
    {
        Boot = 1,           // power-on or reset; code: esp_reset_reason_t
        ActiveEnd = 2,      // code: 1 display timeout, 2 PWR press, 3 touch held 60 s (stuck), 4 PWR held
        AlwaysOnEnd = 3,    // code: 1 PWR press, 2 an alarm due
        PowerOff = 4,       // code: PowerOffReason
        AlwaysOnStatus = 5,  // development mode: every 30 min of always-on
        Alarm = 6,           // code: the alarm (0-3, 4 the countdown); touches: how it ended (AlarmEnd)
        Internet = 7         // an internet update; code: Internet::Result; duration: ms in all; wakes: ms until
                             // joined, 0: never; touches: 1 by itself, 2 by hand
    };

    // How a ringing ended (Entry::touches of an Alarm entry).
    enum AlarmEnd : uint8_t
    {
        AlarmTapped = 1,
        AlarmPowerKey = 2,
        AlarmTimedOut = 3,
        AlarmSkipped = 4,     // found more than Alarms::LateSeconds late, not rung
        AlarmActiveEnded = 5,  // active mode ended while it rang (a development command)
        AlarmBootKey = 6
    };

    enum PowerOffReason : uint8_t
    {
        AlwaysOnDisabled = 1,  // the setting, or the display did not start
        NoMotion = 2,
        BatteryLimit = 3,
        FaceFailed = 4,  // the panel or the RTC failed in always-on
        PowerKeyHold = 5
    };

    // Flags.
    enum Flag : uint8_t
    {
        DisplayStarted = 1,
        TouchStarted = 2,
        PortalUsed = 4,
        Usb = 8,          // VBUS present
        CoreDump = 16,       // Boot: after a crash, a core dump is stored in flash
        TimeInvalid = 32,    // the RTC time was not read
        TouchRecovered = 64,  // the touch controller was silent after the BSP's reset and reset again
        PowerKeyPullUp = 128  // a PWR press reached only the AXP2101: the internal pull-up was switched on
    };

    struct Entry
    {
        uint32_t time;  // UTC, Unix seconds
        uint8_t type;
        uint8_t code;
        uint8_t flags;
        uint8_t batteryPercent;
        uint16_t batteryMillivolts;
        uint16_t duration;  // ActiveEnd: seconds; always-on: minutes
        uint16_t touches;   // ActiveEnd: touch presses
        uint8_t touchModeStart;  // FT3168 power mode register at the start (0xFF: no answer)
        uint8_t touchModeEnd;    // and at the end
        uint16_t heapMinimumKb;  // smallest free internal heap since boot
        uint16_t mainStackFree;  // bytes never used of the main task's stack
        uint16_t lvglStackFree;  // of the LVGL task's stack (0: not running)
        uint16_t wakes;          // always-on: timer wakes; Boot: boot count
        uint16_t longestWakeMs;  // always-on: the longest timer wake, without the first drawing and internet updates
        uint8_t pmuPowerOn;      // Boot: AXP2101 REG20, what powered it on (bit0 PWR key, bit2 VBUS)
        uint8_t pmuPowerOff;     // Boot: AXP2101 REG21, why it last powered off (bit1 software)
        uint16_t raiseWakes;     // always-on with Raise on: motion and still wakes (RaiseWake)
        uint16_t raiseLooks;     // and the looks found in them
    };

    // Fills the fields every entry shares (time, battery, heap, stacks) and writes the entry.
    // `utcTime` 0: the RTC time was not read.
    static void add( Entry entry, uint32_t utcTime );

    // Once after an update from v0.0.14 or older, at a boot.
    static void moveOld();

    // Prints every entry, oldest first, as "EVENT ..." lines between "EVENTS BEGIN" and
    // "EVENTS END"; times in local time by `utcOffsetMinutes`.
    static void print( int utcOffsetMinutes );

    // The same lines, each handed to `write` (the setup portal's download).
    typedef void ( *LineWriter )( const char *line, void *user );
    static void write( int utcOffsetMinutes, LineWriter writer, void *user );
};
