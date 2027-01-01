// Host test of main/TimeFaces.cpp: the time faces as parts, and the time in their own count. Build and run:
// sh tests/run_host_tests.sh

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Astronomy.h"
#include "Dates.h"
#include "Earth.h"
#include "FaceFit.h"
#include "Language.h"
#include "SevenSegment.h"
#include "TimeFaces.h"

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

typedef std::vector<AnalogClock::Part> Parts;

static void collect( void *context, const AnalogClock::Part &part )
{
    static_cast<Parts *>( context )->push_back( part );
}

static FaceConfig::Page facePage( int clock )
{
    FaceConfig::Pages pages = {};
    FaceConfig::defaults( pages );
    pages.count = 1;
    FaceConfig::Page &page = pages.pages[0];
    memset( page.items, 0, sizeof( page.items ) );
    memset( page.parameters, 0, sizeof( page.parameters ) );
    page.clock = static_cast<uint8_t>( clock );
    FaceConfig::clamp( pages );
    return page;
}

static TimeFaces::Input inputAt( int hour, int minute, int second = 0, bool seconds = true )
{
    TimeFaces::Input input = {};
    input.timeValid = true;
    input.year = 2026;
    input.month = 6;
    input.day = 21;
    input.hour = hour;
    input.minute = minute;
    input.second = second;
    input.cometSecond = static_cast<float>( second );
    input.seconds = seconds;
    return input;
}

static const int s_radius = 189;

static Parts partsOf( int clock, const TimeFaces::Input &input, int radius = s_radius )
{
    Parts parts;
    TimeFaces::draw( facePage( clock ), radius, input, collect, &parts );
    return parts;
}

// The parts of `kind` in `colour` that are filled (`width` 0) or not.
static int countOf( const Parts &parts, int kind, int colour, bool filled )
{
    int found = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        found += parts[i].kind == kind && parts[i].colour == colour && ( parts[i].width == 0 ) == filled ? 1 : 0;
    }
    return found;
}

static const int s_toCome = FaceConfig::RingColour;
static const int s_passed = FaceConfig::MarkColour;
static const int s_now = FaceConfig::HourColour;
static const int s_amount = FaceConfig::MinuteColour;

// The boxes whose top is at `top`: passed, now, to come.
static void rowCounts( const Parts &parts, int top, int counts[3] )
{
    counts[0] = counts[1] = counts[2] = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( parts[i].kind == AnalogClock::Box && parts[i].y0 == top ) {
            ++counts[parts[i].colour == s_passed ? 0 : ( parts[i].colour == s_amount ? 1 : 2 )];
        }
    }
}

// The different tops of the boxes, from the top down.
static std::vector<int> rowTops( const Parts &parts )
{
    std::vector<int> tops;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( parts[i].kind == AnalogClock::Box && ( tops.empty() || tops.back() != parts[i].y0 ) ) {
            tops.push_back( parts[i].y0 );
        }
    }
    return tops;
}

static bool rowIs( const Parts &parts, int top, int passed, int all )
{
    int counts[3];
    rowCounts( parts, top, counts );
    return counts[0] == passed && counts[1] == 1 && counts[2] == all - passed - 1;
}

static void divisionTests()
{
    bool rows = true;
    bool labels = true;
    bool clear = true;
    for ( int minute = 0; minute < 1440; minute += 7 ) {
        const int second = minute % 60;
        const Parts parts = partsOf( FaceConfig::DivisionFace, inputAt( minute / 60, minute % 60, second ) );
        const std::vector<int> tops = rowTops( parts );
        rows = rows && tops.size() == 3 && rowIs( parts, tops[0], 7, 15 ) && rowIs( parts, tops[1], minute % 60, 60 ) &&
               rowIs( parts, tops[2], second, 60 );
        // Each number stands above its row's present box, or as near as the row's end allows; no line runs into it.
        int row = 0;
        for ( size_t i = 0; i < parts.size(); ++i ) {
            if ( parts[i].kind != AnalogClock::Text || parts[i].size != 2 ) {
                continue;
            }
            for ( size_t k = 0; k < parts.size(); ++k ) {
                const AnalogClock::Part &p = parts[k];
                if ( p.kind == AnalogClock::Box && p.y0 == tops[row] && p.colour == s_amount ) {
                    const int middle = ( p.x0 + p.x1 ) / 2;
                    labels = labels && ( abs( parts[i].x0 - middle ) <= 1 || abs( parts[i].x0 ) == 158 ) && parts[i].y0 < p.y0 - 14;
                }
                for ( int step = 0; p.kind == AnalogClock::Line && step <= 100; ++step ) {
                    const float x = p.x0 + ( p.x1 - p.x0 ) * step / 100.0f;
                    const float y = p.y0 + ( p.y1 - p.y0 ) * step / 100.0f;
                    clear = clear && !( std::fabs( x - parts[i].x0 ) < 22 && std::fabs( y - parts[i].y0 ) < 13 );
                }
            }
            ++row;
        }
        labels = labels && row == 3;
    }
    check( "division: the hour in the middle, 60 minutes, 60 seconds", rows );
    check( "division: each number above its box", labels );
    check( "division: the lines leave out the numbers", clear );
    check( "division: no seconds, no last row", rowTops( partsOf( FaceConfig::DivisionFace, inputAt( 19, 19, 0, false ) ) ).size() == 2 );
}

static void calendarTests()
{
    const int dates[5][4] = { { 2026, 2, 28, 28 }, { 2028, 2, 29, 29 }, { 2026, 1, 31, 31 }, { 2026, 6, 1, 30 }, { 2026, 12, 25, 31 } };
    bool rows = true;
    for ( int i = 0; i < 5; ++i ) {
        TimeFaces::Input input = inputAt( i * 5, 59, 59 );
        input.year = dates[i][0];
        input.month = dates[i][1];
        input.day = dates[i][2];
        const Parts parts = partsOf( FaceConfig::CalendarFace, input );
        const std::vector<int> tops = rowTops( parts );
        rows = rows && tops.size() == 6 && rowIs( parts, tops[0], 4, 9 ) && rowIs( parts, tops[1], input.month - 1, 12 ) &&
               rowIs( parts, tops[2], input.day - 1, dates[i][3] ) && rowIs( parts, tops[3], input.hour, 24 ) &&
               rowIs( parts, tops[4], 59, 60 ) && rowIs( parts, tops[5], 59, 60 );
    }
    check( "calendar: months, days of the month, hours, minutes, seconds", rows );
    check( "calendar: no seconds, no last row", rowTops( partsOf( FaceConfig::CalendarFace, inputAt( 19, 19, 0, false ) ) ).size() == 5 );
}

static float areaOf( const AnalogClock::Part &part )
{
    float sum = 0;
    for ( int i = 0; i < part.pointCount; ++i ) {
        const int16_t *a = part.points[i];
        const int16_t *b = part.points[( i + 1 ) % part.pointCount];
        sum += static_cast<float>( a[0] * b[1] - b[0] * a[1] );
    }
    return std::fabs( sum ) / 2;
}

static void sandTests()
{
    const int hours[5][3] = { { 0, 0, 12 }, { 12, 59, 12 }, { 19, 19, 7 }, { 1, 0, 1 }, { 23, 59, 11 } };
    for ( int i = 0; i < 5; ++i ) {
        const Parts parts = partsOf( FaceConfig::HourglassFace, inputAt( hours[i][0], hours[i][1] ) );
        const int passed = countOf( parts, AnalogClock::Disc, s_passed, true );
        check( "hourglass: a flame for each hour that has come",
               passed == hours[i][2] - 1 && countOf( parts, AnalogClock::Disc, s_now, true ) == 1 &&
                   countOf( parts, AnalogClock::Disc, s_amount, true ) == hours[i][2] && countOf( parts, AnalogClock::Disc, s_toCome, true ) == 12 - hours[i][2] );
    }

    // The hexagon's sand and the triangle's, in the same measure (whole pixels: up to 5 % in the small one).
    bool measured = true;
    float fullHexagon = 0;
    float fullTriangle = 0;
    for ( int minute = 0; minute < 60; ++minute ) {
        const Parts parts = partsOf( FaceConfig::SandStarFace, inputAt( 15, minute ) );
        float sand[2] = {};
        bool afterOutline = false;
        for ( size_t i = 0; i < parts.size(); ++i ) {
            if ( parts[i].kind != AnalogClock::Polygon ) {
                continue;
            }
            if ( parts[i].pattern == AnalogClock::Sand ) {
                sand[afterOutline ? 1 : 0] = areaOf( parts[i] );
            } else if ( parts[i].width == 2 ) {
                ( afterOutline ? fullHexagon : fullTriangle ) = areaOf( parts[i] );
                afterOutline = true;
            }
        }
        measured = measured && std::fabs( sand[0] / fullTriangle - minute / 60.0f ) < 0.05f &&
                   std::fabs( sand[1] / fullHexagon - ( 60 - minute ) / 60.0f ) < 0.02f;
    }
    check( "sand star: the sand's areas go with the minutes", measured );

    for ( int hour = 0; hour < 24; ++hour ) {
        const Parts parts = partsOf( FaceConfig::SandStarFace, inputAt( hour, 0 ) );
        check( "sand star: a filled triangle for each hour passed", countOf( parts, AnalogClock::Polygon, s_passed, true ) == hour &&
                                                                        countOf( parts, AnalogClock::Polygon, s_toCome, false ) == 23 - hour );
    }
    const Parts noon = partsOf( FaceConfig::SandStarFace, inputAt( 12, 0 ) );
    bool lower = true;
    for ( size_t i = 0; i < noon.size(); ++i ) {
        if ( noon[i].kind == AnalogClock::Polygon && ( noon[i].colour == s_passed || noon[i].colour == s_toCome ) ) {
            const int middle = noon[i].points[0][1] + noon[i].points[1][1] + noon[i].points[2][1];
            lower = lower && ( noon[i].colour == s_passed ) == ( middle > 0 );
        }
    }
    check( "sand star: the lower half full at noon", lower );
}

static std::vector<std::string> textsOf( const Parts &parts, int size )
{
    std::vector<std::string> texts;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( parts[i].kind == AnalogClock::Text && parts[i].size == size ) {
            texts.push_back( parts[i].text );
        }
    }
    return texts;
}

static void turningTests()
{
    bool angles = true;
    bool torches = true;
    bool steps = true;
    for ( int minute = 0; minute < 1440; minute += 11 ) {
        const int hour = minute / 60;
        Parts parts = partsOf( FaceConfig::SpiralFace, inputAt( hour, minute % 60, 30 ) );
        int present = 0;
        for ( size_t i = 0; i < parts.size(); ++i ) {
            if ( parts[i].kind == AnalogClock::Sector && parts[i].colour == s_amount && parts[i].width == 2 ) {
                ++present;
                angles = angles && abs( parts[i].from + parts[i].span / 2 - ( hour % 12 ) * 30 - 15 ) <= 1;
            }
        }
        angles = angles && present == 1;
        parts = partsOf( FaceConfig::TowerFace, inputAt( hour, minute % 60, 30, false ) );
        steps = steps && countOf( parts, AnalogClock::Polygon, s_passed, true ) == hour % 12 &&
                countOf( parts, AnalogClock::Sector, s_amount, true ) == 1 && countOf( parts, AnalogClock::Sector, s_toCome, false ) == 11 - hour % 12;
        torches = torches && countOf( parts, AnalogClock::Line, s_amount, false ) == 2 * ( minute % 60 + 1 ) &&
                  countOf( parts, AnalogClock::Disc, s_toCome, true ) == 59 - minute % 60;
    }
    check( "spiral: the hour stands where a clock has it", angles );
    check( "tower: a step for each hour", steps );
    check( "tower: a torch for each minute that has come", torches );

    const int days[4][6] = {
        // month, day, hour, left and right of midnight, year
        { 6, 21, 19, 21, 22, 2026 }, { 6, 21, 11, 20, 21, 2026 }, { 2, 28, 12, 28, 1, 2026 }, { 3, 1, 0, 29, 1, 2028 } };
    for ( int i = 0; i < 4; ++i ) {
        TimeFaces::Input input = inputAt( days[i][2], 5 );
        input.month = days[i][0];
        input.day = days[i][1];
        input.year = days[i][5];
        const std::vector<std::string> texts = textsOf( partsOf( FaceConfig::SpiralFace, input ), 1 );
        check( "spiral: the days beside midnight", texts.size() == 2 && atoi( texts[0].c_str() ) == days[i][3] && atoi( texts[1].c_str() ) == days[i][4] );
    }

    // The comet: its head at the second, all of it and the last second's in the box redrawn.
    const int faces[2] = { FaceConfig::SpiralFace, FaceConfig::TowerFace };
    bool head = true;
    bool covered = true;
    for ( int f = 0; f < 2; ++f ) {
        for ( int second = 0; second < 60; ++second ) {
            int box[4] = {};
            covered = covered && TimeFaces::cometBox( facePage( faces[f] ), s_radius, static_cast<float>( second ), box );
            for ( int before = 0; before < 2; ++before ) {
                const Parts parts = partsOf( faces[f], inputAt( 10, 10, ( second + 60 - before ) % 60 ) );
                AnalogClock::Part last = {};
                for ( size_t i = 0; i < parts.size(); ++i ) {
                    const AnalogClock::Part &p = parts[i];
                    if ( p.colour == FaceConfig::SecondColour ) {
                        last = p;
                        covered = covered && p.x0 - p.radius >= box[0] && p.y0 - p.radius >= box[1] && p.x0 + p.radius <= box[2] && p.y0 + p.radius <= box[3];
                    }
                }
                if ( before == 0 ) {
                    const float turn = std::atan2( static_cast<float>( last.x0 ), static_cast<float>( -last.y0 ) ) / ( 2 * static_cast<float>( M_PI ) );
                    head = head && std::fabs( std::remainder( turn - second / 60.0f, 1.0f ) ) < 0.004f && last.fade == 0;
                }
            }
        }
    }
    check( "comet: its head at the second", head );
    check( "comet: inside the box redrawn", covered );
}

// ---- The sky's faces. ----

// The input of a moment at a place, with the sunrise and sunset around it as the faces get them.
static TimeFaces::Input skyInput( double latitude, double longitude, int offsetMinutes, int64_t now )
{
    const int64_t local = now + offsetMinutes * 60;
    TimeFaces::Input input = inputAt( static_cast<int>( local / 3600 % 24 ), static_cast<int>( local / 60 % 60 ), static_cast<int>( local % 60 ) );
    int year = 0;
    int month = 0;
    int day = 0;
    Dates::civil( static_cast<int>( local / 86400 ), year, month, day );
    input.year = year;
    input.month = month;
    input.day = day;
    const Astronomy::Observer observer = { latitude, longitude };
    const Sky::Day sky = Sky::computeDay( static_cast<int>( local / 86400 ), offsetMinutes, observer, Hijri::Diyanet, 17 );
    const Corners::Input corners = Corners::fromSky( sky );
    TimeFaces::setSky( input, corners, latitude, longitude, sky.equationOfTime, now );
    // The same numbers as the information pages show.
    const Sky::Now shown = Sky::computeNow( now, sky, observer );
    check( "sky: solar, sidereal and ezani time as on the Time page",
           abs( input.solarSeconds - shown.solarSeconds ) <= 1 && abs( input.siderealSeconds - shown.siderealSeconds ) <= 1 &&
               ( !input.sunKnown || shown.ezaniSeconds < 0 ||
                 std::fabs( std::remainder( ( input.hour + input.minute / 60.0 + input.second / 3600.0 - input.lastSunset ) - shown.ezaniSeconds / 3600.0, 12 ) ) < 0.01 ) );
    return input;
}

static int64_t utc( int year, int month, int day, int hour, int minute )
{
    return static_cast<int64_t>( Dates::dayNumber( year, month, day ) ) * 86400 + hour * 3600 + minute * 60;
}

static float turnOf( float x, float y )
{
    const float turn = std::atan2( x, -y ) / ( 2 * static_cast<float>( M_PI ) );
    return turn < 0 ? turn + 1 : turn;
}

static std::string dialTimeOf( FaceConfig::Page page, int ring, const TimeFaces::Input &input )
{
    page.outerRing = static_cast<uint8_t>( ring );
    char text[24];
    TimeFaces::dialTime( page, input, text, sizeof( text ) );
    return text;
}

static void dayDialTests()
{
    const float turns[4] = { 0.5f, 0.75f, 0, 0.25f };
    for ( int i = 0; i < 4; ++i ) {
        const Parts parts = partsOf( FaceConfig::DayDialFace, inputAt( i * 6, 0 ) );
        AnalogClock::Part hand = {};
        for ( size_t k = 0; k < parts.size(); ++k ) {
            hand = parts[k].kind == AnalogClock::Line && parts[k].colour == s_now ? parts[k] : hand;
        }
        check( "24 hours: noon at the top", std::fabs( std::remainder( turnOf( hand.x1, hand.y1 ) - turns[i], 1.0f ) ) < 0.003f );
    }
    check( "24 hours: no band without a location", countOf( partsOf( FaceConfig::DayDialFace, inputAt( 10, 0 ) ), AnalogClock::Sector, s_amount, true ) == 0 );

    // Istanbul on 21 June: sunset 20:39.
    FaceConfig::Page page = facePage( FaceConfig::DayDialFace );
    const TimeFaces::Input evening = skyInput( 41.0082, 28.9784, 180, utc( 2026, 6, 21, 17, 45 ) );
    const TimeFaces::Input before = skyInput( 41.0082, 28.9784, 180, utc( 2026, 6, 21, 16, 19 ) );
    check( "24 hours: the sunset", evening.sunKnown && std::fabs( evening.sunset - 20.65f ) < 0.03f && std::fabs( before.sunrise - 5.54f ) < 0.03f );
    Language::set( Language::English );
    check( "ezani: 12 at sunset", dialTimeOf( page, FaceConfig::EzaniRing, evening ).substr( 0, 8 ) == "Ezani 12" );
    check( "ezani: 10:40 at 19:19", dialTimeOf( page, FaceConfig::EzaniRing, before ).substr( 0, 9 ) == "Ezani 10:" );
    check( "Italian: 0 after sunset", dialTimeOf( page, FaceConfig::ItalianRing, evening ).substr( 0, 9 ) == "Ital. 00:" );
    check( "Italian: 22:40 at 19:19", dialTimeOf( page, FaceConfig::ItalianRing, before ).substr( 0, 9 ) == "Ital. 22:" );
    check( "no ring, no text", dialTimeOf( page, FaceConfig::NoOuterRing, before ).empty() );
    const int64_t moments[4] = { utc( 2026, 6, 21, 2, 34 ), utc( 2026, 6, 21, 10, 5 ), utc( 2026, 6, 21, 17, 41 ), utc( 2026, 6, 21, 22, 5 ) };
    const char *const animals[4] = { "Rabbit", "Horse", "Rooster", "Rat" };
    for ( int i = 0; i < 4; ++i ) {
        check( "Japanese hours: sunrise, noon, sunset, midnight",
               dialTimeOf( page, FaceConfig::JapaneseRing, skyInput( 41.0082, 28.9784, 180, moments[i] ) ) == animals[i] );
    }

    // The ring's 24 stands at the band's end.
    page.outerRing = FaceConfig::ItalianRing;
    Parts parts;
    TimeFaces::draw( page, s_radius, before, collect, &parts );
    float end = -1;
    float number = -2;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( parts[i].kind == AnalogClock::Sector && parts[i].colour == s_amount ) {
            end = ( ( parts[i].from + parts[i].span ) % 360 ) / 360.0f;
        }
        if ( parts[i].kind == AnalogClock::Text && strcmp( parts[i].text, "24" ) == 0 ) {
            number = turnOf( parts[i].x0, parts[i].y0 );
        }
    }
    check( "Italian ring: 24 at sunset", std::fabs( end - number ) < 0.01f );

    const TimeFaces::Input polar = skyInput( 69.65, 18.96, 120, utc( 2026, 6, 21, 10, 0 ) );
    check( "24 hours: no band in the polar day", !polar.sunKnown && polar.sunUp && dialTimeOf( page, FaceConfig::EzaniRing, polar ).empty() );
}

// The part of the sun and star clock that shows the time: the shadow's or the pointers' direction.
static bool pointer( const TimeFaces::Input &input, float &x, float &y )
{
    const Parts parts = partsOf( FaceConfig::SunStarFace, input );
    bool found = false;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( parts[i].colour != s_amount ) {
            continue;
        }
        if ( input.sunUp && parts[i].kind == AnalogClock::Polygon ) {
            x = ( parts[i].points[1][0] + parts[i].points[2][0] - parts[i].points[0][0] - parts[i].points[3][0] ) / 2.0f;
            y = ( parts[i].points[1][1] + parts[i].points[2][1] - parts[i].points[0][1] - parts[i].points[3][1] ) / 2.0f;
            found = true;
        } else if ( !input.sunUp && parts[i].kind == AnalogClock::Line ) {
            x = parts[i].x1;
            y = parts[i].y1;
            found = true;
        }
    }
    return found;
}

static void sunStarTests()
{
    check( "sun and star: nothing without a location", partsOf( FaceConfig::SunStarFace, inputAt( 12, 0 ) ).empty() &&
                                                           !TimeFaces::ready( facePage( FaceConfig::SunStarFace ), inputAt( 12, 0 ) ) );
    // The shadow points up at solar noon; in the north it goes from left to right, in the south from right to left.
    const double latitudes[2] = { 41.0082, -33.87 };
    for ( int i = 0; i < 2; ++i ) {
        TimeFaces::Input input = skyInput( latitudes[i], 28.9784, 180, utc( 2026, 3, 21, 10, 0 ) );
        float x = 0;
        float y = 0;
        input.solarSeconds = 12 * 3600;
        check( "sundial: up at solar noon", pointer( input, x, y ) && std::fabs( x ) < 1 && y < -50 );
        input.solarSeconds = 9 * 3600;
        check( "sundial: the morning's side", pointer( input, x, y ) && ( i == 0 ? x < -20 : x > 20 ) && y < 0 );
    }
    // The nocturnal: the line through the pointers shows the watch's time on the ring.
    bool reads = true;
    int nights = 0;
    for ( int south = 0; south < 2; ++south ) {
        for ( int day = 0; day < 365; day += 13 ) {
            const TimeFaces::Input input = skyInput( south == 1 ? -33.87 : 41.0082, 28.9784, 180, utc( 2026, 1, 1, 20, 40 ) + day * 86400 );
            if ( input.sunUp ) {
                continue;
            }
            ++nights;
            const Parts parts = partsOf( FaceConfig::SunStarFace, input );
            float x = 0;
            float y = 0;
            pointer( input, x, y );
            const float line = turnOf( x, y );
            float zero = 0;
            for ( size_t i = 0; i < parts.size(); ++i ) {
                zero = parts[i].kind == AnalogClock::Text && strcmp( parts[i].text, "0" ) == 0 ? turnOf( parts[i].x0, parts[i].y0 ) : zero;
            }
            const float hours = ( south == 1 ? zero - line : line - zero ) * 24;
            const float now = input.hour + input.minute / 60.0f;
            // The ring's hour under the line, counted against the clock in the north.
            reads = reads && std::fabs( std::remainder( hours + now, 24.0f ) ) < 0.12f;
        }
    }
    check( "nocturnal: the line shows the time", reads && nights > 40 );

    Language::set( Language::English );
    const FaceConfig::Page page = facePage( FaceConfig::SunStarFace );
    check( "sun and star: solar time by day", dialTimeOf( page, 0, skyInput( 41.0082, 28.9784, 180, utc( 2026, 6, 21, 10, 0 ) ) ) == "Solar 11:54" );
    check( "sun and star: sidereal time by night", dialTimeOf( page, 0, skyInput( 41.0082, 28.9784, 180, utc( 2026, 6, 21, 21, 0 ) ) ).substr( 0, 5 ) == "Star " );
}

static void sunDayTests()
{
    static const double latitudes[4] = { 41.0082, -35, 2, 78 };
    bool sun = true;
    bool day = true;
    bool noon = true;
    for ( int l = 0; l < 4; ++l ) {
        for ( int month = 1; month <= 12; ++month ) {
            for ( int hour = 0; hour < 24; hour += 5 ) {
                const TimeFaces::Input input = skyInput( latitudes[l], 28.9784, 180, utc( 2026, month, 15, hour, 20 ) );
                const Parts parts = partsOf( FaceConfig::SunDayFace, input );
                int lit = 0;
                AnalogClock::Part body = {};
                for ( size_t i = 0; i < parts.size(); ++i ) {
                    const AnalogClock::Part &p = parts[i];
                    lit += p.kind == AnalogClock::Disc && p.radius == 2 && p.colour == s_amount ? 1 : 0;
                    if ( ( p.kind == AnalogClock::Disc || p.kind == AnalogClock::Circle ) && p.radius == 12 ) {
                        body = p;
                    }
                }
                // Noon at the top: the Sun's place is the solar time.
                sun = sun && body.radius == 12 && ( body.kind == AnalogClock::Disc ) == input.sunUp &&
                      std::fabs( std::remainder( turnOf( body.x0, body.y0 ) - ( input.solarSeconds / 86400.0f - 0.5f ), 1.0f ) ) < 0.003f;
                // Three dots of its 120 are 36 minutes; the Sun itself hides up to eight.
                const float length = input.sunKnown ? input.sunset - input.sunrise + ( input.sunset < input.sunrise ? 24 : 0 ) : ( input.sunUp ? 24 : 0 );
                day = day && lit <= length * 5 + 2 && lit >= length * 5 - 9;
                noon = noon && textsOf( parts, 0 ).size() == 8;
            }
        }
    }
    check( "Sun's day: the Sun at its solar time", sun );
    check( "Sun's day: as many bright dots as the day is long", day );
    check( "Sun's day: every third hour", noon );
    // Without a location the hours alone.
    check( "Sun's day: the hours without a location", countOf( partsOf( FaceConfig::SunDayFace, inputAt( 10, 10 ) ), AnalogClock::Text, FaceConfig::DigitColour, true ) == 8 );
    // The digits stay inside the orbit, also with every slot in use.
    FaceConfig::Page page = facePage( FaceConfig::SunDayFace );
    check( "Sun's day: digits on", FaceConfig::digits( page ) );
    page.digital = FaceConfig::NoDigits;
    check( "Sun's day: digits off", !FaceConfig::digits( page ) );
    page.digital = FaceConfig::MonoDigits;
    for ( int used = 0; used < 2; ++used ) {
        for ( int slot = 0; slot < FaceConfig::SlotCount; ++slot ) {
            page.items[slot] = static_cast<uint8_t>( used );
        }
        const FaceConfig::ClockPlace place = FaceConfig::clockPlace( page );
        const float corner = hypotf( SevenSegment::timeWidth( place.digitHeight ) / 2, place.digitHeight / 2.0f );
        printf( "Sun's day: radius %d, digits %d px\n", place.analogRadius, place.digitHeight );
        check( "Sun's day: the digits inside the orbit", corner + 4 <= FaceConfig::sunOrbit( place.analogRadius ) );
    }
}

// The Earth in the Sun's day: land and sea where they are, the day where the Sun is up.
static void earthTests()
{
    const int radius = 108;
    const float turn = 2 * static_cast<float>( M_PI );
    // Places at least 300 km inside their land or sea.
    struct Place
    {
        float latitude;
        float longitude;
        bool land;
    };
    static const Place places[10] = { { 39, 33, true }, { 25, 10, true }, { 40, -100, true }, { -10, -55, true }, { -25, 134, true },
                                      { 60, 100, true }, { 0, -30, false }, { 30, -45, false }, { 0, -150, false }, { -30, 80, false } };
    bool surface = true;
    bool light = true;
    int days = 0;
    for ( int up = -180; up < 180; up += 45 ) {
        for ( int hour = 0; hour < 24; hour += 3 ) {
            for ( int month = 3; month <= 12; month += 3 ) {
                const int64_t now = utc( 2026, month, 21, hour, 10 );
                const TimeFaces::Input input = skyInput( 41, static_cast<float>( up ), 0, now );
                FaceConfig::Page page = facePage( FaceConfig::SunDayFace );
                page.digital = FaceConfig::EarthPicture;
                Parts parts;
                TimeFaces::draw( page, 189, input, collect, &parts );
                AnalogClock::Part globe = {};
                for ( size_t i = 0; i < parts.size(); ++i ) {
                    globe = parts[i].kind == AnalogClock::Globe ? parts[i] : globe;
                }
                surface = surface && globe.radius == radius;
                Earth earth;
                earth.set( globe.radius, globe.thickness / 10.0f, globe.from / 360.0f, globe.span / 10.0f );
                for ( int i = 0; i < 10; ++i ) {
                    // The east runs counter-clockwise.
                    const float a = ( up - places[i].longitude ) / 360 * turn;
                    const float r = Earth::distance( radius, places[i].latitude );
                    const Earth::Surface found = earth.at( static_cast<int>( lroundf( r * sinf( a ) ) ), static_cast<int>( lroundf( -r * cosf( a ) ) ) );
                    surface = surface && ( found == Earth::DayLand || found == Earth::NightLand ) == places[i].land;
                    const double altitude = Astronomy::sunPosition( now, { places[i].latitude, places[i].longitude } ).altitude;
                    const bool day = found == Earth::DayLand || found == Earth::DaySea;
                    light = light && ( std::fabs( altitude ) < 3 || day == ( altitude > 0 ) );
                    days += day ? 1 : 0;
                }
            }
        }
    }
    check( "Earth: land and sea in their places, whatever points up", surface );
    check( "Earth: the day where the Sun is up", light && days > 800 && days < 1900 );
    Earth earth;
    earth.set( radius, 0, 0, 0 );
    check( "Earth: nothing outside it", earth.at( radius, 5 ) == Earth::Space && earth.at( 0, -radius ) != Earth::Space );
    // Without a location there is no meridian to hold.
    FaceConfig::Page page = facePage( FaceConfig::SunDayFace );
    page.digital = FaceConfig::EarthPicture;
    Parts parts;
    // The space station over 90 degrees east of the wearer: left of the middle.
    TimeFaces::Input under = skyInput( 41, 29, 0, utc( 2026, 6, 21, 10, 0 ) );
    TimeFaces::draw( page, 189, under, collect, &parts );
    const size_t without = parts.size();
    parts.clear();
    under.stations[Passes::Iss] = { true, 0, 119, 0, 123 };
    TimeFaces::draw( page, 189, under, collect, &parts );
    bool drawn = false;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        drawn = drawn || ( parts[i].kind == AnalogClock::Disc && parts[i].radius == 2 && std::abs( parts[i].y0 ) <= 1 &&
                           std::abs( parts[i].x0 + static_cast<int>( Earth::distance( radius, 0 ) ) ) <= 1 );
    }
    check( "Earth: the space station in its place", drawn && parts.size() == without + 7 );
    parts.clear();
    // Tiangong as well, with one pair of panels and its own colour.
    under.stations[Passes::Tiangong] = { true, 0, -61, 0, -57 };
    TimeFaces::draw( page, 189, under, collect, &parts );
    int cyan = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        cyan += parts[i].colour == FaceConfig::StationColour ? 1 : 0;
    }
    check( "Earth: Tiangong beside it", cyan == 4 && parts.size() == without + 12 );
    parts.clear();
    under.stations[Passes::Iss] = {};
    under.stations[Passes::Tiangong] = {};
    // A comet at the Sun's own place in the sky stands on the Sun, one six hours of right ascension before it a quarter further.
    double sunAscension = 0;
    double sunDeclination = 0;
    Astronomy::sunEquatorial( under.now, sunAscension, sunDeclination );
    Comet comet = { under.now, 410, 290, true, 40, static_cast<float>( sunAscension / 15 ), 20, "Test" };
    const float onSun = TimeFaces::cometAt( &comet, under.now, 29 ).turn;
    const double sunTurn = std::remainder( under.solarSeconds / 86400.0 - 0.5, 1.0 );
    check( "Earth: a comet beside the Sun", std::fabs( std::remainder( onSun - sunTurn, 1.0 ) ) < 0.003 );
    comet.rightAscension -= 6;
    check( "Earth: a comet ahead of it", std::fabs( std::remainder( TimeFaces::cometAt( &comet, under.now, 29 ).turn - onSun - 0.25, 1.0 ) ) < 0.003 );
    check( "Earth: no old comet", !TimeFaces::cometAt( &comet, under.now + 4 * 86400, 29 ).known && !TimeFaces::cometAt( nullptr, under.now, 29 ).known );
    parts.clear();
    under.brightComet = { true, 0.3f };
    TimeFaces::draw( page, 189, under, collect, &parts );
    check( "Earth: the comet's sign", parts.size() == without + 5 );
    under.brightComet = {};
    parts.clear();
    under.fieldLines = true;
    TimeFaces::draw( page, 189, under, collect, &parts );
    check( "Sun: the magnetic field's lines", parts.size() == without + 20 );
    parts.clear();
    TimeFaces::draw( page, 189, inputAt( 10, 10 ), collect, &parts );
    check( "Earth: not without a location", countOf( parts, AnalogClock::Globe, FaceConfig::MinuteColour, true ) == 0 && !parts.empty() );
    check( "Earth: clear of the Sun at every size", FaceConfig::earthRadius( 189 ) + 19 < FaceConfig::sunOrbit( 189 ) &&
                                                         FaceConfig::earthRadius( 140 ) + 19 * 140 / 189 < FaceConfig::sunOrbit( 140 ) );
}

// The always-on face takes only computeBodies at a new day: a day later all is known as from computeDay.
static void newDayTests()
{
    const Astronomy::Observer istanbul = { 41.0082, 28.9784 };
    const int day = Dates::dayNumber( 2026, 6, 22 );
    const Corners::Input kept = Corners::fromSky( Sky::computeBodies( day, 180, istanbul, 17 ) );
    const Sky::Day whole = Sky::computeDay( day, 180, istanbul, Hijri::Diyanet, 17 );
    const Corners::Input wholeKept = Corners::fromSky( whole );
    check( "new day: the bodies as in the whole day", Sky::computeBodies( day, 180, istanbul, 17 ).equationOfTime == whole.equationOfTime &&
                                                           memcmp( &kept.sun, &wholeKept.sun, sizeof( kept.sun ) ) == 0 );
    bool known = true;
    bool up = true;
    for ( int hour = 0; hour < 24; ++hour ) {
        TimeFaces::Input input = inputAt( hour, 0, 0 );
        TimeFaces::setSky( input, kept, istanbul.latitude, istanbul.longitude, 0, utc( 2026, 6, 22, hour, 0 ) - 180 * 60 );
        known = known && input.sunKnown;
        up = up && input.sunUp == ( hour >= 6 && hour <= 20 );
    }
    check( "new day: the Sun is known at every hour", known && up );
}

// ---- Every face. ----

// No two texts on each other: the sundial's hours meet at noon near the equator, the animals in a polar night.
struct TextBoxes
{
    int count;
    int boxes[64][4];
    bool overlap;
};

static void collectText( void *context, const AnalogClock::Part &part )
{
    TextBoxes &texts = *static_cast<TextBoxes *>( context );
    const bool animal = part.kind == AnalogClock::Animal;
    if ( ( !animal && part.kind != AnalogClock::Text ) || part.fade > 190 || texts.count >= 64 ) {
        return;
    }
    // Half the ink: 18, 26 and 36 px text, 26 px animals.
    static const int width[3] = { 5, 8, 11 };
    static const int height[3] = { 7, 10, 14 };
    const int w = animal ? 12 : width[part.size] * static_cast<int>( strlen( part.text ) );
    const int h = animal ? 12 : height[part.size];
    for ( int i = 0; i < texts.count; ++i ) {
        const int *box = texts.boxes[i];
        texts.overlap = texts.overlap || ( abs( box[0] - part.x0 ) < box[2] + w && abs( box[1] - part.y0 ) < box[3] + h );
    }
    int *box = texts.boxes[texts.count++];
    box[0] = part.x0;
    box[1] = part.y0;
    box[2] = w;
    box[3] = h;
}

static void overlapTests()
{
    static const double latitudes[] = { 0, 1.35, 19, 30, -33.9, 41, 52, 60, 65, -65 };
    static const int radii[] = { 189, 160, 140 };
    for ( int l = 0; l < 10; ++l ) {
        bool overlap = false;
        for ( int month = 1; month <= 12; month += 1 ) {
            for ( int hour = 0; hour < 24; hour += 3 ) {
                const TimeFaces::Input input = skyInput( latitudes[l], 0, 0, utc( 2026, month, 21, hour, 10 ) );
                for ( int r = 0; r < 3; ++r ) {
                    for ( int ring = 0; ring < FaceConfig::OuterRingCount + 2; ++ring ) {
                        // The last ones: the sun and star clock and the Sun's day.
                        FaceConfig::Page page = facePage( ring < FaceConfig::OuterRingCount ? FaceConfig::DayDialFace
                                                          : ring == FaceConfig::OuterRingCount ? FaceConfig::SunStarFace : FaceConfig::SunDayFace );
                        page.outerRing = static_cast<uint8_t>( ring % FaceConfig::OuterRingCount );
                        TextBoxes texts = {};
                        TimeFaces::draw( page, radii[r], input, collectText, &texts );
                        if ( texts.overlap && !overlap ) {
                            printf( "overlap: latitude %.1f month %d hour %d radius %d ring %d\n", latitudes[l], month, hour, radii[r], ring );
                        }
                        overlap = overlap || texts.overlap;
                    }
                }
            }
        }
        check( "no text on another", !overlap );
    }
}

// The petals lit in the colour, whole or in part: how many, and the length of the partly lit ones in thousandths.
static int petals( const Parts &parts, int colour, int inside, int &partly )
{
    int whole = 0;
    partly = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        const AnalogClock::Part &p = parts[i];
        if ( p.kind == AnalogClock::Petal && p.value == inside && p.colour == colour ) {
            whole += p.from == 250 ? 1 : 0;
            partly = p.from < 250 ? p.from * 4 : partly;
        }
    }
    return whole;
}

static void flowerTests()
{
    // Leaves and beans of the hour, then of the minute, with the partly filled bean of each.
    static const struct
    {
        int hour;
        int minute;
        int expected[6];
    } moments[] = {
        { 19, 19, { 4, 3, 660, 6, 3, 800 } },  // the owner's drawing (owner-flower.svg)
        { 22, 45, { 6, 5, 375, 15, 9, 0 } },   // the corner at 9 o'clock reached
        { 12, 0, { 6, 6, 0, 18, 12, 0 } },     // everything
        { 0, 0, { 6, 6, 0, 18, 12, 0 } },
        { 12, 1, { 1, 0, 8, 1, 0, 200 } },     // and again from the start
        { 19, 0, { 4, 3, 500, 18, 12, 0 } },   // a full hour: all minutes
    };
    for ( const auto &moment : moments ) {
        const Parts parts = partsOf( FaceConfig::FlowerFace, inputAt( moment.hour, moment.minute ) );
        int found[6];
        found[0] = petals( parts, FaceConfig::HourColour, TimeFaces::PetalLeaf, found[2] );
        found[1] = petals( parts, FaceConfig::HourColour, TimeFaces::PetalBean, found[2] );
        found[3] = petals( parts, FaceConfig::MinuteColour, TimeFaces::PetalLeaf, found[5] );
        found[4] = petals( parts, FaceConfig::MinuteColour, TimeFaces::PetalBean, found[5] );
        bool same = true;
        for ( int i = 0; i < 6; ++i ) {
            same = same && abs( found[i] - moment.expected[i] ) <= ( i % 3 == 2 ? 6 : 0 );
        }
        if ( !same ) {
            printf( "flower %d:%02d: %d %d %d, %d %d %d\n", moment.hour, moment.minute, found[0], found[1], found[2], found[3], found[4], found[5] );
        }
        check( "flower: the lit petals", same );
    }
    // The lines of a petal stay inside it, and in their list.
    bool inside = true;
    for ( int filled = 0; filled <= 250; filled += 10 ) {
        for ( int kind = 0; kind < 3; ++kind ) {
            float lines[TimeFaces::MaxPetalLines][4];
            const int count = TimeFaces::petalLines( 60, -60, filled, kind, lines );
            inside = inside && count <= TimeFaces::MaxPetalLines && ( count > 0 ) == ( filled > 0 );
            for ( int i = 0; i < count; ++i ) {
                for ( int end = 0; end < 4; end += 2 ) {
                    const float along = ( lines[i][end] - lines[i][end + 1] ) / sqrtf( 2 );
                    const float across = ( lines[i][end] + lines[i][end + 1] ) / sqrtf( 2 );
                    const float length = 60 * sqrtf( 2 );
                    inside = inside && along > -0.1f && along <= std::max( length * filled / 250, length * 0.05f ) + 0.1f && fabsf( across ) < length * 0.14f;
                }
            }
        }
    }
    check( "flower: a petal's lines inside it", inside );
}

static int numberOf( const Parts &parts, int index )
{
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( parts[i].kind == AnalogClock::Text && index-- == 0 ) {
            return atoi( parts[i].text );
        }
    }
    return -1;
}

static void ringsTests()
{
    // The parts passed, and the numbers from the second to the month.
    static const int moments[][6] = { { 2026, 12, 29, 19, 19, 24 }, { 2027, 1, 1, 0, 0, 0 }, { 2028, 2, 29, 23, 59, 59 }, { 2026, 12, 31, 23, 59, 59 } };
    for ( const auto &m : moments ) {
        TimeFaces::Input input = inputAt( m[3], m[4], m[5] );
        input.year = m[0];
        input.month = m[1];
        input.day = m[2];
        const Parts parts = partsOf( FaceConfig::RingsFace, input );
        int passed = 0;
        for ( size_t i = 0; i < parts.size(); ++i ) {
            passed += parts[i].kind == AnalogClock::Sector && parts[i].pattern == AnalogClock::Tiles ? 1 : 0;
        }
        check( "rings: the parts passed", passed == m[5] + m[4] + m[3] + m[2] - 1 + m[1] - 1 );
        check( "rings: their numbers", numberOf( parts, 0 ) == m[5] && numberOf( parts, 1 ) == m[4] && numberOf( parts, 2 ) == m[3] &&
                                           numberOf( parts, 3 ) == m[2] && numberOf( parts, 4 ) == m[1] );
    }
    // The order, and no seconds on the always-on face.
    FaceConfig::Page page = facePage( FaceConfig::RingsFace );
    for ( int outside = 0; outside < 2; ++outside ) {
        page.flags = outside != 0 ? FaceConfig::SecondsOutsideFlag : 0;
        Parts parts;
        TimeFaces::draw( page, s_radius, inputAt( 19, 19, 24 ), collect, &parts );
        float seconds = 0;
        for ( size_t i = 0; i < parts.size() && seconds == 0; ++i ) {
            seconds = parts[i].kind == AnalogClock::Text ? hypotf( parts[i].x0, parts[i].y0 ) : 0;
        }
        check( "rings: the seconds outside or inside", outside != 0 ? seconds > 170 : seconds < 70 );
    }
    check( "rings: no seconds always-on", numberOf( partsOf( FaceConfig::RingsFace, inputAt( 19, 18, 24, false ) ), 0 ) == 18 );
    // A second's redraw holds the number's disc before and after.
    for ( int outside = 0; outside < 2; ++outside ) {
        page.flags = outside != 0 ? FaceConfig::SecondsOutsideFlag : 0;
        bool held = true;
        for ( int second = 1; second < 60; ++second ) {
            int box[4] = {};
            held = held && TimeFaces::secondsBox( page, s_radius, second, box );
            for ( int k = 0; k < 2; ++k ) {
                Parts parts;
                TimeFaces::draw( page, s_radius, inputAt( 19, 19, second - k ), collect, &parts );
                for ( size_t i = 0; i < parts.size(); ++i ) {
                    if ( parts[i].kind == AnalogClock::Text ) {
                        held = held && box[0] <= parts[i].x0 - 13 && box[2] >= parts[i].x0 + 13 && box[1] <= parts[i].y0 - 13 && box[3] >= parts[i].y0 + 13;
                        break;
                    }
                }
            }
        }
        check( "rings: the second's box", held );
    }
    // The Hijri months: asked for a place without a date, 29 days only on a last 29th.
    page.flags = FaceConfig::HijriFlag;
    check( "rings: no Hijri date, not ready", !TimeFaces::ready( page, inputAt( 10, 10 ) ) );
    FaceTable table = {};
    TimeFaces::Input input = inputAt( 12, 0 );
    table.localDay = table.eventsDay = Dates::dayNumber( 2026, 6, 21 );
    table.validUntil = static_cast<int64_t>( table.localDay + 2 ) * 86400;
    table.hijriYear = 1448;
    table.hijriMonth = 1;
    table.hijriDay = 29;
    table.hijriNext = { 1448, 2, 1 };
    const int64_t noon = static_cast<int64_t>( table.localDay ) * 86400 + 43200;
    TimeFaces::setHijri( input, table, noon );
    check( "rings: the Hijri date", input.hijriMonth == 1 && input.hijriDay == 29 && input.hijriLength == 29 && fabsf( input.hijriDayPart - 0.5f ) < 0.001f );
    Parts parts;
    TimeFaces::draw( page, s_radius, input, collect, &parts );
    check( "rings: the Hijri numbers", TimeFaces::ready( page, input ) && numberOf( parts, 3 ) == 29 && numberOf( parts, 4 ) == 1 );
    table.hijriNext = { 1448, 1, 30 };
    TimeFaces::setHijri( input, table, noon );
    check( "rings: a month of 30 days", input.hijriLength == 30 );
    // An unknown day after a 29th: the month alone.
    table.hijriDay = 0;
    TimeFaces::setHijri( input, table, noon );
    parts.clear();
    TimeFaces::draw( page, s_radius, input, collect, &parts );
    check( "rings: an unknown Hijri day", numberOf( parts, 3 ) == 1 && numberOf( parts, 4 ) == -1 );
}

static void sunflowerTests()
{
    int count = 0;
    float nearest = 1000;
    std::vector<TimeFaces::Seed> seeds;
    TimeFaces::Seed seed = {};
    while ( TimeFaces::nextSeed( seed, 186 ) ) {
        for ( size_t i = 0; i < seeds.size(); ++i ) {
            nearest = std::min( nearest, hypotf( seeds[i].x - seed.x, seeds[i].y - seed.y ) );
        }
        seeds.push_back( seed );
        ++count;
    }
    check( "sunflower: the seeds", count == 961 && nearest > 8 );
    // At every minute both hands are seen, the minute hand's end too when the hour hand lies on it.
    int fewestHour = 1000;
    int fewestMinute = 1000;
    for ( int minute = 0; minute < 720; ++minute ) {
        const Parts parts = partsOf( FaceConfig::SunflowerFace, inputAt( minute / 60, minute % 60 ) );
        fewestHour = std::min( fewestHour, countOf( parts, AnalogClock::Disc, FaceConfig::HourColour, true ) );
        fewestMinute = std::min( fewestMinute, countOf( parts, AnalogClock::Disc, FaceConfig::MinuteColour, true ) );
    }
    printf( "Sunflower: at least %d seeds in the hour hand, %d in the minute hand\n", fewestHour, fewestMinute );
    check( "sunflower: the hands", fewestHour >= 12 && fewestMinute >= 5 );

    // In digits: every minute of the day has its own picture, within the always-on list.
    const uint8_t layouts[2] = { FaceConfig::DigitRowsFlag, FaceConfig::DigitLineFlag };
    for ( int k = 0; k < 2; ++k ) {
        FaceConfig::Page page = facePage( FaceConfig::SunflowerFace );
        page.flags = layouts[k];
        std::vector<std::vector<int>> pictures;
        int most = 0;
        for ( int minute = 0; minute < 24 * 60; ++minute ) {
            Parts parts;
            TimeFaces::draw( page, s_radius, inputAt( minute / 60, minute % 60 ), collect, &parts );
            std::vector<int> picture;
            for ( size_t i = 0; i < parts.size(); ++i ) {
                if ( parts[i].kind == AnalogClock::Disc ) {
                    picture.push_back( parts[i].x0 * 1000 + parts[i].y0 );
                }
            }
            most = std::max( most, static_cast<int>( parts.size() ) );
            pictures.push_back( picture );
        }
        // The nearest two pictures: the seeds of one segment.
        size_t closest = 1000;
        for ( size_t i = 0; i < pictures.size(); ++i ) {
            std::sort( pictures[i].begin(), pictures[i].end() );
        }
        for ( size_t i = 0; i < pictures.size(); ++i ) {
            for ( size_t j = i + 1; j < pictures.size(); ++j ) {
                std::vector<int> differ;
                std::set_symmetric_difference( pictures[i].begin(), pictures[i].end(), pictures[j].begin(), pictures[j].end(), std::back_inserter( differ ) );
                closest = std::min( closest, differ.size() );
            }
        }
        printf( "Sunflower in digits %d: at most %d parts, two times differ by %d seeds or more\n", k, most, static_cast<int>( closest ) );
        check( "sunflower: the digits", closest >= 3 && most <= 496 - 20 );
    }
}

// The value of the lit lamps in the columns (or rows, `whole`) of a binary face; black numbers stand on lit lamps.
static int lampSum( const Parts &parts, bool whole, int group )
{
    int sum = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        const AnalogClock::Part &p = parts[i];
        const int column = p.x0 < -80 ? 0 : ( p.x0 < 0 ? 1 : ( p.x0 < 80 ? 2 : 3 ) );
        sum += p.kind == AnalogClock::Text && p.fade == 255 && ( whole ? ( p.y0 > 0 ? 1 : 0 ) : column ) == group ? atoi( p.text ) : 0;
    }
    return sum;
}

static void binaryTests()
{
    bool digits = true;
    bool numbers = true;
    bool apart = true;
    for ( int minute = 0; minute < 24 * 60; ++minute ) {
        const TimeFaces::Input input = inputAt( minute / 60, minute % 60 );
        FaceConfig::Page page = facePage( FaceConfig::BinaryFace );
        for ( int whole = 0; whole < 2; ++whole ) {
            page.flags = whole != 0 ? FaceConfig::WholeNumbersFlag : 0;
            Parts parts;
            TimeFaces::draw( page, s_radius, input, collect, &parts );
            if ( whole != 0 ) {
                numbers = numbers && lampSum( parts, true, 0 ) == input.hour && lampSum( parts, true, 1 ) == input.minute;
            } else {
                digits = digits && lampSum( parts, false, 0 ) == input.hour / 10 && lampSum( parts, false, 1 ) == input.hour % 10 &&
                         lampSum( parts, false, 2 ) == input.minute / 10 && lampSum( parts, false, 3 ) == input.minute % 10;
            }
            for ( size_t i = 0; i < parts.size() && minute % 60 == 0; ++i ) {
                for ( size_t k = 0; k < i; ++k ) {
                    apart = apart && ( parts[i].radius == 0 || parts[k].radius == 0 ||
                                       hypotf( parts[i].x0 - parts[k].x0, parts[i].y0 - parts[k].y0 ) > parts[i].radius + parts[k].radius );
                }
            }
        }
    }
    check( "binary: a lamp's column is its digit", digits );
    check( "binary: a row is its number", numbers );
    check( "binary: no lamp on another", apart );
}

static std::string wordsAt( int hour, int minute )
{
    Language::TimeWord words[3];
    const int count = Language::timeInWords( hour, minute, words );
    std::string text;
    for ( int i = 0; i < count; ++i ) {
        text += ( i > 0 ? " " : "" ) + std::string( words[i].text );
    }
    return text;
}

// The letters of the table lit on the face, in the order of reading, the words apart.
static std::string litAt( int hour, int minute, int &dots )
{
    FaceConfig::Page page = facePage( FaceConfig::WordsFace );
    page.flags = FaceConfig::LetterTableFlag;
    Parts parts;
    TimeFaces::draw( page, s_radius, inputAt( hour, minute ), collect, &parts );
    std::string text;
    bool gap = false;
    int letters = 0;
    int row = parts[0].y0;
    dots = 0;
    for ( size_t i = 0; i < parts.size(); ++i ) {
        if ( parts[i].kind == AnalogClock::Disc ) {
            dots += parts[i].fade == 0 ? 1 : 0;
            continue;
        }
        ++letters;
        gap = gap || parts[i].y0 != row;
        row = parts[i].y0;
        if ( parts[i].fade != 0 ) {
            gap = true;
            continue;
        }
        text += ( gap && !text.empty() ? " " : "" ) + std::string( parts[i].text );
        gap = false;
    }
    check( "words: the table is full", letters == Language::TableRows * Language::TableColumns );
    return text;
}

static void wordsTests()
{
    int dots = 0;
    Language::set( Language::Turkish );
    check( "words, Turkish: to", wordsAt( 19, 47 ) == "Sekize çeyrek var" && wordsAt( 23, 47 ) == "On ikiye çeyrek var" && wordsAt( 10, 35 ) == "On bire yirmi beş var" );
    check( "words, Turkish: past", wordsAt( 15, 10 ) == "Üçü on geçiyor" && wordsAt( 0, 4 ) == "On ikiyi beş geçiyor" );
    check( "words, Turkish: the hour and the half", wordsAt( 19, 58 ) == "Saat sekiz" && wordsAt( 7, 30 ) == "Yedi buçuk" && wordsAt( 12, 31 ) == "Yarım" );
    check( "table, Turkish", litAt( 19, 47, dots ) == "ON DOKUZ KIRK YEDİ" && litAt( 0, 0, dots ) == "SIFIR" && litAt( 20, 10, dots ) == "YİRMİ ON" && dots == 0 );
    check( "table, Turkish: 10:01 is not 11:00", litAt( 10, 1, dots ) == "ON SIFIR BİR" && litAt( 11, 0, dots ) == "ON BİR" );
    // Every minute has its own words in the table.
    std::vector<std::string> all;
    for ( int minute = 0; minute < 24 * 60; ++minute ) {
        all.push_back( litAt( minute / 60, minute % 60, dots ) );
    }
    std::sort( all.begin(), all.end() );
    check( "table, Turkish: every minute its own", std::unique( all.begin(), all.end() ) == all.end() );
    Language::set( Language::English );
    check( "words, English", wordsAt( 19, 47 ) == "Quarter to eight" && wordsAt( 7, 33 ) == "Twenty-five to eight" && wordsAt( 7, 30 ) == "Half past seven" &&
                                 wordsAt( 23, 59 ) == "Twelve o'clock" );
    check( "table, English", litAt( 19, 47, dots ) == "IT IS QUARTER TO EIGHT" && dots == 2 );
    check( "table, English: the rest", litAt( 7, 35, dots ) == "IT IS TWENTY FIVE TO EIGHT" && dots == 0 && litAt( 7, 34, dots ) == "IT IS HALF PAST SEVEN" && dots == 4 &&
                                           litAt( 12, 1, dots ) == "IT IS TWELVE OCLOCK" && dots == 1 && litAt( 9, 10, dots ) == "IT IS TEN PAST NINE" );
    // In both languages: the words fit a part and the screen's 48 px, and every word of the table stands in its row.
    for ( int language = 0; language < Language::LanguageCount; ++language ) {
        Language::set( language );
        size_t longest = 0;
        bool found = true;
        bool apart = true;
        for ( int minute = 0; minute < 24 * 60; ++minute ) {
            Language::TimeWord words[3];
            const int count = Language::timeInWords( minute / 60, minute % 60, words );
            for ( int i = 0; i < count; ++i ) {
                longest = std::max( longest, strlen( words[i].text ) );
            }
            Language::LitWord lit[Language::MaxLitWords];
            const int litCount = Language::litWords( minute / 60, minute % 60, lit, dots );
            found = found && litCount <= Language::MaxLitWords;
            int end[Language::TableRows];
            std::fill( end, end + Language::TableRows, -1 );
            for ( int i = 0; i < litCount && found; ++i ) {
                // A letter between it and the word before in the row.
                const char *start = strstr( Language::tableRow( lit[i].row ), lit[i].text );
                const int from = start != nullptr ? static_cast<int>( start - Language::tableRow( lit[i].row ) ) : -1;
                apart = apart && from > end[lit[i].row];
                end[lit[i].row] = from + static_cast<int>( strlen( lit[i].text ) );
                found = found && strstr( Language::tableRow( lit[i].row ), lit[i].text ) != nullptr;
            }
        }
        check( "words: no longer than a part's text", longest < sizeof( AnalogClock::Part::text ) );
        check( "table: every word in its row", found );
        check( "table: the lit words apart", apart );
    }
    Language::set( Language::English );
}

static void hexTests()
{
    const Parts parts = partsOf( FaceConfig::HexFace, inputAt( 19, 47 ) );
    check( "base 16: 19:47 is 13:2F", parts.size() == 2 && strcmp( parts[0].text, "13:2F" ) == 0 && strcmp( parts[1].text, "19 : 47" ) == 0 );
}

static void limitTests()
{
    int mostParts = 0;
    int mostPoints = 0;
    int mostLetters = 0;
    bool inside = true;
    bool time = true;
    for ( int clock = FaceConfig::NoClock + 1; clock < FaceConfig::ClockTypeCount; ++clock ) {
        const bool round = clock != FaceConfig::DivisionFace && clock != FaceConfig::CalendarFace;
        const double latitudes[4] = { 41, -35, 2, 66.3 };
        for ( int place = 0; place < 4; ++place ) {
            for ( int moment = 0; moment < 24 * 60; moment += 37 ) {
                TimeFaces::Input input = skyInput( latitudes[place], 28.9784, 180, utc( 2026, 6, 21, 0, 0 ) + moment * 60 );
                input.seconds = moment % 2 == 0;
                FaceConfig::Page page = facePage( clock );
                page.outerRing = static_cast<uint8_t>( moment % FaceConfig::OuterRingCount );
                const int radius = moment % 3 == 0 ? 140 : s_radius;
                page.flags = static_cast<uint8_t>( moment % 5 == 0 ? FaceConfig::SecondsOutsideFlag : 0 );
                Parts parts;
                TimeFaces::draw( page, radius, input, collect, &parts );
                // The table of letters is no circle.
                const bool table = clock == FaceConfig::WordsFace && page.flags != 0;
                int points = 0;
                int letters = 0;
                float farthest = 0;
                for ( size_t i = 0; i < parts.size(); ++i ) {
                    const AnalogClock::Part &p = parts[i];
                    points += p.pointCount;
                    // As AlwaysOn: the faint parts are left out.
                    letters += p.fade > 190 && p.fade < 255 ? 0 : static_cast<int>( strlen( p.text ) );
                    inside = inside && ( !table || FaceFit::outlineDistance( 205.0f + p.x0 + ( p.x0 < 0 ? -8 : 8 ), 251.0f + p.y0 + ( p.y0 < 0 ? -10 : 10 ) ) >= 12 );
                    const int size = p.kind == AnalogClock::Disc || p.kind == AnalogClock::Circle || p.kind == AnalogClock::Sector ? p.radius : 0;
                    const float far = std::max( hypotf( p.x0, p.y0 ) + size, hypotf( p.x1, p.y1 ) );
                    // The spiral's midnight line and its two days lie above its circle.
                    const bool above = clock == FaceConfig::SpiralFace && p.y0 + p.y1 < -radius && abs( p.x0 ) <= 30 && p.kind != AnalogClock::Sector;
                    farthest = above ? farthest : std::max( farthest, far );
                    for ( int k = 0; k < p.pointCount; ++k ) {
                        farthest = std::max( farthest, hypotf( p.points[k][0], p.points[k][1] ) );
                    }
                    for ( int k = 0; k < 4 && p.kind == AnalogClock::Box; ++k ) {
                        inside = inside && FaceFit::outlineDistance( 205.0f + ( k < 2 ? p.x0 : p.x1 ), 251.0f + ( k % 2 == 0 ? p.y0 : p.y1 ) ) >= 12;
                    }
                }
                inside = inside && ( !round || table || farthest <= radius + 3 );
                mostParts = std::max( mostParts, static_cast<int>( parts.size() ) );
                mostPoints = std::max( mostPoints, points );
                mostLetters = std::max( mostLetters, letters );
            }
        }
        TimeFaces::Input none = inputAt( 10, 10 );
        none.timeValid = false;
        time = time && partsOf( clock, none ).empty() && !partsOf( clock, skyInput( 41, 29, 180, utc( 2026, 6, 21, 10, 0 ) ) ).empty();
    }
    printf( "Time faces: at most %d parts, %d points, %d characters\n", mostParts, mostPoints, mostLetters );
    check( "every face inside its circle or the outline", inside );
    check( "every face empty without a time", time );
    // AlwaysOn::MaxShapes less a weekday ring and a tide icon, MaxPoints, MaxSprites less four texts.
    check( "every face within the always-on lists", mostParts <= 496 - 20 && mostPoints <= 96 && mostLetters <= 138 - 4 * 17 );
}

static void pageTests()
{
    FaceConfig::Pages pages = {};
    FaceConfig::defaults( pages );
    for ( int clock = FaceConfig::NoClock + 1; clock < FaceConfig::ClockTypeCount; ++clock ) {
        FaceConfig::Page &page = pages.pages[1];
        page.layout = FaceConfig::FullArcs;
        page.clock = static_cast<uint8_t>( clock );
        for ( int slot = 0; slot < FaceConfig::SlotCount; ++slot ) {
            page.items[slot] = 1;
        }
        check( "page: a time face on the arcs is not valid", !FaceConfig::valid( pages ) );
        FaceConfig::clamp( pages );
        bool slots = true;
        for ( int slot = 0; slot < FaceConfig::SlotCount; ++slot ) {
            slots = slots && ( page.items[slot] != 0 ) == FaceConfig::slotOffered( page, slot );
        }
        check( "page: a time face takes the Large template and its slots", FaceConfig::valid( pages ) && page.layout == FaceConfig::Large && slots );
    }
}

int main()
{
    divisionTests();
    calendarTests();
    sandTests();
    turningTests();
    dayDialTests();
    sunStarTests();
    sunDayTests();
    earthTests();
    newDayTests();
    flowerTests();
    ringsTests();
    sunflowerTests();
    binaryTests();
    wordsTests();
    hexTests();
    overlapTests();
    limitTests();
    pageTests();

    printf( "Time faces: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
