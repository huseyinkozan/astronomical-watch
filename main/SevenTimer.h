#pragma once

#include "JsonReader.h"
#include "Seeing.h"

// 7Timer's "astro" forecast (docs/internet.md): its question, and the reader of its answer. All that depends on the service is
// here and in SevenTimer.cpp: the address, the names and what its numbers mean.
class SevenTimer : public JsonReader
{
public:
    // The question at `latitude`, `longitude` (tenths of a degree); returns its length, 0 when it does not fit.
    static int url( int latitude, int longitude, char *url, int size );

    explicit SevenTimer( Seeing &seeing );

    // The whole answer arrived with a time and at least two steps.
    bool complete() const;

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    Seeing &m_seeing;
    int64_t m_start = 0;    // the forecast's start, Unix time
    int m_firstHours = 0;   // the first step's time after it
    int m_hours = -1;       // of the step being read, -1: not given
    Seeing::Step m_step = { Seeing::Unknown, Seeing::Unknown };
    bool m_uneven = false;
};
