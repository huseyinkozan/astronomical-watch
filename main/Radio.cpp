#include "Radio.h"

#include <cmath>

#include "Angles.h"

namespace {

const double s_night = Astronomy::SunCivil;  // the D layer goes soon after sunset

struct Transmitter
{
    uint16_t khz;
    Radio::Country country;
    Astronomy::Observer place;
};

// On the air in 2026 (docs/sources.md).
const Transmitter s_transmitters[] = {
    { 153, Radio::Romania, { 45.75, 25.61 } },   { 225, Radio::Poland, { 53.02, 18.26 } },    { 252, Radio::Algeria, { 36.57, 2.48 } },
    { 171, Radio::Morocco, { 34.97, -2.92 } },   { 164, Radio::Mongolia, { 47.80, 107.18 } }, { 209, Radio::Mongolia, { 48.00, 114.45 } },
    { 209, Radio::Mongolia, { 48.96, 89.97 } },  { 209, Radio::Mongolia, { 43.53, 104.41 } }, { 227, Radio::Mongolia, { 46.32, 96.26 } },
};
const int s_transmitterCount = sizeof( s_transmitters ) / sizeof( s_transmitters[0] );

const Radio::Band s_bands[Radio::BandCount] = { { 49, 5900, 6200, true },   { 41, 7200, 7450, true },    { 31, 9400, 9900, true },
                                                { 25, 11600, 12100, false }, { 19, 15100, 15800, false }, { 16, 17480, 17900, false } };

}  // namespace

bool Radio::isNight( int64_t now, const Astronomy::Observer &observer )
{
    return Astronomy::sunPosition( now, observer ).altitude < s_night;
}

bool Radio::nextChange( int64_t now, const Astronomy::Observer &observer, int64_t &time )
{
    const bool night = isNight( now, observer );
    const int step = 600;
    int64_t before = now;
    for ( int64_t at = now + step; at <= now + 86400; at += step ) {
        if ( isNight( at, observer ) == night ) {
            before = at;
            continue;
        }
        int64_t after = at;
        while ( after - before > 30 ) {
            const int64_t middle = ( before + after ) / 2;
            if ( isNight( middle, observer ) == night ) {
                before = middle;
            } else {
                after = middle;
            }
        }
        time = after;
        return true;
    }
    return false;
}

int Radio::longWave( int64_t now, const Astronomy::Observer &observer, Heard *heard, int most )
{
    const bool night = isNight( now, observer );
    const double a = Angles::toRadians( observer.latitude );
    int count = 0;
    for ( int i = 0; i < s_transmitterCount; ++i ) {
        const Transmitter &t = s_transmitters[i];
        const double b = Angles::toRadians( t.place.latitude );
        const double d = Angles::toRadians( t.place.longitude - observer.longitude );
        const double cosine = std::sin( a ) * std::sin( b ) + std::cos( a ) * std::cos( b ) * std::cos( d );
        const int km = static_cast<int>( std::lround( 6371 * std::acos( std::fmax( -1.0, std::fmin( 1.0, cosine ) ) ) ) );
        if ( km > FarthestKm ) {
            continue;
        }
        const double way = Angles::toDegrees( std::atan2( std::sin( d ) * std::cos( b ), std::cos( a ) * std::sin( b ) - std::sin( a ) * std::cos( b ) * std::cos( d ) ) );
        const Heard found = { t.khz, t.country, km, static_cast<int>( std::lround( way / 45 ) ) & 7, km <= GroundKm || ( night && isNight( now, t.place ) ) };
        int place = count < most ? count++ : most;
        while ( place > 0 && heard[place - 1].km > km ) {
            if ( place < most ) {
                heard[place] = heard[place - 1];
            }
            --place;
        }
        if ( place < most ) {
            heard[place] = found;
        }
    }
    return count;
}

const Radio::Band &Radio::band( int index )
{
    return s_bands[index];
}
