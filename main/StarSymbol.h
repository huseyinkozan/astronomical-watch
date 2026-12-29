#pragma once

// The star that tells how good the night is (Tonight), for the page, the active face (LVGL) and the always-on face:
// its outline and the rows of its filled part. Plain C++.
class StarSymbol
{
public:
    static const int PointCount = 10;
    static const int CornerRadius = 20;  // of the faces' corner icon

    // The outline's points around (0, 0), from the top tip on.
    static void points( float radius, float x[PointCount], float y[PointCount] );

    // The star's inside at height `y`: up to two stretches from[i] to to[i]; `half`: only its left half. Returns how many.
    static int row( float radius, float y, bool half, float from[2], float to[2] );
};
