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
    bool flashesKnown;                      // a satellite sees the place and has answered
    uint8_t flashes[Size * Size];           // 1: it flashed in the last half hour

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
        bool covered;   // the place is seen
        bool any;
        int km;         // 0 to 2: at the place
        int direction;  // of the eight winds, 0: north, clockwise
    };
    Nearest nearest( int frame, double placeLatitude, double placeLongitude ) const;

    // The lightning nearest to a place; the satellite is some km off, so `km` is not exact. `covered`: as flashesKnown.
    Nearest nearestFlash( double placeLatitude, double placeLongitude ) const;

    // Where to draw the lightning: the middle of the flashes in each square of FlashSquare km.
    static const int FlashSquare = 20;
    static const int MostStrikes = ( Size / FlashSquare + 1 ) * ( Size / FlashSquare + 1 );
    struct Strike
    {
        int16_t x;
        int16_t y;
    };
    int strikes( Strike *strikes ) const;  // room for MostStrikes; how many

    // An invented picture with a front that moves, for the fixed scene.
    void makeScene( int64_t now );
};
