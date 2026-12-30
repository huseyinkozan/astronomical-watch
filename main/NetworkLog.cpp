#include "NetworkLog.h"

#include <cstdio>
#include <ctime>

static_assert( sizeof( NetworkLog::Entry ) == 28, "saved as it is" );

// Internet::Result, which the host tests cannot include.
static const uint8_t s_noNetwork = 2;

void NetworkLog::Ring::add( const Entry &entry )
{
    entries[next] = entry;
    next = static_cast<uint16_t>( ( next + 1 ) % Capacity );
    count = count < Capacity ? static_cast<uint16_t>( count + 1 ) : count;
}

void NetworkLog::Ring::replaceLast( const Entry &entry )
{
    if ( count == 0 ) {
        add( entry );
        return;
    }
    entries[( next + Capacity - 1 ) % Capacity] = entry;
}

const NetworkLog::Entry &NetworkLog::Ring::at( int index ) const
{
    return entries[( next + Capacity - count + index ) % Capacity];
}

bool NetworkLog::merge( Entry &last, const Entry &entry )
{
    if ( last.tries == 0 || last.result != s_noNetwork || entry.result != s_noNetwork || last.flags != entry.flags || entry.lastTime < last.lastTime ) {
        return false;
    }
    last.lastTime = entry.lastTime;
    last.tries = static_cast<uint16_t>( last.tries + entry.tries );
    last.scansOfAll = static_cast<uint16_t>( last.scansOfAll + entry.scansOfAll );
    last.searchMs += entry.searchMs;
    last.totalMs += entry.totalMs;
    last.batteryLast = entry.batteryLast;
    if ( entry.signal != 0 && ( last.signal == 0 || entry.signal > last.signal ) ) {
        last.signal = entry.signal;
        last.network = entry.network;
        last.channel = entry.channel;
    }
    return true;
}

static void localTime( uint32_t time, int utcOffsetMinutes, char *text, int size )
{
    const time_t local = static_cast<time_t>( time ) + utcOffsetMinutes * 60;
    tm fields = {};
    gmtime_r( &local, &fields );
    strftime( text, size, "%Y-%m-%d %H:%M", &fields );
}

void NetworkLog::line( const Entry &entry, int utcOffsetMinutes, char *text, int size )
{
    char first[20];
    char last[20];
    localTime( entry.time, utcOffsetMinutes, first, sizeof( first ) );
    localTime( entry.lastTime, utcOffsetMinutes, last, sizeof( last ) );
    snprintf( text, size, "NETWORK %s to %s result=%u tries=%u all=%u found=%u flags=0x%02X network=%u channel=%u signal=%d search=%ums total=%ums battery=%u/%u\n",
              first, last, entry.result, entry.tries, entry.scansOfAll, entry.foundBy, entry.flags, entry.network, entry.channel, entry.signal,
              static_cast<unsigned>( entry.searchMs ), static_cast<unsigned>( entry.totalMs ), entry.batteryFirst, entry.batteryLast );
}
