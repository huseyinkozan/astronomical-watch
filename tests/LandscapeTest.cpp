// Host test of the face's geometry on the turned screen (CONFIG_WATCH_LANDSCAPE). Build and run:
// sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>

#include "FaceFit.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, bool condition, int page, float value )
{
    ++s_checks;
    if ( !condition ) {
        printf( "FAIL %s (%d: %.1f)\n", name, page, value );
        ++s_failures;
    }
}

int main()
{
    check( "the screen is turned", Screen::Width == 502 && Screen::Height == 410, 0, 0 );
    // Every use of the four text slots: the dial and the Sun's orbit stay between the texts.
    for ( int slots = 0; slots < 16; ++slots ) {
        FaceConfig::Page page = {};
        page.clock = FaceConfig::AnalogClock;
        for ( int slot = 0; slot < FaceConfig::TextSlotCount; ++slot ) {
            page.items[slot] = ( slots >> slot & 1 ) != 0 ? FaceConfig::TimeText : FaceConfig::NoText;
        }
        const float free = FaceFit::freeRadius( page, FaceConfig::CentreX, FaceConfig::ClockY );
        page.layout = FaceConfig::Large;
        const FaceConfig::ClockPlace large = FaceConfig::clockPlace( page );
        check( "the dial is centred", large.centreY == 205, slots, large.centreY );
        check( "the dial fits", large.analogRadius <= free + 0.01f, slots, large.analogRadius - free );
        page.layout = FaceConfig::FullArcs;
        const FaceConfig::ClockPlace full = FaceConfig::clockPlace( page );
        check( "the orbits fit", 150 * full.arcScale + 9 <= free + 0.5f, slots, 150 * full.arcScale + 9 - free );
    }
    FaceConfig::Pages pages = {};
    FaceConfig::defaults( pages );
    check( "the turned default pages are read", pages.count == 38, 0, pages.count );
    for ( int i = 0; i < pages.count; ++i ) {
        const FaceConfig::Page &page = pages.pages[i];
        check( "no inner texts", FaceConfig::wide( page ), i, 0 );
    }
    printf( "Landscape: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
