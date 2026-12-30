#pragma once

#include <cstdint>

// The rain radar around the place (docs/internet.md): the newest picture, and those of the last hour when they were asked
// for. One cell is a kilometre and a pixel. Large (0.8 MB): only in the PSRAM. Plain C++ for the host tests.
struct Radar
{
    static const int Radius = 150;  // km
    static const int Size = 2 * Radius + 1;
    static const int FrameCount = 7;  // ten minutes apart
    static const int64_t FreshSeconds = 300;

    enum Cell : uint8_t
    {
        Dry,
        Weak,  // may not reach the ground
        Light,
        Moderate,
        Heavy,
        NoRadar,
        Coast,
        Border
    };

    int16_t latitude;  // of the middle, tenths of a degree
    int16_t longitude;
    int64_t askedAt;
    int count;  // of frames, the newest last
    int64_t times[FrameCount];
    uint8_t rain[FrameCount][Size * Size];  // Dry to Heavy
    uint8_t cover[Size * Size];             // Dry or NoRadar
    uint8_t lines[Size * Size];             // Dry, Coast or Border

    // Fills `lines` for the middle.
    void drawLines();

    // No radar sees (x, y). The seams between two radars, a cell wide, count as seen.
    bool isUnseen( int x, int y ) const;

    // What the picture shows at (x, y), 0 to Size - 1.
    Cell cellAt( int frame, int x, int y ) const;

    // Where a place lies on the picture.
    void positionOf( double placeLatitude, double placeLongitude, float &x, float &y ) const;

    // The rain (from Light on) nearest to a place.
    struct Nearest
    {
        bool covered;   // a radar sees the place
        bool any;
        int km;         // 0 to 2: at the place
        int direction;  // of the eight winds, 0: north, clockwise
    };
    Nearest nearest( int frame, double placeLatitude, double placeLongitude ) const;

    // An invented picture with a front that moves, for the fixed scene.
    void makeScene( int64_t now );
};
