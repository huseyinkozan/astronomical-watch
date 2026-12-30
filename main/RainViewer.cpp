#include "RainViewer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "RadarPicture.h"

// Plain HTTP, which the service answers too: the check of its two chains of certificates took 7 s.
const char *const RainViewer::Url = "http://api.rainviewer.com/public/weather-maps.json";

bool RainViewer::complete() const
{
    return ended() && m_count > 0 && m_host[0] != '\0';
}

int RainViewer::count() const
{
    return m_count;
}

int64_t RainViewer::timeOfFrame( int back ) const
{
    return m_frames[back].time;
}

int RainViewer::frameUrl( int back, int latitude, int longitude, char *url, int size ) const
{
    // Colours 2, not smoothed, snow not marked.
    const int length = snprintf( url, size, "http://%s%s/%d/%d/%.1f/%.1f/2/0_0.png", m_host, m_frames[back].path, RadarPicture::Pixels,
                                 RadarPicture::zoomOf( latitude ), latitude / 10.0, longitude / 10.0 );
    return length < size ? length : 0;
}

int RainViewer::coverUrl( int latitude, int longitude, char *url, int size ) const
{
    const int length = snprintf( url, size, "http://%s/v2/coverage/0/%d/%d/%.1f/%.1f/0/0_0.png", m_host, RadarPicture::Pixels,
                                 RadarPicture::zoomOf( latitude ), latitude / 10.0, longitude / 10.0 );
    return length < size ? length : 0;
}

void RainViewer::onValue( const char *object, const char *key, int, const char *text )
{
    if ( strcmp( key, "host" ) == 0 && object[0] == '\0' ) {
        // "https://tilecache.rainviewer.com"
        const char *name = strstr( text, "://" );
        snprintf( m_host, sizeof( m_host ), "%s", name != nullptr ? name + 3 : "" );
    } else if ( strcmp( object, "past" ) == 0 && strcmp( key, "time" ) == 0 ) {
        m_next.time = strtoll( text, nullptr, 10 );
    } else if ( strcmp( object, "past" ) == 0 && strcmp( key, "path" ) == 0 ) {
        snprintf( m_next.path, sizeof( m_next.path ), "%s", text );
    }
}

void RainViewer::onObjectEnd( const char *object )
{
    if ( strcmp( object, "past" ) != 0 || m_next.time <= 0 || m_next.path[0] != '/' ) {
        return;
    }
    // The service lists the oldest first.
    for ( int i = Radar::FrameCount - 1; i > 0; --i ) {
        m_frames[i] = m_frames[i - 1];
    }
    m_frames[0] = m_next;
    m_count = m_count < Radar::FrameCount ? m_count + 1 : m_count;
    m_next = {};
}
