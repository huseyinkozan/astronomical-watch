#include "Emsc.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Dates.h"

// About 560 bytes for each; a series of hundreds is cut there.
static const int s_mostEvents = 60;
static const double s_degreeKm = 111.2;
static const double s_unknown = 1000;

int Emsc::url( int latitude, int longitude, int fromKm, int toKm, int magnitude, int64_t now, char *url, int size )
{
    int year = 0;
    int month = 0;
    int day = 0;
    Dates::civil( static_cast<int>( now / 86400 ) - Quakes::Days, year, month, day );
    const int length = snprintf( url, size,
                                 "https://www.seismicportal.eu/fdsnws/event/1/query?format=json&orderby=time&lat=%.1f&lon=%.1f&minradius=%.2f&maxradius=%.2f"
                                 "&minmag=%d&start=%04d-%02d-%02d&limit=%d",
                                 latitude / 10.0, longitude / 10.0, fromKm / s_degreeKm, toKm / s_degreeKm, magnitude, year, month, day, s_mostEvents );
    return length < size ? length : 0;
}

Emsc::Emsc( Quakes &quakes, int64_t now )
    : m_quakes( quakes )
    , m_now( now )
{
    startEvent();
}

void Emsc::startEvent()
{
    m_time = 0;
    m_latitude = s_unknown;
    m_longitude = s_unknown;
    m_magnitude = s_unknown;
    m_natural = true;
}

void Emsc::onValue( const char *object, const char *key, int, const char *text )
{
    if ( strcmp( object, "properties" ) != 0 ) {
        return;
    }
    if ( strcmp( key, "time" ) == 0 ) {
        m_time = timeOf( text );
    } else if ( strcmp( key, "lat" ) == 0 ) {
        numberOf( text, m_latitude );
    } else if ( strcmp( key, "lon" ) == 0 ) {
        numberOf( text, m_longitude );
    } else if ( strcmp( key, "mag" ) == 0 ) {
        numberOf( text, m_magnitude );
    } else if ( strcmp( key, "evtype" ) == 0 ) {
        // "k" known or "s" suspected, then what it was: not explosions, mines, rock bursts, landslides.
        m_natural = strlen( text ) != 2 || strchr( "xmnrs", text[1] ) == nullptr;
    }
}

void Emsc::onObjectEnd( const char *object )
{
    if ( strcmp( object, "properties" ) != 0 ) {
        return;
    }
    if ( m_natural && m_time != 0 && m_time <= m_now + 3600 && std::fabs( m_latitude ) <= 90 && std::fabs( m_longitude ) <= 180 && m_magnitude > 0 &&
         m_magnitude < 10 ) {
        m_quakes.add( { m_time, static_cast<int16_t>( std::lround( m_latitude * 100 ) ), static_cast<int16_t>( std::lround( m_longitude * 100 ) ),
                        static_cast<uint8_t>( std::lround( m_magnitude * 10 ) ) } );
    }
    startEvent();
}
