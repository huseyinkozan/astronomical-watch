#include "Cobs.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static const double s_unknown = 1000;

int Cobs::url( int latitude, int longitude, char *url, int size )
{
    // Without `alt` the service takes its own observatory for the place. filter=1: observed in the last 30 days, not only
    // predicted: predictions can be wrong by several magnitudes.
    const int length = snprintf( url, size, "https://cobs.si/api/planner.api?lat=%.1f&long=%.1f&alt=0&lim_mag=%d&min_alt=%d&filter=1",
                                 latitude / 10.0, longitude / 10.0, Comet::FaintestMagnitude, Comet::LowestDegrees );
    return length < size ? length : 0;
}

// "15:31:15.53" or "-0:24:11.8", in the unit of the first number.
static double sixtieths( const char *text )
{
    int whole = 0;
    int minutes = 0;
    float seconds = 0;
    const bool below = text[0] == '-';
    if ( sscanf( below ? text + 1 : text, "%d:%d:%f", &whole, &minutes, &seconds ) != 3 ) {
        return s_unknown;
    }
    const double value = whole + minutes / 60.0 + seconds / 3600.0;
    return below ? -value : value;
}

// "C/2023 A3 (Tsuchinshan-ATLAS)" is Tsuchinshan-ATLAS, "13P/Olbers" Olbers. The reader cuts long names.
static void copyName( const char *text, char *out, int size )
{
    const char *from = strchr( text, '(' );
    if ( from == nullptr ) {
        from = strchr( text, '/' );
    }
    from = from != nullptr ? from + 1 : text;
    int length = 0;
    for ( int i = 0; from[i] != '\0' && from[i] != ')' && from[i] != '\\' && length < size - 1; ++i ) {
        if ( from[i] >= ' ' && from[i] <= '~' ) {
            out[length++] = from[i];
        }
    }
    out[length] = '\0';
}

Cobs::Cobs( Comet &comet )
    : m_comet( comet )
{
    startComet();
}

bool Cobs::complete() const
{
    return ended() && m_planned;
}

void Cobs::startComet()
{
    m_read = {};
    m_magnitude = s_unknown;
    m_rightAscension = s_unknown;
    m_declination = s_unknown;
}

void Cobs::onValue( const char *object, const char *key, int, const char *text )
{
    if ( strcmp( object, "limits" ) == 0 && strcmp( key, "mag" ) == 0 ) {
        m_planned = true;
    } else if ( strcmp( object, "comet_list" ) != 0 ) {
        return;
    } else if ( strcmp( key, "comet_fullname" ) == 0 ) {
        copyName( text, m_read.name, sizeof( m_read.name ) );
    } else if ( strcmp( key, "magnitude" ) == 0 ) {
        if ( !numberOf( text, m_magnitude ) ) {
            m_magnitude = s_unknown;
        }
    } else if ( strcmp( key, "best_ra" ) == 0 ) {
        m_rightAscension = sixtieths( text );
    } else if ( strcmp( key, "best_dec" ) == 0 ) {
        m_declination = sixtieths( text );
    }
}

void Cobs::onObjectEnd( const char *object )
{
    if ( strcmp( object, "comet_list" ) != 0 ) {
        return;
    }
    const int tenths = static_cast<int>( std::lround( m_magnitude * 10 ) );
    if ( m_read.name[0] != '\0' && std::fabs( m_magnitude ) < 30 && m_rightAscension >= 0 && m_rightAscension <= 24 &&
         std::fabs( m_declination ) <= 90 && ( !m_comet.exists || tenths < m_comet.magnitude ) ) {
        m_read.exists = true;
        m_read.magnitude = static_cast<int16_t>( tenths );
        m_read.rightAscension = static_cast<float>( m_rightAscension );
        m_read.declination = static_cast<float>( m_declination );
        m_comet = m_read;
    }
    startComet();
}
