#pragma once

#include <cstdint>

// The lightning that Europe's weather satellite MTG-I sees (docs/internet.md): the addresses of EUMETSAT's pictures, which cover the
// same square as RainViewer's; RadarPicture reads them.
class EumetView
{
public:
    // Five minutes each.
    static const int PictureCount = 3;

    // The satellite stands over (0, 0): Europe, Africa and the Middle East; near the edge of its view it reports flashes that are none.
    static bool sees( int latitude, int longitude );

    // The address of a picture (0: the newest that is surely there) around a place in tenths of a degree; the length, 0 when it does not fit.
    static int url( int back, int64_t now, int latitude, int longitude, char *url, int size );
};
