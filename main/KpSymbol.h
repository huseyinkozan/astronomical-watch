#pragma once

// The field lines beside the Kp number of the corner icon and around the Suns of the faces: arcs left and right of a middle, for
// the active and the always-on face alike. Plain C++ for the host tests.
class KpSymbol
{
public:
    static const int ArcCount = 4;  // two on each side
    static const int PointCount = 6;
    static const int CornerRadius = 27;  // room around the icon's middle

    // The points of the arc `index` around (0, 0): ellipses `rx` by `ry`, the outer ones `stepX` and `stepY` larger.
    static void arc( int index, float rx, float ry, float stepX, float stepY, float *x, float *y );
    // Those of the corner icon.
    static void cornerArc( int index, float *x, float *y );
};
