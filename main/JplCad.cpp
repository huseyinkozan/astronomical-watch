#include "JplCad.h"

#include <cmath>
#include <cstdio>
#include <cstring>

static_assert( Asteroids::MostMoonDistances == 10 && Asteroids::Days == 30, "as in the address" );
// "now" is the start of the day in UTC. More than are kept, as uncertain ones are passed over.
const char *const JplCad::Url = "https://ssd-api.jpl.nasa.gov/cad.api?date-min=now&date-max=%2B30&dist-max=10LD&sort=date&limit=20";

static const double s_moonDistances = 389.17;       // in an astronomical unit
static const double s_unixEpoch = 2440587.5;        // as a Julian date
static const int s_dynamicalSeconds = 69;           // the service's time is ahead of UTC by this

JplCad::JplCad( Asteroids &asteroids )
    : m_asteroids( asteroids )
{
}

bool JplCad::complete() const
{
    return ended() && ( m_none || ( m_columns[Name] >= 0 && m_columns[Time] >= 0 && m_columns[Distance] >= 0 ) );
}

void JplCad::onValue( const char *object, const char *key, int index, const char *text )
{
    static const char *const s_names[ColumnCount] = { "des", "jd", "dist", "h", "t_sigma_f" };
    if ( strcmp( key, "count" ) == 0 ) {
        m_none = strcmp( text, "0" ) == 0;
    } else if ( strcmp( key, "fields" ) == 0 && index >= 0 ) {
        for ( int i = 0; i < ColumnCount; ++i ) {
            if ( strcmp( text, s_names[i] ) == 0 ) {
                m_columns[i] = index;
            }
        }
        m_lastColumn = index;
    } else if ( strcmp( object, "data" ) == 0 && index >= 0 ) {
        double value = 0;
        if ( index == 0 ) {
            m_pass = {};
            m_distance = 0;
            m_certain = true;
        }
        if ( index == m_columns[Name] ) {
            snprintf( m_pass.name, sizeof( m_pass.name ), "%.13s", text );
        } else if ( index == m_columns[Time] && numberOf( text, value ) ) {
            m_pass.time = std::llround( ( value - s_unixEpoch ) * 86400 ) - s_dynamicalSeconds;
        } else if ( index == m_columns[Distance] && numberOf( text, value ) ) {
            m_distance = value * s_moonDistances;
        } else if ( index == m_columns[Magnitude] && numberOf( text, value ) ) {
            m_pass.metres = Asteroids::metresOf( value );
        } else if ( index == m_columns[TimeError] ) {
            // "7_17:14": 7 days and more. Seen only for a few days once, such a pass may as well be somewhere else.
            m_certain = strchr( text, '_' ) == nullptr;
        }
        if ( index == m_lastColumn && m_certain && m_pass.name[0] != '\0' && m_pass.time > 0 && m_distance > 0 && m_distance < 100 &&
             m_asteroids.count < Asteroids::MaxCount ) {
            m_pass.distance = static_cast<uint16_t>( std::lround( m_distance * 100 ) );
            m_asteroids.list[m_asteroids.count++] = m_pass;
        }
    }
}

void JplCad::onObjectEnd( const char * )
{
}
