#include "SevenTimer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"

// The page behind the documented bin/api.pl, which sends some places on to it over HTTPS.
static const char *const s_address = "http://www.7timer.info/bin/astro.php";
static const char *const s_steps = "dataseries";

// Both scales go from 1 (best) to 8: the seeing below 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5 arc seconds and more, the
// transparency below 0.3, 0.4, 0.5, 0.6, 0.7, 0.85, 1 magnitudes per air mass and more. -9999: not known.
static Seeing::Grade gradeOf( int value )
{
    return value < 1 || value > 8 ? Seeing::Unknown : static_cast<Seeing::Grade>( Seeing::Excellent + ( value - 1 ) / 2 );
}

int SevenTimer::url( int latitude, int longitude, char *url, int size )
{
    const int length = snprintf( url, size, "%s?lon=%.1f&lat=%.1f&ac=0&unit=metric&output=json&tzshift=0", s_address,
                                 longitude / 10.0, latitude / 10.0 );
    return length < size ? length : 0;
}

SevenTimer::SevenTimer( Seeing &seeing )
    : m_seeing( seeing )
{
    m_seeing.clear();
}

void SevenTimer::onValue( const char *object, const char *key, int, const char *text )
{
    if ( strcmp( key, "init" ) == 0 ) {
        // The start in UTC as YYYYMMDDHH.
        int year = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        if ( sscanf( text, "%4d%2d%2d%2d", &year, &month, &day, &hour ) == 4 && year > 2000 && month >= 1 && month <= 12 ) {
            m_start = Dates::dayNumber( year, month, day ) * 86400LL + hour * 3600;
        }
    } else if ( strcmp( object, s_steps ) == 0 ) {
        if ( strcmp( key, "timepoint" ) == 0 ) {
            m_hours = atoi( text );
        } else if ( strcmp( key, "seeing" ) == 0 ) {
            m_step.seeing = gradeOf( atoi( text ) );
        } else if ( strcmp( key, "transparency" ) == 0 ) {
            m_step.transparency = gradeOf( atoi( text ) );
        }
    }
}

void SevenTimer::onObjectEnd( const char *object )
{
    if ( object[0] == '\0' ) {
        // The start may stand anywhere in the answer.
        m_seeing.firstStep = m_start + m_firstHours * 3600LL;
    }
    if ( strcmp( object, s_steps ) != 0 ) {
        return;
    }
    if ( m_hours >= 0 && m_seeing.count < Seeing::StepCount ) {
        if ( m_seeing.count == 0 ) {
            m_firstHours = m_hours;
        } else if ( m_seeing.count == 1 && m_hours > m_firstHours && m_hours - m_firstHours <= 24 ) {
            m_seeing.stepHours = static_cast<uint8_t>( m_hours - m_firstHours );
        }
        m_uneven = m_uneven || m_hours != m_firstHours + m_seeing.count * m_seeing.stepHours;
        m_seeing.steps[m_seeing.count++] = m_step;
    }
    m_hours = -1;
    m_step = { Seeing::Unknown, Seeing::Unknown };
}

bool SevenTimer::complete() const
{
    return ended() && m_start != 0 && m_seeing.count >= 2 && !m_uneven;
}
