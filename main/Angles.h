#pragma once

#include <cmath>

// The angle arithmetic every sky computation needs. Plain C++ for the host tests.
class Angles
{
public:
    static constexpr double Pi = 3.14159265358979323846;

    static double toRadians( double degrees )
    {
        return degrees * Pi / 180.0;
    }

    static double toDegrees( double radians )
    {
        return radians * 180.0 / Pi;
    }

    // 0 to 360 degrees.
    static double normalised( double degrees )
    {
        const double value = std::fmod( degrees, 360.0 );
        return value < 0 ? value + 360.0 : value;
    }

    // -180 to 180 degrees.
    static double signedAngle( double degrees )
    {
        const double value = normalised( degrees );
        return value > 180.0 ? value - 360.0 : value;
    }
};
