// Host test of main/NetworkLog.cpp. Build and run: sh tests/run_host_tests.sh

#include <cstdio>
#include <cstring>

#include "NetworkLog.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, bool good )
{
    ++s_checks;
    if ( !good ) {
        printf( "FAIL %s\n", name );
        ++s_failures;
    }
}

int main()
{
    const uint32_t now = 1798618500;  // 2026-12-30 08:15 UTC
    // time, lastTime, tries, all, search, total, result, foundBy, flags, network, channel, signal, battery first and last
    NetworkLog::Entry away = { now, now, 1, 1, 2600, 2700, 2, 0, 0, 0, 0, 0, 90, 90 };
    const NetworkLog::Entry quick = { now + 600, now + 600, 1, 0, 350, 370, 2, 0, 0, 1, 10, -78, 89, 89 };
    check( "tries without a network go together", NetworkLog::merge( away, quick ) );
    check( "their sums", away.time == now && away.lastTime == now + 600 && away.tries == 2 && away.scansOfAll == 1 && away.searchMs == 2950 &&
                             away.totalMs == 3070 && away.batteryFirst == 90 && away.batteryLast == 89 );
    check( "the strongest signal seen", away.signal == -78 && away.network == 1 && away.channel == 10 );
    NetworkLog::Entry weaker = quick;
    weaker.lastTime = now + 1200;
    weaker.signal = -90;
    check( "a weaker one leaves it", NetworkLog::merge( away, weaker ) && away.signal == -78 && away.tries == 3 );
    NetworkLog::Entry good = quick;
    good.result = 1;
    good.lastTime = now + 1800;
    check( "an update is an entry of its own", !NetworkLog::merge( away, good ) && !NetworkLog::merge( good, weaker ) );
    NetworkLog::Entry byHand = weaker;
    byHand.flags = NetworkLog::ByHand;
    byHand.lastTime = now + 1800;
    check( "so is a try by hand", !NetworkLog::merge( away, byHand ) );
    NetworkLog::Entry none = {};
    check( "nothing yet", !NetworkLog::merge( none, quick ) );

    static NetworkLog::Ring ring;
    ring.replaceLast( away );
    check( "the first entry", ring.count == 1 && ring.at( 0 ).tries == 3 );
    for ( int i = 0; i < 2 * NetworkLog::Capacity; ++i ) {
        NetworkLog::Entry entry = good;
        entry.time = now + i;
        ring.add( entry );
    }
    check( "a full ring, oldest first", ring.count == NetworkLog::Capacity && ring.at( 0 ).time == now + NetworkLog::Capacity &&
                                            ring.at( NetworkLog::Capacity - 1 ).time == now + 2 * NetworkLog::Capacity - 1 );
    ring.replaceLast( away );
    check( "the last one replaced", ring.count == NetworkLog::Capacity && ring.at( NetworkLog::Capacity - 1 ).time == now );

    char text[256];
    NetworkLog::line( away, 180, text, sizeof( text ) );
    check( "the line", strcmp( text, "NETWORK 2026-12-30 11:15 to 2026-12-30 11:35 result=2 tries=3 all=1 found=0 flags=0x00 network=1 channel=10 signal=-78 "
                                     "search=3300ms total=3440ms battery=90/89\n" ) == 0 );
    printf( "Network log: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
