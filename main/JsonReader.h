#pragma once

#include <cstdint>

#include "AnswerReader.h"

// Reads a JSON answer piece by piece, so that it is never in memory at once, and hands each value to the
// reader of a service (OpenMeteo, SevenTimer) with the names around it. The order of the names does not matter.
// Plain C++ for the host tests.
class JsonReader : public AnswerReader
{
public:
    void feed( const char *text, int length ) override;

    // The answer arrived whole.
    bool ended() const;

protected:
    ~JsonReader() = default;

    // `object`: the name of the object that holds the value, "" for the outermost; an object in an array has the
    // array's name. `index`: the place in an array of values, -1 outside one. `text`: a number, a string without
    // its quotes, "null", "true" or "false"; cut to 47 characters.
    virtual void onValue( const char *object, const char *key, int index, const char *text ) = 0;
    virtual void onObjectEnd( const char *object ) = 0;

    // "2026-12-30T06:00:00", with or without a Z, or the day alone, in UTC, to the minute; 0: not a time.
    static int64_t timeOf( const char *text );
    // False, with an unusable `value`: not a number, or one too large for an int, which no answer has.
    static bool numberOf( const char *text, double &value );

private:
    static const int WordSize = 48;
    static const int MaxLevels = 5;  // what lies deeper is passed over

    struct Level
    {
        char name[WordSize];
        int index;  // -1: an object
    };
    void open( bool array );
    void close();
    void endValue();

    Level m_levels[MaxLevels] = {};
    int m_depth = 0;
    char m_word[WordSize] = {};  // being read
    int m_length = 0;
    bool m_hasWord = false;
    char m_key[WordSize] = {};
    bool m_inString = false;
    bool m_escaped = false;
    bool m_ended = false;
};
