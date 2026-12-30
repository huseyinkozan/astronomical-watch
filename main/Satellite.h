#pragma once

#include <cstdint>

#include "Astronomy.h"

// A satellite in a low orbit by the SGP4 model, for the space station (docs/internet.md). The published elements are made for
// this model and no other. After D. Vallado and others, "Revisiting Spacetrack Report #3", AIAA 2006-6753, without the parts for
// deep space (a period of 225 min and more) and for a perigee below 220 km. Plain C++ for the host tests.
class Satellite
{
public:
    // Kept in RTC memory and in NVS (WeatherStore) as it is. Angles in degrees.
    struct Elements
    {
        int64_t takenAt;  // Unix time of the update that brought them, 0: none
        int64_t epochMs;  // Unix time
        double inclination;
        double node;      // right ascension of the ascending node
        double eccentricity;
        double perigee;   // argument of it
        double anomaly;   // mean
        double motion;    // mean, turns a day
        double drag;      // B*
    };

    // False for an orbit the model here is not made for.
    bool set( const Elements &elements );

    // The place from the Earth's centre in km (true equator, mean equinox); false when the model fails.
    bool position( int64_t time, float place[3] ) const;

    // The point of the Earth below it, in degrees, the longitude from -180 to 180; false when the model fails.
    bool below( int64_t time, float &latitude, float &longitude ) const;

    struct Direction
    {
        float x;
        float y;
        float z;
    };
    // Towards the Sun; good for some minutes around `time`.
    static Direction towardsSun( int64_t time );

    struct View
    {
        float altitude;     // degrees, without refraction
        float azimuth;
        float sunAltitude;
        bool sunlit;        // the satellite, outside the Earth's shadow
    };
    // Seen by `observer`; below the horizon when the model fails.
    View seenFrom( const Astronomy::Observer &observer, int64_t time, const Direction &sun ) const;

private:
    int64_t m_epochMs = 0;
    // Names as in the report.
    double m_inclination = 0, m_node = 0, m_e = 0, m_perigee = 0, m_anomaly = 0, m_n = 0, m_drag = 0;
    double m_axis = 0, m_con41 = 0, m_x1mth2 = 0, m_x7thm1 = 0, m_eta = 0, m_cc1 = 0, m_cc4 = 0, m_cc5 = 0;
    double m_mdot = 0, m_argpdot = 0, m_nodedot = 0, m_nodecf = 0, m_omgcof = 0, m_xmcof = 0;
    double m_d2 = 0, m_d3 = 0, m_d4 = 0, m_t2cof = 0, m_t3cof = 0, m_t4cof = 0, m_t5cof = 0;
    double m_xlcof = 0, m_aycof = 0, m_delmo = 0, m_sinmao = 0;
};
