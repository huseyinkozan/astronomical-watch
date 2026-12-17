#include "RaiseDetect.h"

#include <cmath>
#include <cstdlib>

// The prototype's values (research/raise-to-wake-survey.md, the owner's left wrist; the
// right one gave the same axis).
static const float s_lookTiltDeg = 30.0f;
static const float s_outerDeg = 45.0f;
static const int64_t s_armMs = 1500;
static const int s_stillStepMg = 120;  // the largest change between two samples while still
static const int s_stillNormMg = 250;  // |a| within 1 g +- this while still
static const float s_degree = 3.14159265f / 180.0f;

RaiseDetect::Params RaiseDetect::params( int sensitivity )
{
    // The spec's table; medium checked on recordings of both wrists.
    static const Params s_params[3] = { { 48, 20, 300 }, { 32, 25, 200 }, { 24, 30, 150 } };
    return s_params[sensitivity >= 1 && sensitivity <= 3 ? sensitivity - 1 : 1];
}

// Degrees between gravity (mg, x and y already turned) and the look axis.
static float angleToLookAxis( float x, float y, float z )
{
    const float norm = std::sqrt( x * x + y * y + z * z );
    const float axisX = std::sin( s_lookTiltDeg * s_degree );
    const float axisZ = -std::cos( s_lookTiltDeg * s_degree );
    float cosine = norm > 0 ? ( x * axisX + z * axisZ ) / norm : 0;
    cosine = cosine > 1 ? 1 : ( cosine < -1 ? -1 : cosine );
    return std::acos( cosine ) / s_degree;
}

int RaiseDetect::lookAngle( const int16_t mg[3], bool turned )
{
    const float x = turned ? -mg[0] : mg[0];
    const float y = turned ? -mg[1] : mg[1];
    return static_cast<int>( std::lround( angleToLookAxis( x, y, mg[2] ) ) );
}

void RaiseDetect::reset( int sensitivity, bool turned )
{
    m_params = params( sensitivity );
    m_turned = turned;
    m_lastOutsideMs = -100000;
    m_stillSinceMs = -1;
    m_inside = false;
    m_found = false;
    m_hasPrevious = false;
    m_minAngle = 180;
    m_longestStillMs = 0;
    m_heldLate = false;
}

void RaiseDetect::movedAt( int64_t ms )
{
    m_lastOutsideMs = ms;
}

bool RaiseDetect::add( int64_t ms, const int16_t mg[3] )
{
    const float x = m_turned ? -mg[0] : mg[0];
    const float y = m_turned ? -mg[1] : mg[1];
    const float z = mg[2];
    m_last[0] = x;
    m_last[1] = y;
    m_last[2] = z;
    const float norm = std::sqrt( x * x + y * y + z * z );
    const float angle = angleToLookAxis( x, y, z );
    if ( angle > s_outerDeg ) {
        m_lastOutsideMs = ms;
    }
    const int wholeAngle = static_cast<int>( std::lround( angle ) );
    m_minAngle = wholeAngle < m_minAngle ? wholeAngle : m_minAngle;
    bool still = false;
    if ( m_hasPrevious ) {
        int step = 0;
        for ( int i = 0; i < 3; ++i ) {
            const int change = std::abs( mg[i] - m_previous[i] );
            step = change > step ? change : step;
        }
        still = step < s_stillStepMg && std::fabs( norm - 1000.0f ) < s_stillNormMg;
    }
    for ( int i = 0; i < 3; ++i ) {
        m_previous[i] = mg[i];
    }
    m_hasPrevious = true;

    m_inside = angle < m_params.coneDeg;
    bool found = false;
    if ( m_inside && still ) {
        m_stillSinceMs = m_stillSinceMs < 0 ? ms : m_stillSinceMs;
        const int stillMs = static_cast<int>( ms - m_stillSinceMs );
        m_longestStillMs = stillMs > m_longestStillMs ? stillMs : m_longestStillMs;
        const bool held = ms - m_stillSinceMs >= m_params.holdMs;
        if ( !m_found && held && m_stillSinceMs - m_lastOutsideMs <= s_armMs ) {
            m_found = true;
            found = true;
        }
        m_heldLate = m_heldLate || ( held && !m_found );
    } else {
        m_stillSinceMs = -1;
    }
    // Leaving the cone ends this look: the next raise may be found again.
    if ( !m_inside ) {
        m_found = false;
    }
    return found;
}

bool RaiseDetect::inside() const
{
    return m_inside;
}

void RaiseDetect::dial( int &x, int &y ) const
{
    // Gravity turned by the look tilt about y, so that the look axis points along -z.
    const float tilt = s_lookTiltDeg * s_degree;
    const float gx = m_last[0] * std::cos( tilt ) + m_last[2] * std::sin( tilt );
    const float gz = -m_last[0] * std::sin( tilt ) + m_last[2] * std::cos( tilt );
    x = static_cast<int>( std::lround( std::atan2( gx, -gz ) / s_degree * 10 ) );
    y = static_cast<int>( std::lround( std::atan2( m_last[1], -gz ) / s_degree * 10 ) );
}

int RaiseDetect::minAngle() const
{
    return m_minAngle;
}

int RaiseDetect::longestStillMs() const
{
    return m_longestStillMs;
}

bool RaiseDetect::heldLate() const
{
    return m_heldLate;
}
