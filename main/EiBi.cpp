#include "EiBi.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"
#include "FMbassy.h"
#include "Radio.h"

namespace {

// As the file's first row, which has a column's width after each name.
const char *const s_columns[] = { "kHz", "Time(UTC)", "Days", "ITU", "Station", "Lng", "Target", "Remarks", "P" };

enum Column
{
    Khz,
    Time,
    Days,
    Country,
    Station,
    Lng,
    Target,
    Remarks,
    Persistence,
    ColumnCount
};

// The broadcasters' bands, a little wider than the official ones: what is outside of them are ships, aircraft and time signals.
const uint16_t s_bands[][2] = { { 2300, 2500 },   { 3200, 3400 },   { 3900, 4000 },   { 4750, 5060 },   { 5730, 6295 },   { 7200, 7600 },   { 9250, 9900 },
                                { 11500, 12160 }, { 13570, 13870 }, { 15030, 15800 }, { 17480, 17900 }, { 18900, 19020 }, { 21450, 21850 }, { 25670, 26100 } };

// EiBi's codes of areas and of the countries that broadcast most: a circle around each, our own estimate.
struct Area
{
    const char *code;
    int8_t latitude;
    int16_t longitude;
    int16_t km;
};
const Area s_areas[] = {
    { "Eu", 50, 15, 2800 },    { "WEu", 48, 2, 1300 },    { "CEu", 49, 14, 900 },    { "EEu", 52, 33, 1700 },   { "SEu", 41, 16, 1700 },
    { "SEE", 43, 24, 1100 },   { "NEu", 62, 16, 1500 },   { "ME", 31, 43, 2300 },    { "Cau", 42, 45, 900 },    { "CAs", 43, 66, 1800 },
    { "SAs", 23, 78, 2200 },   { "In", 22, 79, 2000 },    { "NIn", 28, 78, 1100 },   { "SIn", 13, 78, 1000 },   { "SEA", 8, 108, 2800 },
    { "FE", 37, 117, 3000 },   { "As", 35, 90, 5000 },    { "Sib", 60, 100, 3000 },  { "Tib", 31, 89, 1100 },   { "CIS", 55, 60, 3500 },
    { "Af", 3, 20, 4300 },     { "NAf", 29, 10, 2600 },   { "WAf", 11, -3, 2300 },   { "CAf", 1, 20, 1900 },    { "EAf", 4, 38, 2100 },
    { "SAf", -25, 25, 2000 },  { "Am", 10, -85, 7500 },   { "NAm", 43, -98, 3300 },  { "ENA", 40, -78, 1800 },  { "CNA", 40, -95, 1500 },
    { "WNA", 42, -117, 1800 }, { "CAm", 15, -90, 1600 },  { "Car", 19, -73, 1700 },  { "LAm", -8, -65, 5000 },  { "SAm", -15, -60, 3500 },
    { "Oc", -20, 155, 4500 },  { "CHN", 35, 104, 2500 },  { "INS", -3, 117, 2500 },  { "AFG", 34, 66, 800 },    { "KRE", 40, 127, 500 },
    { "IRN", 32, 54, 1100 },   { "TWN", 24, 121, 400 },   { "B", -11, -53, 2300 },   { "PHL", 12, 123, 1000 },  { "J", 37, 138, 1100 },
    { "RUS", 56, 45, 2500 },   { "MNG", 47, 104, 1200 },  { "PRU", -9, -75, 1100 },  { "CUB", 22, -79, 700 },   { "ETH", 9, 40, 800 },
    { "AUS", -26, 134, 2300 }, { "TUR", 39, 35, 900 },    { "UKR", 49, 32, 800 },    { "IND", 22, 79, 2000 },   { "PAK", 30, 70, 1000 },
};

bool reaches( const char *target, const Astronomy::Observer &observer )
{
    for ( size_t i = 0; i < sizeof( s_areas ) / sizeof( s_areas[0] ); ++i ) {
        const Area &area = s_areas[i];
        if ( strcmp( area.code, target ) == 0 ) {
            int wind = 0;
            return Radio::distance( observer, { static_cast<double>( area.latitude ), static_cast<double>( area.longitude ) }, wind ) <= area.km;
        }
    }
    return false;
}

// Countries whose own transmitters are all small ones, of hobby and pirate stations: day and night on many frequencies, heard nearby only.
const char *const s_small[] = { "HOL", "FIN", "DNK", "NOR", "BEL" };

// `remarks` starts with "/" for a transmitter abroad.
bool isSmall( const char *country, const char *remarks )
{
    for ( size_t i = 0; i < sizeof( s_small ) / sizeof( s_small[0] ); ++i ) {
        if ( strcmp( country, s_small[i] ) == 0 ) {
            return remarks[0] != '/';
        }
    }
    return false;
}

bool isBroadcast( double khz )
{
    for ( size_t i = 0; i < sizeof( s_bands ) / sizeof( s_bands[0] ); ++i ) {
        if ( khz >= s_bands[i][0] && khz <= s_bands[i][1] ) {
            return true;
        }
    }
    return false;
}

// "1830-0100".
bool times( const char *text, int &from, int &to )
{
    if ( strlen( text ) != 9 || text[4] != '-' ) {
        return false;
    }
    for ( int i = 0; i < 9; ++i ) {
        if ( i != 4 && ( text[i] < '0' || text[i] > '9' ) ) {
            return false;
        }
    }
    const int start = atoi( text );
    const int end = atoi( text + 5 );
    from = start / 100 * 60 + start % 100;
    to = end / 100 * 60 + end % 100;
    return start % 100 < 60 && end % 100 < 60 && from < 1440 && to <= 1440 && from != to;
}

// The file is in Latin-1.
void toUtf8( const char *text, char *out, size_t size )
{
    size_t length = 0;
    for ( ; *text != '\0' && length + 2 < size; ++text ) {
        const unsigned char c = static_cast<unsigned char>( *text );
        if ( c >= 0x80 ) {
            out[length++] = static_cast<char>( 0xC0 | c >> 6 );
            out[length++] = static_cast<char>( 0x80 | ( c & 0x3F ) );
        } else {
            out[length++] = *text;
        }
    }
    out[length] = '\0';
}

int dayOf( const char *text )
{
    static const char *const s_days = "MoTuWeThFrSaSu";
    for ( int i = 0; i < 7; ++i ) {
        if ( strncmp( text, s_days + i * 2, 2 ) == 0 ) {
            return i;
        }
    }
    return -1;
}

int lastSunday( int year, int month )
{
    const int last = Dates::dayNumber( year, month, 31 );
    return last - ( Dates::weekday( last ) + 1 ) % 7;
}

}  // namespace

int EiBi::season( int64_t now )
{
    const int day = static_cast<int>( now / 86400 );
    int year = 0;
    int month = 0;
    int date = 0;
    Dates::civil( day, year, month, date );
    if ( day < lastSunday( year, 3 ) ) {
        return year * 2 - 1;
    }
    return day < lastSunday( year, 10 ) ? year * 2 : year * 2 + 1;
}

void EiBi::url( int season, char *url, size_t size )
{
    snprintf( url, size, "http://www.eibispace.de/dx/sked-%c%02d.csv", season % 2 == 0 ? 'a' : 'b', season / 2 % 100 );
}

EiBi::EiBi( ShortList &list, const Astronomy::Observer &observer )
    : CsvReader( s_columns, ColumnCount, ';' ), m_list( list ), m_observer( observer )
{
    m_list.nameCount = 0;
    m_list.rowCount = 0;
}

bool EiBi::any() const
{
    return m_any;
}

uint8_t EiBi::days( const char *text )
{
    int bits = 0;
    if ( text[0] == '\0' ) {
        return 0x7F;
    }
    if ( text[0] >= '1' && text[0] <= '7' ) {
        for ( ; *text >= '1' && *text <= '7'; ++text ) {
            bits |= 1 << ( *text - '1' );
        }
        // "1.Sa" is the first Saturday, "3Nov" a date.
        return *text == '\0' ? static_cast<uint8_t>( bits ) : 0;
    }
    while ( *text != '\0' ) {
        const int first = dayOf( text );
        if ( first < 0 ) {
            return 0;
        }
        int last = first;
        text += 2;
        if ( *text == '-' ) {
            last = dayOf( text + 1 );
            if ( last < 0 ) {
                return 0;
            }
            text += 3;
        }
        for ( int day = first; day != last; day = ( day + 1 ) % 7 ) {
            bits |= 1 << day;
        }
        bits |= 1 << last;
        text += *text == ',' ? 1 : 0;
    }
    return static_cast<uint8_t>( bits );
}

int EiBi::nameOf( const char *text )
{
    char whole[CellSize * 2];
    char name[ShortList::NameSize];
    toUtf8( text, whole, sizeof( whole ) );
    FMbassy::toWatchLetters( whole, name, sizeof( name ) );
    for ( int i = m_list.nameCount - 1; i >= 0; --i ) {
        if ( strcmp( m_list.names[i], name ) == 0 ) {
            return i;
        }
    }
    if ( m_list.nameCount == ShortList::MaxNames ) {
        return -1;
    }
    memcpy( m_list.names[m_list.nameCount], name, sizeof( name ) );
    return m_list.nameCount++;
}

void EiBi::onRow( const char ( *cells )[CellSize] )
{
    int from = 0;
    int to = 0;
    if ( !times( cells[Time], from, to ) || cells[Station][0] == '\0' ) {
        return;
    }
    m_any = true;
    const double khz = atof( cells[Khz] );
    const uint8_t on = days( cells[Days] );
    // 6: a few days of the season only, 8: off the air, 9x: no broadcast; a language of "-": no speech; DIGITAL: not for an ordinary radio.
    const bool regular = cells[Persistence][0] >= '0' && cells[Persistence][0] <= '5' && cells[Persistence][1] == '\0';
    if ( !isBroadcast( khz ) || on == 0 || !regular || cells[Lng][0] == '-' || strstr( cells[Station], "Jammer" ) != nullptr ||
         strstr( cells[Station], "DIGITAL" ) != nullptr || isSmall( cells[Country], cells[Remarks] ) ||
         !reaches( cells[Target], m_observer ) ) {
        return;
    }
    ShortList::Row row = {};
    row.khz = static_cast<uint16_t>( std::lround( khz ) );
    row.from = static_cast<uint16_t>( from );
    row.to = static_cast<uint16_t>( to );
    row.days = on;
    // The first of several languages.
    for ( int i = 0; i < ShortList::LanguageSize - 1 && cells[Lng][i] != '\0' && cells[Lng][i] != ','; ++i ) {
        row.language[i] = cells[Lng][i];
    }
    const int name = nameOf( cells[Station] );
    if ( name < 0 ) {
        return;
    }
    row.name = static_cast<uint8_t>( name );
    // Many are listed hour by hour.
    for ( int i = m_list.rowCount - 1; i >= 0 && m_list.rows[i].khz == row.khz; --i ) {
        ShortList::Row &before = m_list.rows[i];
        if ( before.to == row.from && before.from < before.to && row.from < row.to && before.name == row.name && before.days == row.days &&
             memcmp( before.language, row.language, sizeof( row.language ) ) == 0 ) {
            before.to = row.to;
            return;
        }
    }
    if ( m_list.rowCount < ShortList::MaxRows ) {
        m_list.rows[m_list.rowCount++] = row;
    }
}

bool ShortList::servesPlace( int otherLatitude, int otherLongitude ) const
{
    int wind = 0;
    return takenAt != 0 && Radio::distance( { latitude / 10.0, longitude / 10.0 }, { otherLatitude / 10.0, otherLongitude / 10.0 }, wind ) < 300;
}
