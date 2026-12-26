#pragma once

#include <cstdint>

// The Earth in the middle of the Sun's day (TimeFaces): seen from above the north pole, down to 60 S,
// with one meridian upwards, and lit by the Sun. The Earth turns counter-clockwise there, so with the
// wearer's meridian held still the Sun goes round it clockwise, above it at solar noon. Plain C++ for
// the host tests.
class Earth
{
public:
    static const int MaxRadius = 110;
    static const int SouthEdge = -60;  // the latitude at the edge

    enum Surface
    {
        Space,
        DaySea,
        DayLand,
        NightSea,
        NightLand
    };

    // `longitude`: the meridian that points up, degrees east. `sunTurn`: the Sun's direction, clockwise
    // from the top, in turns; `declination` in degrees.
    void set( int radius, float longitude, float sunTurn, float declination );

    // The pixel (dx, dy) from the pole, dy downwards.
    Surface at( int dx, int dy ) const;

    // How far from the pole a latitude lies.
    static float distance( float radius, float latitude ) { return radius * ( 90 - latitude ) / ( 90 - SouthEdge ); }

private:
    int m_radius = 1;
    // The map is turned and scaled by this much.
    float m_sin = 0;
    float m_cos = 1;
    // The Sun's direction on the picture; the sine of its height at `r` from the pole, less the horizon's:
    // m_axis[r] + m_equator[r] * the cosine of the hour angle.
    float m_sunX = 0;
    float m_sunY = 0;
    float m_axis[MaxRadius + 1] = {};
    float m_equator[MaxRadius + 1] = {};
};
