// Host test of main/FaceFit.cpp. Build and run: sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>

#include "FaceFit.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, bool condition )
{
    ++s_checks;
    if ( !condition ) {
        printf( "FAIL %s\n", name );
        ++s_failures;
    }
}

int main()
{
    // The outline: 410 x 502 with quarter circles of 120 px in the corners.
    check( "outline: centre", std::fabs( FaceFit::outlineDistance( 205, 251 ) - 205 ) < 0.01f );
    check( "outline: on the left edge", std::fabs( FaceFit::outlineDistance( 0, 251 ) ) < 0.01f );
    check( "outline: outside the rounded corner", FaceFit::outlineDistance( 5, 5 ) < 0 );
    check( "outline: inside the rounded corner", FaceFit::outlineDistance( 60, 60 ) > 0 );

    // An empty page: only the outline, 205 - 16 at the sides.
    const FaceConfig::Page empty = {};
    const float free = FaceFit::freeRadius( empty, 205, 251 );
    check( "free: empty page", std::fabs( free - 189 ) < 0.5f );

    // Four corner items: smaller, and each item cleared by the margin.
    FaceConfig::Page corners = {};
    for ( int i = 0; i < 4; ++i ) {
        corners.items[FaceConfig::TopLeft + i] = FaceConfig::MoonIcon;
    }
    // At the centre the corners are farther than the sides; nearer the top they count.
    check( "free: corners far from the centre", std::fabs( FaceFit::freeRadius( corners, 205, 251 ) - free ) < 0.01f );
    const float withCorners = FaceFit::freeRadius( corners, 205, 200 );
    check( "free: corners in use make it smaller", withCorners < FaceFit::freeRadius( empty, 205, 200 ) );
    for ( int i = 0; i < 4; ++i ) {
        const float d = std::hypot( FaceConfig::CornerX[i] - 205.0f, FaceConfig::CornerY[i] - 200.0f );
        check( "free: corner item cleared", d - withCorners >= FaceFit::CornerRadius + FaceFit::Margin - 0.01f );
    }

    // The cycle icon is larger than the others.
    FaceConfig::Page cycle = corners;
    cycle.items[FaceConfig::TopLeft] = FaceConfig::CycleIcon;
    check( "free: the cycle icon takes more room", FaceFit::freeRadius( cycle, 205, 200 ) < withCorners );

    // A text in use: the circle keeps the margin from its box.
    FaceConfig::Page top = {};
    top.items[FaceConfig::TopEdge] = FaceConfig::TimeText;
    const float belowText = FaceFit::freeRadius( top, 205, 120 );
    const float textBottom = FaceConfig::TextY[FaceConfig::TopEdge] + FaceFit::TextHalfHeight;
    check( "free: edge text cleared", std::fabs( ( 120 - belowText ) - ( textBottom + FaceFit::Margin ) ) < 0.01f );

    printf( "Face fit: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
