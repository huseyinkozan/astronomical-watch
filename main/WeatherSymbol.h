#pragma once

#include "Weather.h"

// The weather's drawings (sun, moon, cloud, rain ...) as discs, boxes and lines, so that the active
// pages (WeatherPages, FacePage) and the always-on face draw the same ones. Plain C++.
class WeatherSymbol
{
public:
    enum Shape
    {
        Disc,  // centre (x0, y0), radius `size`
        Box,   // from (x0, y0) to (x1, y1)
        Line   // `size` wide
    };

    enum Colour
    {
        Sun,
        Moon,
        LightCloud,
        DarkCloud,
        Water,
        Ice,
        Bolt,
        Background  // black: the moon's dark side, the gap between a body and a cloud
    };

    struct Part
    {
        Shape shape;
        Colour colour;
        float x0;
        float y0;
        float x1;
        float y1;
        float size;
    };

    static const int MaxParts = 20;

    // The faces' corner icon: the symbol's size and height, and the temperature's, around the corner's place.
    static const int CornerSize = 44;
    static const int CornerSymbolY = -10;
    static const int CornerTextY = 20;

    // The parts of the symbol in a box `size` wide around (0, 0), in drawing order; returns how many.
    static int parts( Weather::Kind kind, bool night, float size, Part parts[MaxParts] );
};
