#include "LaunchLibrary.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

static_assert( Launches::MaxCount == 7, "as in the address" );
// 2.2.0: the short list of 2.3.0 leaves out the site, its long one is 9 KB for each launch.
const char *const LaunchLibrary::Url = "https://ll.thespacedevs.com/2.2.0/launch/upcoming/?mode=list&limit=7";

// The service's numbers.
static const int s_statusToBeDetermined = 2;
static const int s_statusHold = 5;
static const int s_statusToBeConfirmed = 8;
static const int s_precisionMinute = 1;  // 0: to the second; 2: hour; 3, 4: part of the day
static const int s_precisionDay = 5;     // more: week, month...

// Only what the fonts have: letters outside ASCII come as \uXXXX and are left out.
static void copyPlain( const char *text, char *out, int size )
{
    int length = 0;
    for ( int i = 0; text[i] != '\0' && length < size - 1; ++i ) {
        if ( text[i] == '\\' && text[i + 1] == 'u' ) {
            for ( int k = 0; k < 5 && text[i + 1] != '\0'; ++k ) {
                ++i;
            }
        } else if ( text[i] >= ' ' && text[i] <= '~' && text[i] != '\\' ) {
            out[length++] = text[i];
        }
    }
    while ( length > 0 && out[length - 1] == ' ' ) {
        --length;
    }
    out[length] = '\0';
}

// "Vandenberg SFB, CA, USA" is Vandenberg, "Jiuquan Satellite Launch Center" Jiuquan.
static void copySite( const char *text, char *out, int size )
{
    static const char *const s_ends[] = { ",", " Space ", " SFB", " SFS", " Satellite", " Launch", " Cosmodrome", " Spaceport" };
    char site[32];
    snprintf( site, sizeof( site ), "%s", text );
    for ( size_t i = 0; i < sizeof( s_ends ) / sizeof( s_ends[0] ); ++i ) {
        char *end = strstr( site, s_ends[i] );
        if ( end != nullptr ) {
            *end = '\0';
        }
    }
    copyPlain( site, out, size );
}

LaunchLibrary::LaunchLibrary( Launches &launches )
    : m_launches( launches )
{
    startLaunch();
}

bool LaunchLibrary::complete() const
{
    return ended() && m_listed;
}

void LaunchLibrary::startLaunch()
{
    m_launch = {};
    m_status = s_statusToBeDetermined;
    m_precision = s_precisionMinute;
}

void LaunchLibrary::onValue( const char *object, const char *key, int, const char *text )
{
    if ( strcmp( object, "status" ) == 0 && strcmp( key, "id" ) == 0 ) {
        m_status = atoi( text );
    } else if ( strcmp( object, "net_precision" ) == 0 && strcmp( key, "id" ) == 0 ) {
        m_precision = atoi( text );
    } else if ( strcmp( object, "results" ) != 0 || strcmp( text, "null" ) == 0 ) {
        return;
    } else if ( strcmp( key, "name" ) == 0 ) {
        // "Falcon 9 Block 5 | USSF-494"
        char rocket[32];
        snprintf( rocket, sizeof( rocket ), "%s", text );
        char *bar = strstr( rocket, " | " );
        if ( bar != nullptr ) {
            *bar = '\0';
        }
        copyPlain( rocket, m_launch.rocket, sizeof( m_launch.rocket ) );
    } else if ( strcmp( key, "mission" ) == 0 ) {
        copyPlain( text, m_launch.mission, sizeof( m_launch.mission ) );
    } else if ( strcmp( key, "location" ) == 0 ) {
        copySite( text, m_launch.site, sizeof( m_launch.site ) );
    } else if ( strcmp( key, "net" ) == 0 ) {
        m_launch.time = timeOf( text );
    }
}

void LaunchLibrary::onObjectEnd( const char *object )
{
    if ( strcmp( object, "results" ) != 0 ) {
        return;
    }
    if ( m_launch.rocket[0] != '\0' && m_launch.time != 0 ) {
        m_listed = true;
        if ( m_precision >= s_precisionDay ) {
            // Its noon, not midnight in UTC, so that the day is the same in most time zones.
            m_launch.time = m_launch.time / 86400 * 86400 + 43200;
        }
        if ( m_launches.count < Launches::MaxCount ) {
            m_launch.sure = m_status != s_statusToBeDetermined && m_status != s_statusToBeConfirmed && m_status != s_statusHold &&
                            m_precision <= s_precisionMinute;
            m_launches.list[m_launches.count++] = m_launch;
        }
    }
    startLaunch();
}
