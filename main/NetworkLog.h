#pragma once

#include <cstdint>

// How the internet updates find their network (docs/internet.md), for a look at days on the wrist: one entry an update, and a
// single one for all tries in a row without a network in reach. Plain C++ for the host tests; WeatherStore keeps it in NVS.
class NetworkLog
{
public:
    enum FoundBy : uint8_t
    {
        NotFound,
        LastChannel,   // the network joined last, on its channel
        KnownChannel,  // another one of the list, on its channel
        AllChannels
    };

    enum Flag : uint8_t
    {
        ByHand = 1,
        Thorough = 2,  // active mode or USB power
        LowLimit = 4   // overdue: a weaker signal was good enough (SyncRules::weakestSignal)
    };

    struct Entry
    {
        uint32_t time;        // Unix time, of the first try
        uint32_t lastTime;    // of the last one
        uint16_t tries;
        uint16_t scansOfAll;  // tries that scanned all channels
        uint32_t searchMs;    // Wi-Fi's start and the scans, a sum over the tries
        uint32_t totalMs;     // likewise, the whole updates
        uint8_t result;       // Internet::Result
        uint8_t foundBy;
        uint8_t flags;
        uint8_t network;      // place in the list from 1, 0: none
        uint8_t channel;
        int8_t signal;        // dBm of the network joined, else of the strongest known one seen (too weak); 0: none seen
        uint8_t batteryFirst; // percent
        uint8_t batteryLast;
    };

    static const int Capacity = 96;
    struct Ring
    {
        uint16_t count;
        uint16_t next;
        Entry entries[Capacity];

        void add( const Entry &entry );
        void replaceLast( const Entry &entry );
        // From the oldest, 0, on.
        const Entry &at( int index ) const;
    };

    // Whether `entry` only goes on with the tries of `last`; then it is added to it.
    static bool merge( Entry &last, const Entry &entry );

    // "NETWORK ..." with its line end.
    static void line( const Entry &entry, int utcOffsetMinutes, char *text, int size );
};
