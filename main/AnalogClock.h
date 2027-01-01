#pragma once

#include <cstdint>

#include "FaceConfig.h"

// The analog dial of a face page (docs/superpowers/specs/2026-12-26-analog-dial-design.md): its ring, marks
// or numerals and hands as parts, for the active face (LVGL) and the always-on face (its shapes and
// sprites). TimeFaces makes its faces of the same parts. Plain C++ for the host tests.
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
        Figure,  // a constellation
        // The time faces' only (TimeFaces):
        Box,     // from (x0, y0) to (x1, y1), both in it
        Sector,  // a piece of a ring around (0, 0)
        Text,
        Animal,  // of the Japanese hours
        Globe,   // the Earth (Earth.h) around (0, 0)
        Petal,   // from (x0, y0) to (x1, y1): TimeFaces::petalLines
        Seeds    // of a sunflower around (0, 0), up to `radius`: TimeFaces::nextSeed
    };
    static const int MaxPoints = 24;

    // A dimmed area keeps its lit pixels bright and leaves others dark: this panel shimmers in large dim areas.
    enum Pattern : uint8_t
    {
        Solid,
        Sand,  // grains of 2 x 2 pixels, four in nine lit
        Tiles  // every second pixel of every second row, one in four lit
    };

    enum TextSize : uint8_t
    {
        SmallText,   // 18 px, digits and the colon
        NormalText,  // 26 px, any characters of the face's font
        LargeText,   // 36 px, digits and the colon
        WordText,    // 48 px, letters
        HugeText     // 110 px, 0 to 9, A to F and the colon
    };

    struct Part
    {
        Kind kind;
        uint8_t colour;      // FaceConfig::ColourPart or StationColour
        uint8_t width;       // Line, Circle; Polygon, Box, Sector: of the outline, 0 filled
        uint8_t value;       // Numeral: the hour, 1 to 12; Sign, Figure: 0 Aries to 11 Pisces; Animal: 0 Rabbit; Petal: TimeFaces::PetalInside
        bool round;          // Line: round ends
        uint8_t size;        // Numeral: 0 small, 1 normal, 2 large (22, 26, 36 px); Text: TextSize
        uint8_t fade;        // 0 the full colour to 255 black
        uint8_t pattern;     // Polygon, filled: Pattern; Sector, filled: Solid or Tiles
        int16_t x0;          // Line: the start; others but Polygon: the centre
        int16_t y0;
        int16_t x1;          // Line: the end
        int16_t y1;
        int16_t radius;      // Disc, Circle, Globe; Figure: half its box; Sector: the outer radius
        int16_t thickness;   // Sector: from the outer radius inwards; Globe: the longitude upwards, tenths of a degree
        int16_t from;        // Petal: how much of it is drawn, 0 to 250; Sector: degrees clockwise from 12 o'clock, 0 to 359; Globe: the Sun's direction so
        int16_t span;        // Sector: 1 to 360; Globe: the Sun's declination, tenths of a degree
        char text[12];       // Text: its characters by TextSize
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
