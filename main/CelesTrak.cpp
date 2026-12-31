#include "CelesTrak.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"

// By the catalogue number (Tiangong's: its first module, Tianhe). No place goes out.
const char *const CelesTrak::Urls[Passes::StationCount] = { "http://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=JSON",
                                                            "http://celestrak.org/NORAD/elements/gp.php?CATNR=48274&FORMAT=JSON" };

static const struct
{
    const char *key;
    double Satellite::Elements::*element;
} s_fields[] = { { "INCLINATION", &Satellite::Elements::inclination }, { "RA_OF_ASC_NODE", &Satellite::Elements::node },
                 { "ECCENTRICITY", &Satellite::Elements::eccentricity }, { "ARG_OF_PERICENTER", &Satellite::Elements::perigee },
                 { "MEAN_ANOMALY", &Satellite::Elements::anomaly },     { "MEAN_MOTION", &Satellite::Elements::motion },
                 { "BSTAR", &Satellite::Elements::drag } };
static const int s_fieldCount = sizeof( s_fields ) / sizeof( s_fields[0] );

CelesTrak::CelesTrak( Satellite::Elements &elements )
    : m_elements( elements )
{
    m_elements = {};
}

void CelesTrak::onObjectEnd( const char * )
{
}

void CelesTrak::onValue( const char *, const char *key, int, const char *text )
{
    if ( strcmp( key, "EPOCH" ) == 0 ) {
        // UTC, "2026-12-29T15:14:59.331552".
        int year = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        int minute = 0;
        double second = 0;
        if ( sscanf( text, "%4d-%2d-%2dT%2d:%2d:%lf", &year, &month, &day, &hour, &minute, &second ) == 6 && year > 2000 && month >= 1 &&
             month <= 12 ) {
            m_elements.epochMs = ( Dates::dayNumber( year, month, day ) * 86400LL + hour * 3600 + minute * 60 ) * 1000 + std::llround( second * 1000 );
            m_received |= 1 << s_fieldCount;
        }
        return;
    }
    for ( int i = 0; i < s_fieldCount; ++i ) {
        if ( strcmp( key, s_fields[i].key ) == 0 ) {
            char *end = nullptr;
            const double value = strtod( text, &end );
            if ( end != text && *end == '\0' && std::isfinite( value ) ) {
                m_elements.*s_fields[i].element = value;
                m_received |= 1 << i;
            }
        }
    }
}

bool CelesTrak::complete() const
{
    return ended() && m_received == ( 2 << s_fieldCount ) - 1;
}
