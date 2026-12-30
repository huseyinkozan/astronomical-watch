// Host tests of the internet updates' rules (main/SyncRules.*) and the network list (main/WifiNetworks.*).
#include <cstdio>
#include <cstring>

#include "SyncRules.h"
#include "WifiNetworks.h"

static int s_failures = 0;

static void check( bool good, const char *what )
{
    if ( !good ) {
        ++s_failures;
        printf( "FAILED: %s\n", what );
    }
}

static void testDue()
{
    const int64_t now = 1798560000;
    SyncRules::State state = { true, 360, 0, 0, 0 };
    check( SyncRules::due( state, now ), "never updated: due" );
    state.on = false;
    check( !SyncRules::due( state, now ), "off: never due" );
    state.on = true;

    SyncRules::tried( state, now, true, false );
    check( !SyncRules::due( state, now + 359 * 60 ), "before the interval" );
    check( SyncRules::due( state, now + 360 * 60 ), "after the interval" );
    check( SyncRules::due( state, now - 60 ), "the clock set back" );

    // Failures: 10, 20, 40, ... minutes, never more than the interval.
    const int waits[7] = { 10, 20, 40, 80, 160, 320, 360 };
    int64_t at = now + 360 * 60;
    for ( int i = 0; i < 7; ++i ) {
        SyncRules::tried( state, at, false, false );
        check( !SyncRules::due( state, at + waits[i] * 60 - 1 ), "retry too early" );
        check( SyncRules::due( state, at + waits[i] * 60 ), "retry due" );
        at += waits[i] * 60;
    }
    state.failures = 1000;
    check( SyncRules::due( state, at + 360 * 60 ), "many failures: the interval" );
    SyncRules::tried( state, at, true, false );
    check( state.failures == 0 && state.okAt == at, "a good one ends the failures" );

    // Away from the known networks: always 10 minutes, also after other failures.
    SyncRules::tried( state, at + 360 * 60, false, false );
    SyncRules::tried( state, at + 380 * 60, false, false );
    for ( int i = 0; i < 20; ++i ) {
        const int64_t tried = at + ( 400 + i * 10 ) * 60;
        SyncRules::tried( state, tried, false, true );
        check( !SyncRules::due( state, tried + 10 * 60 - 1 ) && SyncRules::due( state, tried + 10 * 60 ), "away: every 10 minutes" );
    }

    SyncRules::Channels channels = {};
    check( SyncRules::scansAll( channels, now ), "channels: never scanned" );
    channels.scannedAt = now;
    check( !SyncRules::scansAll( channels, now + 3599 ) && SyncRules::scansAll( channels, now + 3600 ), "channels: all once an hour" );
    check( SyncRules::scansAll( channels, now - 60 ) && SyncRules::scansAll( channels, 0 ), "channels: the clock set back or not set" );

    SyncRules::State near = { true, 360, now, now, 0 };
    check( SyncRules::weakestSignal( near, now + 720 * 60 ) == -65, "signal: only a strong one" );
    check( SyncRules::weakestSignal( near, now + 720 * 60 + 1 ) == -80, "signal: a weaker one after two intervals" );
    near.okAt = 0;
    check( SyncRules::weakestSignal( near, now ) == -80, "signal: a weaker one for the first update" );

    // Without a time: three tries.
    SyncRules::State unset = { true, 360, 0, 0, 0 };
    for ( int i = 0; i < 3; ++i ) {
        check( SyncRules::due( unset, 0 ), "clock not set: tried" );
        SyncRules::tried( unset, 0, false, i == 1 );
    }
    check( !SyncRules::due( unset, 0 ), "clock not set: no fourth try" );
}

static void testClock()
{
    check( !SyncRules::setsClock( 499, 3600 ), "a small error stays" );
    check( SyncRules::setsClock( 500, 3600 ), "half a second is set" );
    check( SyncRules::setsClock( -500, 3600 ), "half a second slow is set" );
    check( SyncRules::setsClock( 10, SyncRules::RateSeconds ), "set after two days" );
    check( SyncRules::setsClock( 0, -5 ), "set in the future: set again" );
}

static void testOffset()
{
    // Winter time from 2026-10-25 01:00 UTC, summer time from 2027-03-28 01:00 UTC.
    const Zone berlin = { 60, { 29920860, 0 }, { 120, 0 } };
    const int64_t change = 29920860LL * 60;
    check( !SyncRules::changesOffset( berlin, change - 30 * 86400LL, 60 ), "the same offset" );
    check( SyncRules::changesOffset( berlin, change - 30 * 86400LL, 120 ), "another offset" );
    check( !SyncRules::changesOffset( berlin, change - 3600, 120 ), "an hour before the change" );
    check( !SyncRules::changesOffset( berlin, change + 3600, 60 ), "an hour after the change" );
    check( SyncRules::changesOffset( berlin, change + 2 * 86400LL, 60 ), "the change did not come" );
    const Zone fixed = { 180, { 0, 0 }, { 0, 0 } };
    check( !SyncRules::changesOffset( fixed, change, 180 ), "no changes known, the same" );
    check( SyncRules::changesOffset( fixed, change, 120 ), "no changes known, another" );
}

static void put( uint8_t *at, uint32_t value )
{
    for ( int i = 0; i < 4; ++i ) {
        at[i] = static_cast<uint8_t>( value >> ( 24 - 8 * i ) );
    }
}

static void testNtp()
{
    const uint8_t cookie[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t packet[SyncRules::NtpSize] = {};
    packet[0] = 0x24;  // version 4, server
    packet[1] = 3;
    memcpy( packet + 24, cookie, 8 );
    put( packet + 40, 1798560000U + 2208988800U );
    put( packet + 44, 0x80000000U );
    int64_t ms = 0;
    check( SyncRules::parseNtp( packet, cookie, ms ) && ms == 1798560000500LL, "half past the second" );
    // Past the 32-bit overflow of 2036-02-07.
    put( packet + 40, 2100000000U + 2208988800U );
    check( SyncRules::parseNtp( packet, cookie, ms ) && ms == 2100000000500LL, "after 2036" );
    put( packet + 40, 5 );
    check( SyncRules::parseNtp( packet, cookie, ms ), "just after the overflow" );
    put( packet + 40, 1000000000U + 2208988800U );
    check( !SyncRules::parseNtp( packet, cookie, ms ), "a time long past" );
    put( packet + 40, 1798560000U + 2208988800U );
    packet[0] = 0xE4;
    check( !SyncRules::parseNtp( packet, cookie, ms ), "the server's clock not set" );
    packet[0] = 0x23;
    check( !SyncRules::parseNtp( packet, cookie, ms ), "not a server's" );
    packet[0] = 0x24;
    packet[1] = 0;
    check( !SyncRules::parseNtp( packet, cookie, ms ), "a refusal (kiss of death)" );
    packet[1] = 3;
    packet[30] = 9;
    check( !SyncRules::parseNtp( packet, cookie, ms ), "someone else's answer" );
}

static void testNetworks()
{
    static WifiNetworks list = {};
    check( !list.add( "", "12345678" ), "no name" );
    check( !list.add( "Home", "1234567" ), "a password of 7" );
    check( list.add( "Home", "12345678" ), "a password of 8" );
    check( !list.add( "Home", "87654321" ), "twice" );
    check( list.add( "Cafe", "" ), "an open network" );
    check( !list.add( "123456789012345678901234567890123", "" ), "a name of 33" );
    check( list.add( "12345678901234567890123456789012", "" ), "a name of 32" );
    char longPassword[66];
    memset( longPassword, 'a', 65 );
    longPassword[65] = '\0';
    check( !list.add( "Long", longPassword ), "a password of 65" );
    longPassword[64] = '\0';
    check( list.add( "Long", longPassword ), "a password of 64" );
    check( list.add( "Fifth", "" ) && !list.add( "Sixth", "" ), "five networks" );
    check( list.find( "Cafe" ) == 1 && list.find( "cafe" ) == 1 && list.find( "Caf" ) == -1, "found, capitals or not" );
}

int main()
{
    testDue();
    testClock();
    testOffset();
    testNtp();
    testNetworks();
    printf( "Sync rules: %s\n", s_failures == 0 ? "OK" : "FAILED" );
    return s_failures == 0 ? 0 : 1;
}
