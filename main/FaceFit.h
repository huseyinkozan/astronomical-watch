#pragma once

#include "FaceConfig.h"

// The free space of a face page (docs/superpowers/specs/2026-12-25-face-fit-design.md): how large
// a circle or a box around a point may be without touching the panel's visible outline, the
// corner items or the texts in use. Plain C++ for the host tests.
class FaceFit
{
public:
    // From a corner item or a text in use.
    static const int Margin = 8;
    // From the outline: the margin plus the always-on face's burn-in shift (AlwaysOn's s_shift),
    // as the outline does not move with the face.
    static const int OutlineMargin = 16;
    // A corner item: the 42 px icon rings or three letters of the 26 px font; the cycle icon is
    // drawn in a 64 px box.
    static const int CornerRadius = 27;
    static const int CycleRadius = 32;
    // Half the 26 px font's height, around a text slot's centre line.
    static const int TextHalfHeight = 13;

    // The distance of (x, y) from the visible outline, positive inside: the 410 x 502 panel with
    // quarter circles of 120 px radius in its corners.
    static float outlineDistance( float x, float y );

    // The largest radius of a circle around (cx, cy) that keeps the margins (0 when none fits).
    static float freeRadius( const FaceConfig::Page &page, float cx, float cy );

    // Whether a box of 2 halfWidth x 2 halfHeight around (cx, cy) keeps the margins.
    static bool boxFits( const FaceConfig::Page &page, float cx, float cy, float halfWidth, float halfHeight );
};
