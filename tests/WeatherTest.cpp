// Host test of main/Weather.cpp, OpenMeteo.cpp and WeatherSymbol.cpp. Build and run: sh tests/run_host_tests.sh
// open_meteo_answer.json: the answer for 51.5 N 0.0 E of 2026-12-29 (the watch's own question).
// open_meteo_sea_answer.json: the sea at 43.7 N 7.3 E of 2026-12-30; open_meteo_no_sea_answer.json: at 40.4 N 3.7 W, inland.

#include <cmath>
#include <cstdio>
#include <cstring>

#include "OpenMeteo.h"
#include "Air.h"
#include "Sea.h"
#include "Weather.h"
#include "WeatherSymbol.h"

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

static bool parse( const char *text, int length, int piece, Weather &weather, int &offset )
{
    OpenMeteo parser( weather );
    for ( int at = 0; at < length; at += piece ) {
        parser.feed( text + at, length - at < piece ? length - at : piece );
    }
    parser.offsetMinutes( offset );
    return parser.complete();
}

static int readFile( const char *path, char *text, int size )
{
    FILE *file = fopen( path, "r" );
    const int length = file != nullptr ? static_cast<int>( fread( text, 1, size - 1, file ) ) : 0;
    text[length] = '\0';
    if ( file != nullptr ) {
        fclose( file );
    }
    return length;
}

static bool parseSea( const char *text, int length, int piece, Sea &sea )
{
    OpenMeteoSea parser( sea );
    for ( int at = 0; at < length; at += piece ) {
        parser.feed( text + at, length - at < piece ? length - at : piece );
    }
    return parser.complete();
}

static bool parseAir( const char *text, int length, int piece, Air &air )
{
    OpenMeteoAir parser( air );
    for ( int at = 0; at < length; at += piece ) {
        parser.feed( text + at, length - at < piece ? length - at : piece );
    }
    return parser.complete();
}

// open_meteo_air_answer.json: the air at 41 N 29 E of 2026-12-31.
static void testAir( const char *path )
{
    static char text[6000];
    static Air air;
    const int length = readFile( path, text, sizeof( text ) );
    const int pieces[] = { 1, 7, 256, 6000 };
    for ( int i = 0; i < 4; ++i ) {
        check( "air: complete", parseAir( text, length, pieces[i], air ), 1 );
        check( "air: hours", air.count, 72 );
        check( "air: first hour", air.firstHour, 1798664400 );
        check( "air: index at 14:00", air.hours[14].index, 42 );
        check( "air: 18.9 ug/m3", air.hours[14].fine, 19 );
        check( "air: no desert dust", air.hours[14].desert, 0 );
        check( "air: UV 1.2", air.hours[14].uv, 12 );
        check( "air: no pollen in December", air.hours[14].pollen, 0 );
    }
    const int64_t start = air.firstHour;
    check( "air: not taken yet", air.hourAt( start ), -1 );
    air.takenAt = start + 14 * 3600;
    check( "air: the nearest hour", air.hourAt( start + 14 * 3600 + 1801 ), 15 );
    check( "air: too old", air.hourAt( start + 51 * 3600 ), -1 );
    const int today = static_cast<int>( ( start + 3 * 3600 ) / 86400 );
    const Air::Day day = air.dayOf( today, 180 );
    check( "air: the day's highest UV", day.uv, 14 );
    check( "air: at 13:00", day.uvHour, 13 );
    check( "air: no such day", air.dayOf( today + 3, 180 ).uv, Air::Unknown );
    check( "air: cut answer refused", parseAir( text, length - 40, 256, air ), 0 );
    check( "air: error answer refused", parseAir( "{\"error\":true}", 14, 256, air ), 0 );

    // Two plants in the air, and none known, as outside Europe.
    const char *plants = "{\"hourly\":{\"european_aqi\":[null,101],\"grass_pollen\":[12.6,null],\"olive_pollen\":[40,null],\"ragweed_pollen\":[3,null]}}";
    parseAir( plants, static_cast<int>( strlen( plants ) ), 5, air );
    check( "air: the plant with the most", air.hours[0].plant, Air::Olive );
    check( "air: its grains", air.hours[0].pollen, 40 );
    check( "air: pollen unknown", air.hours[1].pollen, Air::Unknown );
    check( "air: index unknown", air.hours[0].index, Air::Unknown );

    const uint8_t indexes[] = { 0, 20, 21, 40, 60, 61, 80, 100, 101, 254 };
    const Air::Band bands[] = { Air::Good, Air::Good, Air::Fair, Air::Fair, Air::Moderate, Air::Poor, Air::Poor, Air::VeryPoor, Air::Extreme, Air::Extreme };
    for ( int i = 0; i < 10; ++i ) {
        check( "air: band", Air::bandOf( indexes[i] ), bands[i] );
    }
    char url[320];
    const int urlLength = OpenMeteoAir::url( -339, -1512, url, sizeof( url ) );
    check( "air: question fits", urlLength, static_cast<long long>( strlen( url ) ) );
    check( "air: the place to 0.1 degrees", strstr( url, "latitude=-33.9&longitude=-151.2&" ) != nullptr, 1 );
}

static void testSea( const char *seaPath, const char *inlandPath )
{
    static char text[8192] = {};
    Sea sea = {};
    int length = readFile( seaPath, text, sizeof( text ) );
    const int pieces[3] = { 8192, 256, 1 };
    for ( int i = 0; i < 3; ++i ) {
        check( "sea: complete", parseSea( text, length, pieces[i], sea ), 1 );
        check( "sea: there", sea.exists, 1 );
        check( "sea: steps", sea.count, 56 );
        check( "sea: first step", sea.firstStep, 1798585200 );
        check( "sea: 0.28 m", sea.steps[0].wave, 3 );
        check( "sea: from 176 degrees", sea.steps[0].direction, 18 );
        check( "sea: 4.5 s", sea.steps[0].period, 45 );
        check( "sea: 0.3 km/h", sea.steps[0].current, 3 );
        check( "sea: 16 degrees", sea.steps[55].water, 16 );
    }
    const int64_t start = sea.firstStep;
    check( "sea: not taken yet", sea.stepAt( start ), -1 );
    sea.takenAt = start + 3600;
    check( "sea: the nearest step", sea.stepAt( start + 3600 ), 0 );
    check( "sea: the next one", sea.stepAt( start + 5401 ), 1 );
    check( "sea: too old", sea.stepAt( start + 38 * 3600 ), -1 );
    const int today = static_cast<int>( ( start + 3600 ) / 86400 );
    const Sea::Day tomorrow = sea.dayOf( today + 1, 60 );
    check( "sea: the day's highest wave, 1.34 m", tomorrow.wave, 13 );
    check( "sea: the day's water", tomorrow.water, 16 );
    check( "sea: no such day", sea.dayOf( today + 7, 60 ).wave, Sea::Unknown );
    check( "sea: no such day's water", sea.dayOf( today - 1, 60 ).water, Sea::UnknownDegrees );
    check( "sea: cut answer refused", parseSea( text, length - 40, 256, sea ), 0 );
    check( "sea: error answer refused", parseSea( "{\"error\":true}", 14, 256, sea ), 0 );

    length = readFile( inlandPath, text, sizeof( text ) );
    check( "inland: a whole answer", parseSea( text, length, 256, sea ), 1 );
    check( "inland: no sea", sea.exists, 0 );
    sea.takenAt = sea.firstStep;
    check( "inland: no step", sea.stepAt( sea.firstStep ), -1 );

    const uint8_t waves[] = { 0, 1, 4, 5, 12, 13, 24, 25, 39, 40, 250 };
    const Sea::State states[] = { Sea::Calm, Sea::Smooth, Sea::Smooth, Sea::Slight, Sea::Slight, Sea::Moderate, Sea::Moderate,
                                  Sea::Rough, Sea::Rough, Sea::VeryRough, Sea::VeryRough };
    for ( int i = 0; i < 11; ++i ) {
        check( "sea: state", Sea::stateOf( waves[i] ), states[i] );
    }
    char url[320];
    const int urlLength = OpenMeteoSea::url( -339, -1512, url, sizeof( url ) );
    check( "sea: question fits", urlLength, static_cast<long long>( strlen( url ) ) );
    check( "sea: the place to 0.1 degrees", strstr( url, "latitude=-33.9&longitude=-151.2&" ) != nullptr, 1 );
}

int main( int argc, char **argv )
{
    static char text[8192] = {};
    FILE *file = argc > 1 ? fopen( argv[1], "r" ) : nullptr;
    const int length = file != nullptr ? static_cast<int>( fread( text, 1, sizeof( text ) - 1, file ) ) : 0;
    if ( file != nullptr ) {
        fclose( file );
    }
    check( "the answer read", length > 3000, 1 );

    Weather weather = {};
    int offset = -1;
    // Any split of the answer gives the same.
    const int pieces[4] = { 8192, 256, 7, 1 };
    for ( int i = 0; i < 4; ++i ) {
        check( "complete", parse( text, length, pieces[i], weather, offset ), 1 );
        check( "offset", offset, 0 );
        check( "first hour", weather.firstHour, 1798563600 );
        check( "hours", weather.hourCount, 49 );
        check( "11.6 degrees", weather.hours[0].temperature, 116 );
        check( "pressure", weather.hours[0].pressure, 1013 );
        check( "last pressure", weather.hours[48].pressure, 1000 );
        check( "last cloud", weather.hours[48].cloud, 41 );
        check( "days", weather.dayCount, 7 );
        check( "first day", weather.firstDay, 1798502400 / 86400 );
        check( "coldest", weather.days[6].lowest, -1 );
        check( "warmest", weather.days[0].highest, 12 );
        check( "rain", weather.days[1].rain, 90 );
        check( "code 61", weather.days[3].kind, Weather::Rain );
    }
    check( "cut answer refused", parse( text, length - 40, 256, weather, offset ), 0 );
    check( "error answer refused", parse( "{\"error\":true,\"reason\":\"x\"}", 27, 256, weather, offset ), 0 );

    // Names that changed or values that are missing: without the temperature the answer is refused, without
    // the others only they are unknown.
    static char changed[8192] = {};
    const char *names[4] = { "\"precipitation_probability\":[", "\"wind_speed_10m\":[", "\"pressure_msl\":[", "\"temperature_2m\":[" };
    for ( int i = 0; i < 4; ++i ) {
        // The bracket keeps the find off the units' object, whose value is a string.
        const char *at = strstr( text, names[i] );
        snprintf( changed, sizeof( changed ), "%.*s\"renamed\":[%s", static_cast<int>( at - text ), text, at + strlen( names[i] ) );
        check( "a renamed field", parse( changed, static_cast<int>( strlen( changed ) ), 256, weather, offset ), i < 3 );
        check( "rain unknown", weather.hours[0].rain == Weather::Unknown, i == 0 );
        check( "wind unknown", weather.hours[48].wind == Weather::Unknown, i == 1 );
        check( "pressure unknown", weather.hours[0].pressure == 0, i == 2 );
    }
    const char *at = strstr( text, names[0] ) + strlen( names[0] );
    snprintf( changed, sizeof( changed ), "%.*snull%s", static_cast<int>( at - text ), text, strchr( at, ',' ) );
    check( "a null rain", parse( changed, static_cast<int>( strlen( changed ) ), 256, weather, offset ), 1 );
    check( "a null rain: unknown, the next one known",
           weather.hours[0].rain == Weather::Unknown && weather.hours[1].rain != Weather::Unknown, 1 );

    char url[600];
    const int urlLength = OpenMeteo::forecastUrl( -339, 1512, "Australia/Sydney", url, sizeof( url ) );
    check( "question fits", urlLength, static_cast<long long>( strlen( url ) ) );
    check( "question: the place to 0.1 degrees", strstr( url, "latitude=-33.9&longitude=151.2&" ) != nullptr, 1 );
    check( "question: the zone", strstr( url, "&timezone=Australia%2FSydney" ) != nullptr, 1 );
    check( "question: the lists", strstr( url, "&hourly=temperature_2m,apparent" ) != nullptr && strstr( url, "&daily=weather_code,temperature_2m_min," ) != nullptr, 1 );
    OpenMeteo::forecastUrl( 0, 0, "", url, sizeof( url ) );
    check( "question: no zone", strstr( url, "&timezone=auto" ) != nullptr, 1 );
    check( "question: too long", OpenMeteo::forecastUrl( 0, 0, "Europe/Istanbul", url, 100 ), 0 );
    OpenMeteo::offsetUrl( "Europe/Istanbul", url, sizeof( url ) );
    check( "offset question", strcmp( url, "http://api.open-meteo.com/v1/forecast?latitude=0&longitude=0&timezone=Europe%2FIstanbul" ), 0 );

    // East and west of Greenwich: the day is the local one.
    const char *zones[2] = { "{\"utc_offset_seconds\":34200,\"daily\":{\"time\":[1798468200]}}",
                             "{\"daily\":{\"time\":[1798520400]},\"utc_offset_seconds\":-18000}" };
    for ( int i = 0; i < 2; ++i ) {
        parse( zones[i], static_cast<int>( strlen( zones[i] ) ), 256, weather, offset );
        check( "local day", weather.firstDay, 1798502400 / 86400 );
        check( "zone's offset", offset, i == 0 ? 570 : -300 );
    }

    const char *offsets[] = { "{\"generationtime_ms\":0.002,\"utc_offset_seconds\":19800,\"timezone\":\"Asia/Calcutta\"}",
                              "{\"utc_offset_seconds\":-12600}", "{\"utc_offset_seconds\":0}", "{\"utc_offset_seconds\":108",
                              "{\"utc_offset_seconds\":}", "{\"utc_offset_seconds\":360000}", "{\"error\":true}", "" };
    const int minutes[] = { 330, -210, 0, -1, -1, -1, -1, -1 };  // -1: none
    for ( int i = 0; i < 8; ++i ) {
        OpenMeteo parser( weather );
        parser.feed( offsets[i], static_cast<int>( strlen( offsets[i] ) ) );
        int value = 0;
        check( "offset alone", parser.offsetMinutes( value ) ? value : -1, minutes[i] );
    }

    parse( text, length, 256, weather, offset );
    const int64_t start = weather.firstHour;
    check( "not taken yet: none", weather.hourAt( start ), -1 );
    weather.takenAt = start + 900;
    check( "this hour", weather.hourAt( start + 900 ), 0 );
    check( "the nearer hour", weather.hourAt( start + 1800 ), 1 );
    check( "five hours later", weather.hourAt( start + 5 * 3600 ), 5 );
    check( "a clock set back", weather.hourAt( start - 1200 ), 0 );
    check( "a clock far back: none", weather.hourAt( start - 7200 ), -1 );
    check( "35 hours old", weather.hourAt( start + 35 * 3600 ), 35 );
    check( "too old: none", weather.hourAt( start + 37 * 3600 ), -1 );
    check( "today", weather.dayAt( weather.firstDay, start + 900 ), 0 );
    check( "tomorrow", weather.dayAt( weather.firstDay + 1, start + 86400 ), 1 );
    check( "yesterday: none", weather.dayAt( weather.firstDay - 1, start + 900 ), -1 );
    check( "too old: no day", weather.dayAt( weather.firstDay + 2, start + 40 * 3600 ), -1 );

    check( "0.1 degrees", Weather::tenths( 41.0082 ), 410 );
    check( "whole degrees", Weather::wholeDegrees( 116 ) * 10 + Weather::wholeDegrees( -4 ), 120 );
    check( "south", Weather::tenths( -33.8688 ), -339 );
    const int codes[] = { 0, 1, 2, 3, 45, 48, 51, 57, 61, 67, 71, 77, 80, 82, 85, 86, 95, 99 };
    const Weather::Kind kinds[] = { Weather::Clear, Weather::MostlyClear, Weather::PartlyCloudy, Weather::Overcast, Weather::Fog,
                                    Weather::Fog, Weather::Drizzle, Weather::Drizzle, Weather::Rain, Weather::Rain, Weather::Snow,
                                    Weather::Snow, Weather::Showers, Weather::Showers, Weather::SnowShowers,
                                    Weather::SnowShowers, Weather::Thunderstorm, Weather::Thunderstorm };
    for ( int i = 0; i < static_cast<int>( sizeof( codes ) / sizeof( codes[0] ) ); ++i ) {
        char answer[80];
        snprintf( answer, sizeof( answer ), "{\"daily\":{\"weather_code\":[%d]}}", codes[i] );
        parse( answer, static_cast<int>( strlen( answer ) ), 256, weather, offset );
        check( "kind of a code", weather.days[0].kind, kinds[i] );
    }

    // Every symbol stays in its box and leaves room in the list (a full one would be cut).
    for ( int kind = 0; kind < Weather::KindCount; ++kind ) {
        for ( int night = 0; night < 2; ++night ) {
            WeatherSymbol::Part parts[WeatherSymbol::MaxParts];
            const int count = WeatherSymbol::parts( static_cast<Weather::Kind>( kind ), night == 1, 100, parts );
            check( "symbol: drawn, not cut", count > 0 && count < WeatherSymbol::MaxParts, 1 );
            bool inside = true;
            for ( int i = 0; i < count; ++i ) {
                const WeatherSymbol::Part &p = parts[i];
                const float edge = p.shape == WeatherSymbol::Disc ? p.size : p.size / 2;
                inside = inside && std::fabs( p.x0 ) + edge <= 55 && std::fabs( p.y0 ) + edge <= 55 &&
                         std::fabs( p.x1 ) + ( p.shape == WeatherSymbol::Line ? edge : 0 ) <= 55 && std::fabs( p.y1 ) <= 55;
            }
            check( "symbol: in its box", inside, 1 );
        }
    }

    check( "four answers given", argc, 5 );
    if ( argc == 5 ) {
        testSea( argv[2], argv[3] );
        testAir( argv[4] );
    }

    printf( "Weather: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
