#include "FMbassy.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Angles.h"

namespace {

const char *const s_transmitterColumns[] = { "station", "freq_khz", "lat", "lon", "until", "erp_kw" };
const char *const s_stationColumns[] = { "id", "name", "name_latin" };
const double s_weakest = 0.05;  // kW, where the power is known: below it a transmitter serves a few streets

// U+00C0 to U+017F without their marks.
const char s_plain[] =
    "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo-ouuuuyty"
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";

int letters( int area, char *out )
{
    int count = 0;
    char backwards[5];
    while ( area > 0 && count < 5 ) {
        const int digit = area % 27;
        if ( digit == 0 ) {
            return 0;
        }
        backwards[count++] = static_cast<char>( 'a' + digit - 1 );
        area /= 27;
    }
    for ( int i = 0; i < count; ++i ) {
        out[i] = backwards[count - 1 - i];
    }
    return count == 2 || count == 4 ? count : 0;
}

bool url( int area, const char *file, char *out, size_t size )
{
    char name[5];
    const int count = letters( area, name );
    if ( count == 0 ) {
        return false;
    }
    const int length = snprintf( out, size, "https://raw.githubusercontent.com/cariacou/FMbassy/HEAD/data/%.2s/%s%s%.*s.csv", name, file,
                                 count == 4 ? "-" : "", count - 2, name + 2 );
    return length > 0 && static_cast<size_t>( length ) < size;
}

double kmBetween( const Astronomy::Observer &from, double latitude, double longitude )
{
    const double a = Angles::toRadians( from.latitude );
    const double b = Angles::toRadians( latitude );
    const double cosine = std::sin( a ) * std::sin( b ) + std::cos( a ) * std::cos( b ) * std::cos( Angles::toRadians( longitude - from.longitude ) );
    return 6371 * std::acos( std::fmax( -1.0, std::fmin( 1.0, cosine ) ) );
}

bool numberOf( const char *text, double &value )
{
    char *end = nullptr;
    value = strtod( text, &end );
    return end != text && *end == '\0' && std::isfinite( value );
}

bool before( const FmList::Station &a, const FmList::Station &b )
{
    return a.frequency < b.frequency;
}

}  // namespace

int FMbassy::area( const char *letters )
{
    int value = 0;
    for ( int i = 0; letters[i] != '\0' && i < 4; ++i ) {
        value = value * 27 + letters[i] - 'a' + 1;
    }
    return value;
}

bool FMbassy::isArea( int area )
{
    char name[5];
    return letters( area, name ) > 0;
}

bool FMbassy::transmittersUrl( int area, char *out, size_t size )
{
    return url( area, "fm", out, size );
}

bool FMbassy::stationsUrl( int area, char *out, size_t size )
{
    return url( area, "stations", out, size );
}

FMbassy::Transmitters::Transmitters( FmList &list, Found &found, const Astronomy::Observer &observer )
    : CsvReader( s_transmitterColumns, 6 ), m_list( list ), m_found( found ), m_observer( observer )
{
    m_list.count = 0;
}

bool FMbassy::Transmitters::any() const
{
    return m_any;
}

void FMbassy::Transmitters::onRow( const char ( *cells )[CellSize] )
{
    double khz = 0;
    double latitude = 0;
    double longitude = 0;
    double power = 0;
    const bool placed = numberOf( cells[1], khz ) && numberOf( cells[2], latitude ) && numberOf( cells[3], longitude );
    // Rows without a frequency or a place name codes of stations only; one with an end is off the air.
    if ( !placed || khz < 64000 || khz > 109000 || cells[4][0] != '\0' ) {
        return;
    }
    m_any = true;
    const double km = kmBetween( m_observer, latitude, longitude );
    if ( km > FmList::RadiusKm || strlen( cells[0] ) >= Found::IdSize || ( numberOf( cells[5], power ) && power < s_weakest ) ) {
        return;
    }
    // Of two on one frequency the nearer is heard; a full list keeps the nearest.
    const uint16_t frequency = static_cast<uint16_t>( std::lround( khz / 10 ) );
    int place = m_list.count;
    int farthest = 0;
    for ( int i = 0; i < m_list.count; ++i ) {
        place = m_list.stations[i].frequency == frequency ? i : place;
        farthest = m_found.km[i] > m_found.km[farthest] ? i : farthest;
    }
    if ( place == FmList::MaxCount ) {
        place = farthest;
    }
    if ( place < m_list.count && km >= m_found.km[place] ) {
        return;
    }
    m_list.count += place == m_list.count ? 1 : 0;
    m_list.stations[place].frequency = frequency;
    m_list.stations[place].name[0] = '\0';
    m_found.km[place] = static_cast<float>( km );
    snprintf( m_found.ids[place], sizeof( m_found.ids[place] ), "%s", cells[0] );
}

FMbassy::Stations::Stations( FmList &list, const Found &found )
    : CsvReader( s_stationColumns, 3 ), m_list( list ), m_found( found )
{
}

bool FMbassy::Stations::any() const
{
    return m_any;
}

void FMbassy::Stations::onRow( const char ( *cells )[CellSize] )
{
    m_any = m_any || ( cells[0][0] != '\0' && cells[1][0] != '\0' );
    for ( int i = 0; i < m_list.count; ++i ) {
        if ( strcmp( m_found.ids[i], cells[0] ) == 0 ) {
            char *name = m_list.stations[i].name;
            if ( !toWatchLetters( cells[1], name, FmList::NameSize ) && cells[2][0] != '\0' ) {
                toWatchLetters( cells[2], name, FmList::NameSize );
            }
        }
    }
}

void FMbassy::sort( FmList &list )
{
    std::sort( list.stations, list.stations + list.count, before );
}

bool FMbassy::toWatchLetters( const char *text, char *out, size_t size )
{
    static const char *const s_turkish = "ÇçĞğİıÖöŞşÜü";
    size_t length = 0;
    bool whole = true;
    const unsigned char *in = reinterpret_cast<const unsigned char *>( text );
    while ( *in != 0 ) {
        char letter[3] = { static_cast<char>( *in ), '\0', '\0' };
        if ( *in >= 0x20 && *in < 0x7F ) {
            ++in;
        } else if ( *in >= 0xC3 && *in <= 0xC5 && ( in[1] & 0xC0 ) == 0x80 ) {
            letter[1] = static_cast<char>( in[1] );
            if ( strstr( s_turkish, letter ) == nullptr ) {
                letter[0] = s_plain[( *in - 0xC3 ) * 64 + ( in[1] & 0x3F )];
                letter[1] = '\0';
            }
            in += 2;
        } else {
            whole = false;
            ++in;
            while ( ( *in & 0xC0 ) == 0x80 ) {
                ++in;
            }
            continue;
        }
        const size_t bytes = strlen( letter );
        if ( length + bytes >= size ) {
            break;
        }
        memcpy( out + length, letter, bytes );
        length += bytes;
    }
    out[length] = '\0';
    return whole;
}
