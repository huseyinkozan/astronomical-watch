#pragma once

#include <cstdint>

// The next rocket launches in the world, from the last internet update (docs/internet.md). Plain C++ for the host tests.
struct Launches
{
    static const int MaxCount = 7;
    static const int Rows = 5;  // of its page
    static const int MaxAgeHours = 36;

    struct Launch
    {
        int64_t time;      // Unix time
        char rocket[20];   // "Falcon 9 Block 5"
        char mission[21];  // cut to its page's room
        char site[16];     // "Vandenberg"
        bool sure;         // the moment is confirmed; else only the day, and that may move
    };

    int64_t takenAt;  // Unix time, 0: none
    uint8_t count;
    Launch list[MaxCount];  // by time

    // The page's first row: one that was more than an hour ago makes room while there are enough to come.
    int first( int64_t now ) const;
    bool isFresh( int64_t now ) const;

    // The rocket's name in at most `letters`, without the last words that do not fit.
    static void shortName( const char *rocket, int letters, char *out, int size );
};
