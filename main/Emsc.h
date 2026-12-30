#pragma once

#include "JsonReader.h"
#include "Quakes.h"

// The European-Mediterranean Seismological Centre (docs/internet.md): the address and the reader of its answer. All that
// depends on the service is here and in Emsc.cpp. HTTPS only.
class Emsc : public JsonReader
{
public:
    // Of the earthquakes in a ring around a place (tenths of a degree), from `magnitude` on; 0: `url` is too small.
    static int url( int latitude, int longitude, int fromKm, int toKm, int magnitude, int64_t now, char *url, int size );

    // Adds to the list; the rest is left to the caller.
    Emsc( Quakes &quakes, int64_t now );

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    void startEvent();

    Quakes &m_quakes;
    int64_t m_now;
    // Of the event being read.
    int64_t m_time;
    double m_latitude;
    double m_longitude;
    double m_magnitude;
    bool m_natural;
};
