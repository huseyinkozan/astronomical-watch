#pragma once

#include <cstddef>
#include <cstdint>

// The short wave broadcasts beamed to the place's part of the world, by their frequency, of one season (docs/internet.md).
struct ShortList
{
    static const int MaxNames = 160;
    static const int NameSize = 20;
    static const int MaxRows = 1200;
    static const int LanguageSize = 4;

    struct Row
    {
        uint16_t khz;
        uint16_t from;  // minutes of the UTC day
        uint16_t to;    // up to 1440; before `from`: past midnight
        uint8_t days;   // bit 0 Monday, of the UTC day it starts on
        uint8_t name;
        char language[LanguageSize];  // as the source's code
    };

    int64_t takenAt;  // Unix time; 0: none
    int32_t season;   // EiBi::season
    int16_t latitude;  // tenths of a degree (Weather::tenths)
    int16_t longitude;
    int32_t nameCount;
    int32_t rowCount;
    char names[MaxNames][NameSize];
    Row rows[MaxRows];

    // What is used of it, for the flash.
    size_t usedSize() const
    {
        return offsetof( ShortList, rows ) + rowCount * sizeof( Row );
    }

    // The same part of the world, for which it need not be asked again.
    bool servesPlace( int otherLatitude, int otherLongitude ) const;
};
