#pragma once

// Where the planets' names go on the sky drawing (PlanetPages): inside the circle, on the
// planet's side of the horizon, each joined to its planet by a short line, clear of the other
// names, lines and bodies as far as the sky allows. Plain geometry, for the host tests.
class SkyNames
{
public:
    static const int MaxBodies = 9;

    struct Body
    {
        float x;
        float y;
        int radius;
        bool up;
        int nameWidth;  // 0: a body without a name, only kept clear
    };

    struct Name
    {
        // The text's box: its left edge and its middle.
        float left;
        float middle;
        // The line's end beside the text; it starts at the body.
        float lineX;
        float lineY;
    };

    struct Circle
    {
        float x;
        float y;
        float radius;
        int textHeight;
    };

    // `names` gets one place per body, those without a name untouched.
    static void place( const Body *bodies, int count, const Circle &circle, Name *names );
};
