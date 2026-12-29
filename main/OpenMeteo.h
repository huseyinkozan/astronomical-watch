#pragma once

#include <cstdint>

#include "Weather.h"

// Open-Meteo (docs/internet.md): its question, and the reader of its answer. All that depends on the
// service is here and in OpenMeteo.cpp: the address, the names of the values, their units and the weather codes. When it
// changes its form, or another service takes its place, nothing else changes. The answer is read piece by piece (its
// 3.5 KB are never in memory at once); the reader takes objects in one object and arrays of numbers, whatever their order,
// and passes over names it does not know.
class OpenMeteo
{
public:
    // The question for the forecast at `latitude`, `longitude` (tenths of a degree) with the days of the zone
    // `zoneName` (empty: the place's own); returns its length, 0 when it does not fit.
    static int forecastUrl( int latitude, int longitude, const char *zoneName, char *url, int size );
    // Only the zone's UTC offset now, without a place.
    static int offsetUrl( const char *zoneName, char *url, int size );

    explicit OpenMeteo( Weather &weather );

    void feed( const char *text, int length );

    // The whole answer arrived with what the pages need: the times, temperatures and weather of every hour
    // and day. Another value may be missing (Weather::Unknown).
    bool complete() const;

    // The asked zone's offset; false when missing, impossible or cut.
    bool offsetMinutes( int &minutes ) const;

private:
    static const int FieldCount = 16;

    void endNumber();
    void take( double value );

    Weather &m_weather;
    char m_word[32] = {};     // the string being read, then the last key
    int m_wordLength = 0;
    char m_section[16] = {};  // the key of the inner object
    char m_number[20] = {};
    int m_numberLength = 0;
    int m_depth = 0;
    int m_index = -1;         // in an array, -1 outside
    bool m_inString = false;
    bool m_hasOffset = false;
    int m_offsetSeconds = 0;
    int64_t m_firstDayTime = 0;
    uint8_t m_received[FieldCount] = {};  // how many values each field brought
};
