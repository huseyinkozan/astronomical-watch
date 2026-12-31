// Host test of the radio part: main/Radio.cpp (day and night, long wave) and main/FMbassy.cpp (the FM lists), with a cut of the
// real files for Turkey. Build and run: sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "Dates.h"
#include "FMbassy.h"
#include "Radio.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( bool ok, const char *what )
{
    ++s_checks;
    if ( !ok ) {
        ++s_failures;
        printf( "FAIL %s\n", what );
    }
}

static std::string load( const char *name )
{
    std::string text;
    FILE *file = fopen( name, "rb" );
    char part[4096];
    size_t length = 0;
    while ( file != nullptr && ( length = fread( part, 1, sizeof( part ), file ) ) > 0 ) {
        text.append( part, length );
    }
    if ( file != nullptr ) {
        fclose( file );
    }
    return text;
}

static void feed( CsvReader &reader, const std::string &text, int piece )
{
    for ( size_t i = 0; i < text.size(); i += piece ) {
        reader.feed( text.data() + i, static_cast<int>( text.size() - i < static_cast<size_t>( piece ) ? text.size() - i : piece ) );
    }
    reader.finish();
}

static void testLists( const std::string &transmitters, const std::string &stations )
{
    const Astronomy::Observer sivas = { 39.75, 37.02 };
    for ( int piece = 1; piece < 300; piece += 37 ) {
        static FmList list;
        static FMbassy::Found found;
        FMbassy::Transmitters first( list, found, sivas );
        feed( first, transmitters, piece );
        check( first.any() && list.count >= 12, "Sivas has its stations" );
        FMbassy::Stations second( list, found );
        feed( second, stations, piece );
        FMbassy::sort( list );
        bool trt = false;
        for ( int i = 0; i < list.count; ++i ) {
            check( i == 0 || list.stations[i].frequency > list.stations[i - 1].frequency, "by frequency, each once" );
            trt = trt || ( list.stations[i].frequency == 9040 && strcmp( list.stations[i].name, "TRT Radyo 3" ) == 0 );
        }
        check( trt, "TRT Radyo 3 on 90.4 MHz" );
    }

    // Two on one frequency, quotes, a finished one, a weak one, one far away, no line break at the end.
    static FmList list;
    static FMbassy::Found found;
    FMbassy::Transmitters made( list, found, sivas );
    feed( made, "lon,lat,freq_khz,station,until,erp_kw\n37.1,39.8,100000,aa-1,,\n37.02,39.75,100000,aa-2,,1.5\n37.02,39.75,101000,aa-3,2026-01-01,\n"
                "37.02,39.75,102000,aa-4,,0.004\n30,40,103000,aa-5,,\n,,104000,aa-6,,\n37.02,39.75,\"105000\",aa-7,,", 5 );
    check( list.count == 2 && strcmp( found.ids[0], "aa-2" ) == 0 && list.stations[1].frequency == 10500, "which are kept" );
    FMbassy::Stations names( list, found );
    feed( names, "id,name,name_latin\naa-2,\"Radio \"\"Uno\"\", M\xC3\xA9xico\",\naa-7,\xE3\x82\xA8\xE3\x83\x95,FM Ishikawa\n", 7 );
    check( strcmp( list.stations[0].name, "Radio \"Uno\", Mexico" ) == 0, "quotes and marks" );
    check( strcmp( list.stations[1].name, "FM Ishikawa" ) == 0, "the Latin name" );

    // More than fit: the nearest stay.
    std::string many = "station,freq_khz,lat,lon\n";
    for ( int i = 0; i < 200; ++i ) {
        char row[64];
        snprintf( row, sizeof( row ), "x-%d,%d,%.4f,37.02\n", i, 87500 + i * 100, 39.75 + ( 199 - i ) * 0.001 );
        many += row;
    }
    FMbassy::Transmitters full( list, found, sivas );
    feed( full, many, 100 );
    bool nearest = list.count == FmList::MaxCount;
    for ( int i = 0; i < list.count; ++i ) {
        nearest = nearest && list.stations[i].frequency >= 8750 + 80 * 10;
    }
    check( nearest, "a full list keeps the nearest" );
}

static void testAreas()
{
    char url[128];
    check( FMbassy::transmittersUrl( FMbassy::area( "tr" ), url, sizeof( url ) ) && strstr( url, "/data/tr/fm.csv" ) != nullptr, "a country's file" );
    check( FMbassy::stationsUrl( FMbassy::area( "usca" ), url, sizeof( url ) ) && strstr( url, "/data/us/stations-ca.csv" ) != nullptr, "a state's file" );
    check( FMbassy::isArea( FMbassy::area( "zz" ) ) && !FMbassy::isArea( 0 ) && !FMbassy::isArea( 5 ) && !FMbassy::isArea( 27 * 28 ) &&
               !FMbassy::isArea( -3 ) && !FMbassy::isArea( 2000 ), "what is no area" );
    check( FMbassy::area( "zzzz" ) == 531440, "the highest one" );
    char text[24];
    check( FMbassy::toWatchLetters( "Işık Şöför Ğ", text, sizeof( text ) ) && strcmp( text, "Işık Şöför Ğ" ) == 0, "Turkish letters stay" );
    check( FMbassy::toWatchLetters( "Łódź Ñandú Øst", text, sizeof( text ) ) && strcmp( text, "Lodz Nandu Ost" ) == 0, "others lose their marks" );
    check( !FMbassy::toWatchLetters( "Радио 7", text, sizeof( text ) ) && strcmp( text, " 7" ) == 0, "others are left out" );
    char small[5];
    FMbassy::toWatchLetters( "abcş", small, sizeof( small ) );
    check( strcmp( small, "abc" ) == 0, "no half letter" );
}

static void testWaves()
{
    const Astronomy::Observer istanbul = { 41.01, 28.98 };
    // 2026-12-31, 21:00 and 12:00 in Istanbul.
    const int64_t midnight = Dates::dayNumber( 2026, 12, 31 ) * 86400LL - 3 * 3600;
    Radio::Heard heard[5] = {};
    check( Radio::longWave( midnight + 21 * 3600, istanbul, heard, 5 ) == 4, "four in reach" );
    const Radio::Country order[] = { Radio::Romania, Radio::Poland, Radio::Algeria, Radio::Morocco };
    const int km[] = { 595, 1561, 2341, 2860 };
    const int winds[] = { 7, 7, 6, 6 };
    for ( int i = 0; i < 4; ++i ) {
        check( heard[i].country == order[i] && std::abs( heard[i].km - km[i] ) < 5 && heard[i].wind == winds[i] && heard[i].now, "by distance, all at night" );
    }
    Radio::longWave( midnight + 12 * 3600, istanbul, heard, 5 );
    check( heard[0].now && !heard[1].now && !heard[2].now && !heard[3].now, "only the near one by day" );
    check( Radio::longWave( midnight, istanbul, heard, 2 ) == 2 && heard[1].country == Radio::Poland, "no more than asked for" );
    check( Radio::longWave( midnight, { -33.9, 151.2 }, heard, 5 ) == 0, "none in Sydney" );

    // The night ends when the Sun is 6 degrees below the horizon.
    int64_t end = 0;
    check( Radio::isNight( midnight, istanbul ) && Radio::nextChange( midnight, istanbul, end ), "a night that ends" );
    check( std::fabs( Astronomy::sunPosition( end, istanbul ).altitude + 6 ) < 0.2 && end > midnight + 7 * 3600 && end < midnight + 9 * 3600, "at dawn" );
    check( !Radio::nextChange( midnight, { 85, 0 }, end ) && Radio::isNight( midnight, { 85, 0 } ), "a night without an end" );
    for ( int i = 1; i < Radio::BandCount; ++i ) {
        check( Radio::band( i ).metres < Radio::band( i - 1 ).metres && Radio::band( i ).from > Radio::band( i - 1 ).to, "bands in order" );
    }
}

int main( int argc, char **argv )
{
    if ( argc < 3 ) {
        printf( "FAIL no files\n" );
        return 1;
    }
    testLists( load( argv[1] ), load( argv[2] ) );
    testAreas();
    testWaves();
    printf( "Radio: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
