#pragma once

#include <cstdint>

// A raised wrist and a look at the watch, from the accelerometer alone
// (docs/superpowers/specs/2026-11-23-raise-wake-design.md, "Raise to wake"; tested on recorded
// movements, tests/RaiseDetectTest.cpp). The look axis is gravity in the sensor's axes while the
// wearer looks: 30 degrees from screen-up (z = -1 g) toward +x, the top edge, on either wrist (the
// watch is read upright on both; only y, along the forearm, changes its sign). A look: inside
// the sensitivity's cone around it and still for its hold time, after being outside 45 degrees
// within the 1.5 s before (a raise, not a watch resting at the angle). Plain C++, no heap.
class RaiseDetect
{
public:
    struct Params
    {
        int womMg;          // the QMI8658's wake-on-motion threshold
        int coneDeg;        // the look cone's half angle
        int holdMs;         // still in the cone this long
        int firstBackoffS;  // the first back-off after a window without a look
    };

    // 1 low, 2 medium, 3 high (Settings::RaiseWake); anything else: medium.
    static Params params( int sensitivity );

    // The time the motion wake stays off after `failures` windows in a row without a look: the
    // sensitivity's first back-off, doubled after each further one, at most 60 s (0: none).
    static int backoffSeconds( int failures, int sensitivity );
    // A minute without any motion wake ends the back-off (a watch that stopped moving answers the
    // next look at once).
    static bool backoffResets( int64_t lastWakeS, int64_t nowS );

    // `turned`: the watch is worn the other way round (Settings::Mirror 3), the sensor's x and y
    // point the other way. A new window starts.
    void reset( int sensitivity, bool turned );

    // The watch moved until `ms`, as a motion wake tells: the raise may end before the detector's
    // first sample (the ESP32 takes about 0.35 s to start).
    void movedAt( int64_t ms );

    // One sample (mg, the sensor's axes) at `ms`; true once when a look is found.
    bool add( int64_t ms, const int16_t mg[3] );

    // The last sample is inside the cone (the test part's ring turns green).
    bool inside() const;

    // The last sample's attitude around the look axis, in tenths of a degree: x toward the
    // wearer's face, y along the forearm (the test part's dot).
    void dial( int &x, int &y ) const;

    // Since reset(), for the debug log of the motion windows (RaiseWake): the smallest angle to
    // the look axis in degrees, the longest time still in the cone, and whether the hold time was
    // reached too long after the last movement (a raise before the window, or none).
    int minAngle() const;
    int longestStillMs() const;
    bool heldLate() const;

private:
    Params m_params = {};
    bool m_turned = false;
    int64_t m_lastOutsideMs = -100000;
    int64_t m_stillSinceMs = -1;
    bool m_inside = false;
    bool m_found = false;
    bool m_hasPrevious = false;
    int16_t m_previous[3] = {};
    float m_last[3] = { 0, 0, -1000 };
    int m_minAngle = 180;
    int m_longestStillMs = 0;
    bool m_heldLate = false;
};
