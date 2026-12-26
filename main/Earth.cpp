#include "Earth.h"

#include <cmath>

#include "EarthMap.h"

static const float s_radians = static_cast<float>( M_PI ) / 180;
// Sunrise and sunset: the Sun's upper limb on the horizon, with refraction (-0.833 degrees).
static const float s_horizon = -0.01454f;

void Earth::set( int radius, float longitude, float sunTurn, float declination )
{
    m_radius = radius < 1 ? 1 : ( radius > MaxRadius ? MaxRadius : radius );
    const float scale = static_cast<float>( EARTH_MAP_SIZE ) / static_cast<float>( 2 * m_radius + 1 );
    m_sin = scale * sinf( -longitude * s_radians );
    m_cos = scale * cosf( -longitude * s_radians );
    m_sunX = sinf( sunTurn * 360 * s_radians );
    m_sunY = -cosf( sunTurn * 360 * s_radians );
    for ( int r = 0; r <= m_radius; ++r ) {
        const float latitude = ( 90 - static_cast<float>( r * ( 90 - SouthEdge ) ) / m_radius ) * s_radians;
        m_axis[r] = sinf( latitude ) * sinf( declination * s_radians ) - s_horizon;
        m_equator[r] = cosf( latitude ) * cosf( declination * s_radians );
    }
}

// Runs for every pixel of the picture: one square root, no division and no call.
Earth::Surface Earth::at( int dx, int dy ) const
{
    const int square = dx * dx + dy * dy;
    if ( square > m_radius * m_radius ) {
        return Space;
    }
    const float r = sqrtf( static_cast<float>( square ) );
    const int ring = static_cast<int>( r + 0.5f );
    // The Sun's height over the horizon, times r (the cosine of the hour angle is the product over r).
    const bool day = square == 0 ? m_axis[0] > 0 : m_axis[ring] * r + m_equator[ring] * ( dx * m_sunX + dy * m_sunY ) > 0;
    // Never below 0, so the cut to an integer rounds down.
    const float half = EARTH_MAP_SIZE / 2;
    const int column = static_cast<int>( half + dx * m_cos - dy * m_sin );
    const int row = static_cast<int>( half + dx * m_sin + dy * m_cos );
    bool land = false;
    if ( column >= 0 && column < EARTH_MAP_SIZE && row >= 0 && row < EARTH_MAP_SIZE ) {
        const int bit = row * EARTH_MAP_SIZE + column;
        land = ( earthMap[bit / 8] & ( 0x80 >> ( bit % 8 ) ) ) != 0;
    }
    return day ? ( land ? DayLand : DaySea ) : ( land ? NightLand : NightSea );
}
