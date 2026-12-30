// Host test of main/Tray.cpp. Build and run: sh tests/run_host_tests.sh

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Tray.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, long long value, long long expected )
{
    ++s_checks;
    if ( value != expected ) {
        printf( "FAIL %s: %lld, expected %lld\n", name, value, expected );
        ++s_failures;
    }
}

static const int64_t s_now = 1798629060;

int main()
{
    Quakes quakes = {};
    quakes.takenAt = s_now - 600;
    quakes.add( { s_now - 7200, 4000, 3000, 35 } );
    SpaceWeather::Magnetic magnetic = {};
    magnetic.takenAt = s_now - 600;
    magnetic.firstStep = s_now - 86400 - 3600;
    magnetic.count = 16;
    for ( int i = 0; i < magnetic.count; ++i ) {
        magnetic.steps[i] = i == 7 || i == 8 ? 47 : 20;  // the storm began a step before the present one (8)
    }
    SpaceWeather::Sun sun = {};
    sun.takenAt = s_now - 600;
    sun.flareAt = s_now - 7000;
    sun.flareClass = 'M';
    Weather weather;
    weather.clear();
    weather.takenAt = s_now - 600;
    weather.firstHour = s_now / 3600 * 3600;
    weather.hourCount = Weather::HourCount;
    weather.hours[14].kind = Weather::Thunderstorm;
    Tray::Seen seen = {};
    Tray::Input input = { &quakes, &magnetic, &sun, &weather, &seen, 0, true, 0 };
    FaceConfig::Page page = {};
    Tray::Sign signs[Tray::MaxSigns] = {};

    // What each sign tells of.
    check( "quake", Tray::event( Tray::QuakeSign, input, s_now ), s_now - 7200 );
    check( "quake a day later", Tray::event( Tray::QuakeSign, input, s_now + 80000 ), 0 );
    check( "magnetic storm", Tray::event( Tray::SpaceSign, input, s_now ), s_now - 3600 - 10800 );
    check( "storm in 14 hours: later", Tray::event( Tray::StormSign, input, s_now ), 0 );
    weather.hours[9].heavy = true;
    check( "heavy rain in 9 hours", Tray::event( Tray::StormSign, input, s_now ), weather.firstHour + 9 * 3600 );
    weather.hours[4].wind = 70;
    check( "a gale in 4 hours", Tray::event( Tray::StormSign, input, s_now ), weather.firstHour + 4 * 3600 );
    check( "updates good", Tray::event( Tray::UpdateSign, input, s_now ), 0 );
    input.updateLateAt = s_now + 60;
    check( "updates not late yet", Tray::event( Tray::UpdateSign, input, s_now ), 0 );
    input.updateLateAt = s_now - 60;
    check( "updates late", Tray::event( Tray::UpdateSign, input, s_now ), s_now - 60 );

    // The list: at most four, the most important first.
    check( "count", Tray::list( input, page, s_now, signs ), 4 );
    check( "first", signs[0], Tray::QuakeSign );
    check( "last", signs[3], Tray::TimerSign );
    page.items[FaceConfig::TopLeft] = FaceConfig::KpIcon;
    page.items[FaceConfig::TopRight] = FaceConfig::TimeIcon;
    check( "two are corner icons", Tray::list( input, page, s_now, signs ), 3 );
    check( "after the quake", signs[1], Tray::StormSign );
    page.items[FaceConfig::BottomLeft] = FaceConfig::WifiIcon;
    check( "a third one", Tray::list( input, page, s_now, signs ), 2 );
    sun.flareClass = 'X';
    check( "a flare beside the Kp icon", Tray::list( input, page, s_now, signs ), 3 );
    page = {};

    // Looked at: gone until something new.
    check( "look at the quakes", Tray::look( Tray::QuakeSign, input, s_now ), true );
    check( "nothing new to look at", Tray::look( Tray::QuakeSign, input, s_now ), false );
    Tray::list( input, page, s_now, signs );
    check( "the quake's sign is gone", signs[0], Tray::SpaceSign );
    quakes.add( { s_now - 60, 4000, 3000, 31 } );
    Tray::list( input, page, s_now, signs );
    check( "a new quake", signs[0], Tray::QuakeSign );
    check( "look at the flare", Tray::look( Tray::SpaceSign, input, s_now ), true );
    check( "look at the storm", Tray::look( Tray::StormSign, input, s_now ), true );
    check( "look at the timer", Tray::look( Tray::TimerSign, input, s_now ), false );
    check( "left", Tray::list( input, page, s_now, signs ), 3 );
    check( "the timer stays", signs[1], Tray::TimerSign );
    check( "the same storm two hours on", Tray::list( input, page, s_now + 5 * 3600, signs ), 3 );
    input.forced = 1 << Tray::SpaceSign;
    check( "forced", Tray::list( input, page, s_now, signs ), 1 );
    const Tray::Input none = {};
    check( "no data", Tray::list( none, page, s_now, signs ), 0 );

    // The text between them.
    char text[32] = "21 Haz";
    int letters = 0;
    check( "four beside a short text", Tray::fit( text, sizeof( text ), 4, letters ), 4 );
    check( "letters", letters, 6 );
    snprintf( text, sizeof( text ), "19:19:33" );
    check( "two beside a long one", Tray::fit( text, sizeof( text ), 4, letters ), 2 );
    snprintf( text, sizeof( text ), "Güneş 18:13" );
    check( "one", Tray::fit( text, sizeof( text ), 1, letters ), 1 );
    check( "cut", strcmp( text, "Güneş ..." ), 0 );
    check( "cut letters", letters, 9 );
    snprintf( text, sizeof( text ), "Güneş 18:13" );
    check( "no sign", Tray::fit( text, sizeof( text ), 0, letters ), 0 );
    check( "not cut", letters, 11 );

    // Places: clear of the text, of each other and of the corner gauges (inner radius 108 around (120, 120)).
    for ( int count = 1; count <= 4; ++count ) {
        for ( letters = 0; letters <= ( count > 2 ? 6 : Tray::MostLetters ); ++letters ) {
            int xs[4];
            int ys[4];
            bool good = true;
            for ( int i = 0; i < count; ++i ) {
                Tray::place( i, count, letters, xs[i], ys[i] );
                const int away = abs( xs[i] - FaceConfig::CentreX );
                good = good && ( letters == 0 || away - 15 >= letters * 8 );
                for ( int k = 0; k < i; ++k ) {
                    good = good && abs( xs[i] - xs[k] ) >= 30;
                }
                // The sign's upper outer corner, 12 from its middle to the side and up.
                const int cornerX = 120 - ( FaceConfig::CentreX - away - 12 );
                const int cornerY = 120 - ( ys[i] - 11 );
                good = good && ( cornerX <= 0 || cornerX * cornerX + cornerY * cornerY < 108 * 108 );
            }
            check( "places", good, true );
        }
    }

    for ( int sign = 0; sign < Tray::SignCount; ++sign ) {
        int8_t x[Tray::MaxPoints];
        int8_t y[Tray::MaxPoints];
        check( "drawn", Tray::points( static_cast<Tray::Sign>( sign ), 0, x, y ) > 1, true );
        check( "ends", Tray::points( static_cast<Tray::Sign>( sign ), 9, x, y ), 0 );
    }

    printf( "Tray: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
