#include "SyncRules.h"

#include <cstdlib>
#include <cstring>

// The first try after a failed one; each further one waits twice as long, up to the interval.
static const int s_retryMinutes = 15;
// Tries while the clock is not set, when nothing can be timed.
static const int s_unsetTries = 3;

bool SyncRules::due( const State &state, int64_t now )
{
    if ( !state.on ) {
        return false;
    }
    if ( now <= 0 ) {
        return state.failures < s_unsetTries;
    }
    // A time in the future: the clock was set back since, so it says nothing.
    const bool updated = state.okAt > 0 && state.okAt <= now;
    if ( updated && now - state.okAt < state.intervalMinutes * 60LL ) {
        return false;
    }
    if ( state.failures == 0 || state.triedAt <= 0 || state.triedAt > now ) {
        return true;
    }
    int wait = s_retryMinutes;
    for ( int i = 1; i < state.failures && wait < state.intervalMinutes; ++i ) {
        wait *= 2;
    }
    wait = wait < state.intervalMinutes ? wait : state.intervalMinutes;
    return now - state.triedAt >= wait * 60LL;
}

void SyncRules::tried( State &state, int64_t now, bool good )
{
    state.triedAt = now;
    state.failures = good ? 0 : state.failures + 1;
    if ( good ) {
        state.okAt = now;
    }
}

bool SyncRules::setsClock( int64_t errorMs, int64_t secondsSinceSet )
{
    return errorMs <= -500 || errorMs >= 500 || secondsSinceSet < 0 || secondsSinceSet >= RateSeconds;
}

bool SyncRules::changesOffset( const Zone &zone, int64_t now, int serverOffset )
{
    for ( int i = 0; i < 2; ++i ) {
        const int64_t change = zone.changeAt[i] * 60LL;
        if ( change != 0 && now > change - 86400 && now < change + 86400 ) {
            return false;
        }
    }
    return Zones::offsetAt( zone, now ) != serverOffset;
}

bool SyncRules::parseUtcOffset( const char *json, int &minutes )
{
    static const char *s_key = "\"utc_offset_seconds\":";
    const char *found = strstr( json, s_key );
    if ( found == nullptr ) {
        return false;
    }
    found += strlen( s_key );
    char *end = nullptr;
    const long seconds = strtol( found, &end, 10 );
    // The number must have ended: an answer cut in the middle of it would be believed otherwise.
    if ( end == found || ( *end != ',' && *end != '}' ) || seconds % 60 != 0 || seconds < -12 * 3600 || seconds > 14 * 3600 ) {
        return false;
    }
    minutes = static_cast<int>( seconds / 60 );
    return true;
}

bool SyncRules::parseNtp( const uint8_t packet[NtpSize], const uint8_t cookie[8], int64_t &unixMs )
{
    const int leap = packet[0] >> 6;
    const int mode = packet[0] & 7;
    const int stratum = packet[1];
    if ( leap == 3 || mode != 4 || stratum < 1 || stratum > 15 || memcmp( packet + 24, cookie, 8 ) != 0 ) {
        return false;
    }
    uint32_t seconds = 0;
    uint32_t fraction = 0;
    for ( int i = 0; i < 4; ++i ) {
        seconds = seconds << 8 | packet[40 + i];
        fraction = fraction << 8 | packet[44 + i];
    }
    // Seconds since 1900, 32 bits: the difference to 1970 stays right past their overflow in 2036.
    const uint32_t unixSeconds = seconds - 2208988800U;
    if ( unixSeconds < 1700000000U ) {
        return false;
    }
    unixMs = unixSeconds * 1000LL + static_cast<int64_t>( fraction * 1000ULL >> 32 );
    return true;
}
