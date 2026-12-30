#pragma once

#include <cstdint>

#include "Zones.h"

// The rules of the internet updates (Internet, docs/internet.md): when one is due, and what of the
// answers is believed. Plain C++ for the host tests.
class SyncRules
{
public:
    struct State
    {
        bool on;              // switched on, and a network known
        int intervalMinutes;  // between two updates
        int64_t okAt;         // the last good update, Unix time; 0: none
        int64_t triedAt;      // the last try, good or not; 0: none
        int failures;         // tries without success since the last good one, those without a network counted as one
    };

    // `now`: the RTC's Unix time, 0 while the clock is not set (an update sets it: a few tries).
    static bool due( const State &state, int64_t now );
    // The state after a try at `now`; `away`: it failed because no known network was in reach.
    static void tried( State &state, int64_t now, bool good, bool away );

    // Where the known networks were last seen, by their place in the list; a changed list only costs a look in vain.
    static const int NetworkCount = 5;  // WifiNetworks::MaxNetworks
    struct Channels
    {
        uint8_t of[NetworkCount];  // 0: not known
        uint8_t last;              // the network joined last
        int64_t scannedAt;         // the last scan of all channels, Unix time; 0: none
    };
    // Whether a try that found no network on its channel scans all of them: at most once an hour.
    static bool scansAll( const Channels &channels, int64_t now );

    // The weakest signal in dBm an update by itself is made with. A lower one serves when none was good for two
    // intervals: the watch may be worn and laid down only where the network is weak.
    static const int StrongSignal = -65;
    static int weakestSignal( const State &state, int64_t now );

    // Whether the clock is set to the time from the internet: when it is wrong by a visible part of
    // a second, or after days enough to measure its rate (setting it more often would leave
    // nothing to measure).
    static const int RateSeconds = 2 * 86400;
    static bool setsClock( int64_t errorMs, int64_t secondsSinceSet );

    // Whether the zone's offset gives way to the server's. Not within a day of a clock change the
    // portal announced: the watch makes that one itself, to the minute.
    static bool changesOffset( const Zone &zone, int64_t now, int serverOffset );

    // An NTP answer (RFC 5905): the server's time in Unix milliseconds. `cookie`: the 8 bytes sent
    // as the transmit time, which a true answer returns.
    static const int NtpSize = 48;
    static bool parseNtp( const uint8_t packet[NtpSize], const uint8_t cookie[8], int64_t &unixMs );
};
