// Host test of the radio part: main/Radio.cpp (day and night, long wave) and main/FMbassy.cpp (the FM lists), with a cut of the
// real files for Turkey. Build and run: sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "Dates.h"
#include "EiBi.h"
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

static bool has( const Radio::Heard *heard, int count, int khz, Radio::Country country )
{
    for ( int i = 0; i < count; ++i ) {
        if ( heard[i].khz == khz && heard[i].country == country ) {
            return true;
        }
    }
    return false;
}

static void testMedium()
{
    const Astronomy::Observer istanbul = { 41.01, 28.98 };
    const int64_t midnight = Dates::dayNumber( 2026, 12, 31 ) * 86400LL;
    Radio::Heard heard[Radio::MostMedium] = {};
    // 18:30 UTC, night.
    int count = Radio::mediumWave( midnight + 18 * 3600 + 1800, istanbul, heard, Radio::MostMedium );
    check( has( heard, count, 1521, Radio::China ), "China at night" );
    check( has( heard, count, 1413, Radio::Moldova ) && has( heard, count, 639, Radio::Cyprus ) && has( heard, count, 702, Radio::Iran ), "the near strong ones" );
    check( !has( heard, count, 1413, Radio::Oman ) && !has( heard, count, 639, Radio::Iran ) && !has( heard, count, 630, Radio::Turkey ), "the farther one of a frequency, the day's" );
    for ( int i = 0; i < count; ++i ) {
        check( heard[i].km <= 5000 && ( i == 0 || heard[i].km >= heard[i - 1].km ), "by distance" );
        for ( int j = 0; j < i; ++j ) {
            check( heard[i].khz != heard[j].khz, "a frequency once" );
        }
        if ( heard[i].khz == 1521 ) {
            check( std::abs( heard[i].km - 4655 ) < 15 && heard[i].wind == 1, "how far and where" );
        }
    }
    // Past midnight UTC in the hours of 18:00 to 05:00.
    count = Radio::mediumWave( midnight + 3 * 3600, istanbul, heard, Radio::MostMedium );
    check( has( heard, count, 1413, Radio::Moldova ) && !has( heard, count, 1521, Radio::China ), "hours over midnight" );
    // Noon in Konya: only near ones.
    count = Radio::mediumWave( midnight + 9 * 3600, { 37.87, 32.48 }, heard, Radio::MostMedium );
    check( count >= 2 && has( heard, count, 630, Radio::Turkey ) && has( heard, count, 891, Radio::Turkey ) && heard[count - 1].km <= 700, "by day along the ground" );
    count = Radio::mediumWave( midnight + 5 * 3600, { 41.9, -87.6 }, heard, Radio::MostMedium );
    check( count > 15 && heard[0].country == Radio::UnitedStates, "Chicago at night" );
    check( Radio::mediumWave( midnight + 18 * 3600, istanbul, heard, 3 ) == 3 && heard[2].km >= heard[1].km, "no more than asked for" );
}

static void testShort( const std::string &schedule )
{
    const int64_t winter = Dates::dayNumber( 2026, 12, 31 ) * 86400LL;
    char url[64];
    EiBi::url( EiBi::season( winter ), url, sizeof( url ) );
    check( strcmp( url, "http://www.eibispace.de/dx/sked-b26.csv" ) == 0, "winter" );
    check( EiBi::season( Dates::dayNumber( 2027, 3, 27 ) * 86400LL ) == 2026 * 2 + 1 && EiBi::season( Dates::dayNumber( 2027, 3, 28 ) * 86400LL ) == 2027 * 2, "to the last Sunday of March" );
    check( EiBi::season( Dates::dayNumber( 2027, 10, 30 ) * 86400LL ) == 2027 * 2 && EiBi::season( Dates::dayNumber( 2027, 10, 31 ) * 86400LL ) == 2027 * 2 + 1, "to the last Sunday of October" );
    EiBi::url( 2027 * 2, url, sizeof( url ) );
    check( strstr( url, "sked-a27.csv" ) != nullptr, "summer" );

    check( EiBi::days( "" ) == 0x7F && EiBi::days( "Mo-Fr" ) == 0x1F && EiBi::days( "Sa-Mo" ) == 0x61 && EiBi::days( "Tu,Th" ) == 0x0A, "days" );
    check( EiBi::days( "SaSu" ) == 0x60 && EiBi::days( "156" ) == 0x31 && EiBi::days( "Su" ) == 0x40, "other forms of days" );
    check( EiBi::days( "24Dec" ) == 0 && EiBi::days( "1.Sa" ) == 0 && EiBi::days( "irr" ) == 0 && EiBi::days( "Mo-" ) == 0 && EiBi::days( "M" ) == 0 && EiBi::days( "3Nov" ) == 0, "what is not regular" );

    static ShortList list;
    for ( int piece = 1; piece < 400; piece += 133 ) {
        list = {};
        EiBi reader( list, { 41.01, 28.98 } );
        feed( reader, schedule, piece );
        check( reader.any() && list.rowCount > 20 && list.nameCount > 5, "the season's list" );
        bool vietnam = false;
        for ( int i = 0; i < list.rowCount; ++i ) {
            const ShortList::Row &row = list.rows[i];
            check( row.khz >= 2300 && row.khz <= 26100 && row.days != 0 && row.from < 1440 && row.to <= 1440 && row.name < list.nameCount && row.language[0] != '-', "a row" );
            vietnam = vietnam || strcmp( list.names[row.name], "Voice of Vietnam" ) == 0;
        }
        check( vietnam, "a station's name" );
    }
    list.takenAt = 1;
    list.latitude = 410;
    list.longitude = 290;
    check( list.servesPlace( 399, 300 ) && !list.servesPlace( 391, 342 ), "the same part of the world" );

    // Hours in one, a jammer, a ship, a date, the other side of the world, letters with marks, no line break at the end.
    list = {};
    EiBi made( list, { 41.01, 28.98 } );
    feed( made, "kHz:75;Time(UTC):93;Days:59;ITU:49;Station:201;Lng:49;Target:62;Remarks:135;P:35;Start:60;Stop:60;\r\n"
                "5900;1700-1800;;CHN;China Radio Int.;TU;ME;;1;;;\r\n5900;1800-1900;;CHN;China Radio Int.;TU;ME;;1;;;\r\n"
                "5900;1900-2000;;CHN;China Radio Int.;E;ME;;1;;;\r\n6000;1700-1800;;CHN;Chinese Jammer;M;ME;;1;;;\r\n"
                "8812;0000-2400;;TUR;TAH Turk Radio;E;ME;;1;;;\r\n6100;1700-1800;24Dec;D;R. X;D;Eu;;6;;;\r\n6100;1700-1800;;D;R. Y;D;Eu;;8;;;\r\n"
                "6100;1700-1800;;AUS;R. Z;E;Oc;;1;;;\r\n7205.5;2300-0100;Sa;D;R. \"M\xFCnchen\";D,E;Eu;;1;;;\r\n6200;1700-1861;;D;R. T;D;Eu;;1;;;\r\n"
                "6250;0000-2400;;HOL;R. Hobby;NL;Eu;n;0;;\r\n7210;0000-2400;;D;R. X DIGITAL;D;Eu;;1;;;\r\n"
                "9500;0000-2400;;D;R. All;;Eu;;0", 3 );
    check( list.rowCount == 4 && list.nameCount == 3, "which are kept" );
    static ShortList abroad;
    EiBi dutch( abroad, { 41.01, 28.98 } );
    feed( dutch, "kHz:75;Time(UTC):93;Days:59;ITU:49;Station:201;Lng:49;Target:62;Remarks:135;P:35;\n"
                 "7315;0430-0500;;HOL;Radio Dabanga;AR;ME;/CVA;1;\n7315;0500-0530;;HOL;R. Hobby;AR;ME;n;1;\n", 7 );
    check( abroad.rowCount == 1 && strcmp( abroad.names[0], "Radio Dabanga" ) == 0, "a small country's station through a transmitter abroad" );
    check( list.rows[0].from == 17 * 60 && list.rows[0].to == 19 * 60 && strcmp( list.rows[0].language, "TU" ) == 0 && strcmp( list.rows[1].language, "E" ) == 0, "hours in one" );
    check( strcmp( list.names[1], "R. \"Munchen\"" ) == 0 || strcmp( list.names[1], "R. \"München\"" ) == 0, "marks" );
    check( list.rows[2].khz == 7206 && strcmp( list.rows[2].language, "D" ) == 0, "half a kHz, the first language" );
    uint16_t rows[8];
    const int64_t saturday = Dates::dayNumber( 2027, 1, 2 ) * 86400LL;
    check( Radio::shortWave( saturday + 18 * 3600, true, list, rows, 8 ) == 2 && rows[0] == 0 && rows[1] == 3, "on the air at 18:00" );
    check( Radio::shortWave( saturday + 23 * 3600 + 1800, true, list, rows, 8 ) == 2 && rows[0] == 2, "on Saturday night" );
    check( Radio::shortWave( saturday + 86400 + 1800, true, list, rows, 8 ) == 2, "past midnight" );
    check( Radio::shortWave( saturday + 1800, true, list, rows, 8 ) == 1 && Radio::shortWave( saturday + 86400 + 23 * 3600 + 1800, true, list, rows, 8 ) == 1, "not a day before or after" );
    check( Radio::shortWave( saturday + 18 * 3600, false, list, rows, 8 ) == 0 && Radio::shortWave( saturday + 18 * 3600, true, list, rows, 1 ) == 1, "by day, no more than asked for" );

    // More than fit.
    std::string many = "kHz:75;Time(UTC):93;Days:59;Station:201;Lng:49;Target:62;P:35;\n";
    for ( int i = 0; i < 1500; ++i ) {
        many += "5900;" + std::string( i % 2 == 0 ? "1000-1100" : "1200-1300" ) + ";;S" + std::to_string( i % 100 ) + "x;" + char( 'A' + i / 100 ) + ";Eu;1;\n";
    }
    for ( int i = 0; i < 200; ++i ) {
        many += "5905;1000-1100;;N" + std::to_string( i ) + ";E;Eu;1;\n";
    }
    EiBi full( list, { 41.01, 28.98 } );
    feed( full, many, 100 );
    check( list.rowCount == ShortList::MaxRows && list.nameCount <= ShortList::MaxNames, "a full list" );
}

int main( int argc, char **argv )
{
    if ( argc < 4 ) {
        printf( "FAIL no files\n" );
        return 1;
    }
    testLists( load( argv[1] ), load( argv[2] ) );
    testAreas();
    testWaves();
    testMedium();
    testShort( load( argv[3] ) );
    printf( "Radio: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
