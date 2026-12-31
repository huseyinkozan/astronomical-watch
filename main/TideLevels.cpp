#include "TideLevels.h"

#include <cmath>

// The water has to turn by this much, so that ripples of the model are no waters.
static const int s_leastTurn = 5;

// The top (or bottom) of the parabola through three hourly levels.
static TideLevels::Water waterAt( const int16_t *hours, int hour, int64_t firstHour, bool high )
{
    const double before = hours[hour - 1] - hours[hour];
    const double after = hours[hour + 1] - hours[hour];
    const double bend = before + after;
    const double shift = bend != 0 ? ( before - after ) / ( 2 * bend ) : 0;
    const double level = hours[hour] - ( before - after ) * shift / 4;
    return { static_cast<int32_t>( firstHour / 60 + std::lround( ( hour + shift ) * 60 ) ), static_cast<int16_t>( std::lround( level ) ), high };
}

void TideLevels::fill( const int16_t *hours, int hourCount, int64_t firstHour )
{
    count = 0;
    int known = 0;
    int64_t sum = 0;
    while ( known < hourCount && hours[known] != Unknown ) {
        sum += hours[known];
        ++known;
    }
    if ( known == 0 ) {
        return;
    }
    const int mean = static_cast<int>( std::lround( static_cast<double>( sum ) / known ) );
    int highest = 0;
    int lowest = 0;
    // 1: rising, a high water comes next; -1: falling; 0: not known yet.
    int direction = 0;
    for ( int i = 1; i < known && count < MaxWaters; ++i ) {
        highest = hours[i] > hours[highest] ? i : highest;
        lowest = hours[i] < hours[lowest] ? i : lowest;
        const bool turnedDown = direction >= 0 && hours[highest] - hours[i] >= s_leastTurn;
        const bool turnedUp = direction <= 0 && hours[i] - hours[lowest] >= s_leastTurn;
        if ( !turnedDown && !turnedUp ) {
            continue;
        }
        const int turn = turnedDown ? highest : lowest;
        // At the first hour the water may have turned before.
        if ( turn > 0 ) {
            waters[count] = waterAt( hours, turn, firstHour, turnedDown );
            waters[count].centimetres = static_cast<int16_t>( waters[count].centimetres - mean );
            ++count;
        }
        direction = turnedDown ? -1 : 1;
        highest = i;
        lowest = i;
    }
}

bool TideLevels::tidal() const
{
    // The seas with one tide a day have two waters in it.
    return count >= HourCount / 24;
}

int TideLevels::waterFrom( int64_t time ) const
{
    int i = 0;
    while ( i < count && waters[i].minute * 60LL < time ) {
        ++i;
    }
    return i;
}

// The water at or before `now` that has another after it; -1: none.
int TideLevels::before( int64_t now ) const
{
    const int next = waterFrom( now + 1 );
    return next > 0 && next < count ? next - 1 : -1;
}

Tide::State TideLevels::at( int64_t now ) const
{
    Tide::State state = {};
    const int i = before( now );
    if ( i < 0 ) {
        return state;
    }
    const double start = waters[i].minute * 60.0;
    const double part = ( now - start ) / ( waters[i + 1].minute * 60.0 - start );
    const double fallen = ( 1 - std::cos( M_PI * part ) ) / 2;
    state.valid = true;
    state.rising = !waters[i].high;
    state.level = static_cast<int>( std::lround( 1000 * ( state.rising ? fallen : 1 - fallen ) ) );
    return state;
}

int TideLevels::centimetresAt( int64_t now ) const
{
    const int i = before( now );
    if ( i < 0 ) {
        return Unknown;
    }
    const Tide::State state = at( now );
    const int low = waters[state.rising ? i : i + 1].centimetres;
    const int high = waters[state.rising ? i + 1 : i].centimetres;
    return low + static_cast<int>( std::lround( ( high - low ) * state.level / 1000.0 ) );
}

void TideLevels::range( int &lowest, int &highest ) const
{
    lowest = 0;
    highest = 0;
    for ( int i = 0; i < count; ++i ) {
        lowest = waters[i].centimetres < lowest ? waters[i].centimetres : lowest;
        highest = waters[i].centimetres > highest ? waters[i].centimetres : highest;
    }
}
