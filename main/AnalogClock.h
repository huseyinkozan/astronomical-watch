#pragma once

#include <cstdint>

#include "FaceConfig.h"

// The marks and hands of the analog clock styles (FaceConfig::AnalogStyle;
// docs/superpowers/specs/2026-11-18-face-templates-design.md and its mock-up's geometry) as line
// segments, for the active face (LVGL lines) and the always-on face (its line shapes). Plain C++
// for the host tests.
class AnalogClock
{
public:
    enum Role
    {
        MajorMark,
        MinorMark,
        HourHand,
        MinuteHand,
        SecondHand,
        OneHand  // the hour hand of the One hand style, read on the fine scale
    };

    // From (x0, y0) to (x1, y1), the clock's centre at (0, 0), y downwards; `width` in pixels.
    struct Segment
    {
        float x0;
        float y0;
        float x1;
        float y1;
        float width;
        Role role;
    };

    // Sixty marks, three hands.
    static const int MaxSegments = 64;

    // The segments of `style` with `radius` at the time given, marks first; the seconds hand only
    // when `secondsHand` (the active face). Returns how many, at most `capacity`; 0 for an
    // unknown style.
    static int segments( int style, float radius, int hour, int minute, int second, bool secondsHand, Segment *out,
                         int capacity );

    // One part of the composed dial (docs/superpowers/specs/2026-12-26-analog-dial-design.md), its
    // places around the clock's centre, y downwards, in pixels.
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
        bool framed;         // Numeral: the small size, in a circle or a diamond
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
