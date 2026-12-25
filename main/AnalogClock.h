#pragma once

#include <cstdint>

#include "FaceConfig.h"

// The analog dial of a face page (docs/superpowers/specs/2026-12-26-analog-dial-design.md): its ring, marks,
// numerals and hands as parts, for the active face (LVGL) and the always-on face (its shapes and
// sprites). Plain C++ for the host tests.
class AnalogClock
{
public:
    // One part of the dial, its places around the clock's centre, y downwards, in pixels.
    enum Kind : uint8_t
    {
        Line,
        Disc,
        Circle,
        Polygon,  // convex
        Numeral,
        Sign,   // a zodiac sign
        Figure  // a constellation
    };
    static const int MaxPoints = 24;

    struct Part
    {
        Kind kind;
        uint8_t colour;      // FaceConfig::ColourPart
        uint8_t width;       // Line, Circle; Polygon: of the outline, 0 filled
        uint8_t value;       // Numeral: the hour, 1 to 12; Sign, Figure: 0 Aries to 11 Pisces
        bool round;          // Line: round ends
        bool small;          // Numeral: the small size, in a frame or Roman on a small dial
        int16_t x0;          // Line: the start; others but Polygon: the centre
        int16_t y0;
        int16_t x1;          // Line: the end
        int16_t y1;
        int16_t radius;      // Disc, Circle; Figure: half its box
        int16_t pointCount;  // Polygon
        int16_t points[MaxPoints][2];
    };

    typedef void ( *DrawPart )( void *context, const Part &part );

    // Hands the dial of `page` to `drawPart` part by part, from the back: ring, marks, numerals,
    // then with a valid time the hands and the centre. No list, which would cost RAM on both faces.
    static void draw( const FaceConfig::Page &page, int radius, bool timeValid, int hour, int minute, int second, bool secondsHand,
                      DrawPart drawPart, void *context );

    // Where row `y` crosses the convex polygon of `count` points, from `left` to `right`; false when
    // it does not.
    static bool polygonRow( const int16_t ( *points )[2], int count, float y, float &left, float &right );
};
