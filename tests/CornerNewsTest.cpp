// Host test of main/CornerNews.cpp: what the air, station and shower icons say, and the gauges' values.
// Build and run: sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>
#include <cstring>

#include "CornerNews.h"
#include "FaceText.h"
#include "Language.h"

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

static void checkText( const char *name, const char *value, const char *expected )
{
    ++s_checks;
    if ( strcmp( value, expected ) != 0 ) {
        printf( "FAIL %s: \"%s\", expected \"%s\"\n", name, value, expected );
        ++s_failures;
    }
}

int main()
{
    Language::set( 1 );
    const int offset = 180;
    const int64_t now = 1782000000 / 86400 * 86400 + 9 * 3600;  // 12:00 local
    static Air s_air;
    s_air.clear();
    s_air.takenAt = now;
    s_air.firstHour = now - 3600;
    s_air.count = Air::HourCount;
    s_air.hours[1].index = 67;
    s_air.hours[1].uv = 52;
    static Passes::Station s_iss = {};
    static Passes::Station s_tiangong = {};
    s_iss.list.from = now - 3600;
    s_iss.list.count = 2;
    s_iss.list.passes[0].times[Passes::Appears] = 60;
    s_iss.list.passes[0].times[Passes::Vanishes] = 300;
    s_iss.list.passes[1].times[Passes::Appears] = 3600 + 10 * 3600;
    s_iss.list.passes[1].times[Passes::Vanishes] = 3600 + 10 * 3600 + 300;
    s_tiangong.list.from = now;
    s_tiangong.list.count = 1;
    s_tiangong.list.passes[0].times[Passes::Appears] = 8 * 3600 + 38 * 60;
    s_tiangong.list.passes[0].times[Passes::Vanishes] = 8 * 3600 + 42 * 60;
    FaceTable table = {};
    CornerNews::Note note = {};

    CornerNews::Source source = {};
    for ( int item = FaceConfig::AirIcon; item <= FaceConfig::ShowerIcon; ++item ) {
        check( "a note", CornerNews::isNote( item ), 1 );
        check( "no data: nothing", CornerNews::note( item, source, table, now, offset, note ), 0 );
    }
    check( "Kp is none", CornerNews::isNote( FaceConfig::KpIcon ), 0 );
    Corners::Context context = {};
    CornerNews::fill( source, now, context );
    check( "gauges: no air", context.airIndex, -1 );
    check( "gauges: no UV", context.uvTenths, -1 );
    check( "gauges: no Kp", context.kp, -1 );
    check( "gauges: no pass", context.nextPass, 0 );

    source.air = &s_air;
    source.stations[Passes::Iss] = &s_iss;
    check( "air", CornerNews::note( FaceConfig::AirIcon, source, table, now, offset, note ), 1 );
    checkText( "air: its index", note.text, "67" );
    check( "air: its band", note.band, Air::Poor );
    check( "air: an hour without", CornerNews::note( FaceConfig::AirIcon, source, table, now + 3600, offset, note ), 0 );

    check( "station", CornerNews::note( FaceConfig::StationIcon, source, table, now, offset, note ), 1 );
    checkText( "station: the pass not over", note.text, "22:00" );
    check( "station: no band", note.band, -1 );
    source.stations[Passes::Tiangong] = &s_tiangong;
    CornerNews::note( FaceConfig::StationIcon, source, table, now, offset, note );
    checkText( "station: the earlier of the two", note.text, "20:38" );
    CornerNews::fill( source, now, context );
    check( "gauges: air", context.airIndex, 67 );
    check( "gauges: UV", context.uvTenths, 52 );
    check( "gauges: pass", context.nextPass, now + 8 * 3600 + 38 * 60 );
    s_iss.list.count = 0;
    check( "station: more than a day away", CornerNews::nextPass( source, now - 16 * 3600 ), 0 );
    check( "station: all over", CornerNews::nextPass( source, now + 9 * 3600 ), 0 );

    // A shower whose night begins at today's noon plus ten days, best at 02:10.
    table.showerNoon = now + 10 * 86400;
    table.showerBest = table.showerNoon + 14 * 3600 + 600;
    check( "shower: too early", CornerNews::note( FaceConfig::ShowerIcon, source, table, now, offset, note ), 0 );
    check( "shower: a week before", CornerNews::note( FaceConfig::ShowerIcon, source, table, now + 3 * 86400, offset, note ), 1 );
    checkText( "shower: the days", note.text, "7 gün" );
    check( "shower: not yet lit", note.lit, 0 );
    CornerNews::note( FaceConfig::ShowerIcon, source, table, table.showerNoon - 13 * 3600, offset, note );
    checkText( "shower: the evening before", note.text, "1 gün" );
    CornerNews::note( FaceConfig::ShowerIcon, source, table, table.showerNoon - 11 * 3600, offset, note );
    checkText( "shower: its day from midnight on", note.text, "02:10" );
    check( "shower: lit", note.lit, 1 );
    check( "shower: until the next noon", CornerNews::note( FaceConfig::ShowerIcon, source, table, table.showerNoon + 86399, offset, note ), 1 );
    check( "shower: then over", CornerNews::note( FaceConfig::ShowerIcon, source, table, table.showerNoon + 86400, offset, note ), 0 );

    // The symbols fit their box and the parts' list.
    for ( int item = FaceConfig::AirIcon; item <= FaceConfig::ShowerIcon; ++item ) {
        WeatherSymbol::Part parts[WeatherSymbol::MaxParts];
        const int count = CornerNews::symbol( item, true, parts );
        check( "symbol: drawn, not cut", count > 0 && count <= WeatherSymbol::MaxParts, 1 );
        bool inside = true;
        for ( int i = 0; i < count; ++i ) {
            const WeatherSymbol::Part &p = parts[i];
            inside = inside && std::fabs( p.x0 ) + p.size < CornerNews::HalfSize && std::fabs( p.y0 ) + p.size < CornerNews::HalfSize &&
                     std::fabs( p.x1 ) < CornerNews::HalfSize && std::fabs( p.y1 ) < CornerNews::HalfSize;
        }
        check( "symbol: in its box", inside, 1 );
    }

    FaceText::Inputs in = {};
    in.year = 2026;
    in.month = 12;
    in.day = 31;
    in.hour = 21;
    in.minute = 5;
    in.second = 7;
    in.now = 1798740307 + 1;
    check( "offset: whole minutes, a second aside", FaceText::offsetMinutes( in ), 180 );

    printf( "Corner news: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
