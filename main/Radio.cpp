#include "Radio.h"

#include <cmath>

#include "Angles.h"

namespace {

const double s_night = Astronomy::SunCivil;  // the D layer goes soon after sunset

struct Transmitter
{
    uint16_t khz;
    Radio::Country country;
    Astronomy::Observer place;
};

// On the air in 2026 (docs/sources.md).
const Transmitter s_transmitters[] = {
    { 153, Radio::Romania, { 45.75, 25.61 } },   { 225, Radio::Poland, { 53.02, 18.26 } },    { 252, Radio::Algeria, { 36.57, 2.48 } },
    { 171, Radio::Morocco, { 34.97, -2.92 } },   { 164, Radio::Mongolia, { 47.80, 107.18 } }, { 209, Radio::Mongolia, { 48.00, 114.45 } },
    { 209, Radio::Mongolia, { 48.96, 89.97 } },  { 209, Radio::Mongolia, { 43.53, 104.41 } }, { 227, Radio::Mongolia, { 46.32, 96.26 } },
};
const int s_transmitterCount = sizeof( s_transmitters ) / sizeof( s_transmitters[0] );

const Radio::Band s_bands[Radio::BandCount] = { { 49, 5900, 6200, true },   { 41, 7200, 7450, true },    { 31, 9400, 9900, true },
                                                { 25, 11600, 12100, false }, { 19, 15100, 15800, false }, { 16, 17480, 17900, false } };

struct Strong
{
    uint16_t khz;
    Radio::Country country;
    const char *name;
    const char *language;
    float latitude;
    float longitude;
    uint16_t kw;
    uint16_t from;  // UTC, hours and minutes
    uint16_t to;
};

// Strong medium wave stations, winter of 2026/27 (docs/sources.md); only those whose hours are known. A station with several
// languages has a row for each longer part of its day.
const Strong s_strong[] = {
    { 630, Radio::Turkey, "Mersin", "TU", 36.80f, 34.63f, 300, 700, 1300 },
    { 891, Radio::Turkey, "Antalya", "TU", 36.90f, 30.70f, 300, 700, 1305 },
    { 927, Radio::Turkey, "İzmir", "TU", 38.42f, 27.14f, 100, 700, 1300 },
    { 954, Radio::Turkey, "Trabzon", "TU", 41.00f, 39.72f, 300, 700, 1300 },
    { 1062, Radio::Turkey, "Diyarbakır", "TU", 37.91f, 40.24f, 300, 700, 1300 },
    { 558, Radio::Romania, nullptr, "RO", 45.05f, 23.28f, 100, 400, 2000 },
    { 756, Radio::Romania, nullptr, "RO", 45.69f, 21.78f, 100, 400, 2000 },
    { 855, Radio::Romania, nullptr, "RO", 44.68f, 26.08f, 100, 400, 2000 },
    { 1179, Radio::Romania, nullptr, "RO", 46.75f, 26.68f, 100, 400, 2000 },
    { 540, Radio::Hungary, nullptr, "HU", 46.83f, 19.02f, 2000, 325, 2130 },
    { 999, Radio::Moldova, nullptr, "R", 47.28f, 29.40f, 1000, 1100, 1500 },
    { 1413, Radio::Moldova, nullptr, "R", 47.28f, 29.40f, 500, 1800, 500 },
    { 1386, Radio::Lithuania, nullptr, "R", 55.70f, 24.98f, 75, 1830, 2130 },
    { 1386, Radio::Lithuania, nullptr, "UK", 55.70f, 24.98f, 75, 2130, 330 },
    { 909, Radio::UnitedKingdom, nullptr, "E", 51.73f, -0.18f, 150, 0, 2400 },
    { 1053, Radio::UnitedKingdom, nullptr, "E", 52.30f, -2.11f, 150, 0, 2400 },
    { 639, Radio::Cyprus, nullptr, "A", 34.62f, 33.00f, 250, 700, 730 },
    { 639, Radio::Cyprus, nullptr, "A", 34.62f, 33.00f, 250, 1300, 1430 },
    { 639, Radio::Cyprus, nullptr, "E", 34.62f, 33.00f, 250, 1430, 1700 },
    { 639, Radio::Cyprus, nullptr, "A", 34.62f, 33.00f, 250, 1800, 1930 },
    { 864, Radio::Armenia, nullptr, "FS", 40.42f, 45.20f, 1000, 2000, 2300 },
    { 1350, Radio::Armenia, nullptr, "A", 40.42f, 45.20f, 1000, 1800, 2000 },
    { 1377, Radio::Armenia, nullptr, "FS", 40.42f, 45.20f, 1000, 1800, 2015 },
    { 576, Radio::Iran, nullptr, "A", 30.62f, 49.20f, 300, 0, 2400 },
    { 612, Radio::Iran, nullptr, "A", 34.45f, 45.62f, 300, 420, 1620 },
    { 639, Radio::Iran, nullptr, "KU", 37.30f, 46.05f, 100, 1320, 1620 },
    { 639, Radio::Iran, nullptr, "TU", 37.30f, 46.05f, 100, 1820, 1920 },
    { 702, Radio::Iran, nullptr, "AZ", 37.40f, 50.02f, 500, 320, 1020 },
    { 702, Radio::Iran, nullptr, "AZ", 37.40f, 50.02f, 500, 1120, 1520 },
    { 702, Radio::Iran, nullptr, "TU", 37.40f, 50.02f, 500, 1820, 1920 },
    { 720, Radio::Iran, nullptr, "DR", 34.73f, 60.80f, 400, 220, 1520 },
    { 765, Radio::Iran, nullptr, "A", 25.48f, 60.53f, 600, 220, 1250 },
    { 1161, Radio::Iran, nullptr, "A", 34.45f, 45.62f, 300, 1620, 2020 },
    { 1449, Radio::Iran, nullptr, "TK", 36.90f, 54.07f, 400, 1420, 1820 },
    { 540, Radio::Kuwait, nullptr, "A", 29.15f, 47.77f, 600, 0, 2400 },
    { 1548, Radio::Kuwait, nullptr, "FS", 29.50f, 47.67f, 600, 0, 2400 },
    { 675, Radio::Qatar, nullptr, "A", 26.03f, 51.10f, 600, 0, 2400 },
    { 1242, Radio::Oman, nullptr, "A", 23.70f, 57.90f, 500, 0, 2400 },
    { 1413, Radio::Oman, nullptr, "E", 21.92f, 59.62f, 800, 1300, 1800 },
    { 864, Radio::Egypt, nullptr, "A", 30.75f, 31.13f, 500, 0, 2400 },
    { 630, Radio::Tunisia, nullptr, "A", 36.83f, 9.93f, 300, 0, 2400 },
    { 531, Radio::Algeria, nullptr, "A", 35.73f, 7.35f, 600, 0, 2400 },
    { 576, Radio::Algeria, nullptr, "A", 31.57f, -2.35f, 400, 0, 2400 },
    { 891, Radio::Algeria, nullptr, "A", 36.72f, 2.95f, 600, 0, 2400 },
    { 1296, Radio::Tajikistan, nullptr, "FS", 37.53f, 68.70f, 500, 1730, 2330 },
    { 1467, Radio::Kyrgyzstan, nullptr, "UR", 42.88f, 74.98f, 500, 1330, 1500 },
    { 1467, Radio::Kyrgyzstan, nullptr, "PS", 42.88f, 74.98f, 500, 1500, 1630 },
    { 882, Radio::SriLanka, nullptr, "HI", 7.98f, 79.80f, 400, 1445, 1700 },
    { 594, Radio::India, nullptr, "BE", 23.02f, 88.35f, 1000, 1545, 1830 },
    { 1071, Radio::India, nullptr, "UR", 31.32f, 75.30f, 300, 1545, 1930 },
    { 1521, Radio::China, nullptr, "R", 44.17f, 86.90f, 500, 1100, 200 },
    { 1422, Radio::China, nullptr, "HI", 39.35f, 75.77f, 600, 1300, 1700 },
    { 1188, Radio::China, nullptr, "E", 24.88f, 102.50f, 300, 1200, 1700 },
    { 1296, Radio::China, nullptr, "VN", 24.88f, 102.50f, 500, 1100, 1700 },
    { 1323, Radio::China, nullptr, "R", 46.72f, 131.21f, 500, 1100, 1600 },
    { 1044, Radio::China, nullptr, "J", 31.71f, 120.11f, 300, 1100, 1600 },
    { 972, Radio::Korea, nullptr, "K", 36.97f, 126.62f, 1500, 0, 2400 },
    { 1188, Radio::Korea, nullptr, "K", 37.22f, 126.56f, 100, 0, 2400 },
    { 594, Radio::Japan, "Tokyo", "J", 36.08f, 139.68f, 300, 0, 2400 },
    { 612, Radio::Japan, "Fukuoka", "J", 33.53f, 130.45f, 100, 0, 2400 },
    { 666, Radio::Japan, "Osaka", "J", 34.54f, 135.56f, 100, 0, 2400 },
    { 567, Radio::Japan, "Sapporo", "J", 43.11f, 141.55f, 100, 0, 2400 },
    { 1476, Radio::Benin, nullptr, "HA", 9.33f, 2.63f, 100, 1900, 2030 },
    { 1566, Radio::Benin, nullptr, "TWI", 9.33f, 2.63f, 100, 1916, 1946 },
    { 1170, Radio::Eswatini, nullptr, "SHO", -26.57f, 31.98f, 50, 1800, 1830 },
    { 800, Radio::Bonaire, nullptr, "S", 12.10f, -68.28f, 440, 1000, 1130 },
    { 800, Radio::Bonaire, nullptr, "S", 12.10f, -68.28f, 440, 0, 230 },
    { 650, Radio::UnitedStates, "WSM TN", "E", 36.00f, -86.79f, 50, 0, 2400 },
    { 660, Radio::UnitedStates, "WFAN NY", "E", 40.86f, -73.79f, 50, 0, 2400 },
    { 670, Radio::UnitedStates, "WSCR IL", "E", 42.04f, -87.87f, 50, 0, 2400 },
    { 680, Radio::UnitedStates, "KNBR CA", "E", 37.55f, -122.23f, 50, 0, 2400 },
    { 700, Radio::UnitedStates, "WLW OH", "E", 39.35f, -84.33f, 50, 0, 2400 },
    { 720, Radio::UnitedStates, "WGN IL", "E", 42.01f, -88.04f, 50, 0, 2400 },
    { 750, Radio::UnitedStates, "WSB GA", "E", 33.84f, -84.25f, 50, 0, 2400 },
    { 760, Radio::UnitedStates, "WJR MI", "E", 42.17f, -83.21f, 50, 0, 2400 },
    { 770, Radio::UnitedStates, "WABC NY", "E", 40.88f, -74.07f, 50, 0, 2400 },
    { 780, Radio::UnitedStates, "KKOH NV", "E", 39.68f, -119.80f, 50, 0, 2400 },
    { 820, Radio::UnitedStates, "WBAP TX", "E", 32.61f, -97.17f, 50, 0, 2400 },
    { 840, Radio::UnitedStates, "WHAS KY", "E", 38.26f, -85.43f, 50, 0, 2400 },
    { 850, Radio::UnitedStates, "KOA CO", "E", 39.51f, -104.77f, 50, 0, 2400 },
    { 870, Radio::UnitedStates, "WWL LA", "E", 29.84f, -90.13f, 50, 0, 2400 },
    { 890, Radio::UnitedStates, "WLS IL", "E", 41.56f, -87.85f, 50, 0, 2400 },
    { 1000, Radio::UnitedStates, "KNWN WA", "E", 47.46f, -122.44f, 50, 0, 2400 },
    { 1020, Radio::UnitedStates, "KDKA PA", "E", 40.56f, -79.95f, 50, 0, 2400 },
    { 1030, Radio::UnitedStates, "WBZ MA", "E", 42.28f, -70.88f, 50, 0, 2400 },
    { 1040, Radio::UnitedStates, "WHO IA", "E", 41.65f, -93.35f, 50, 0, 2400 },
    { 1070, Radio::UnitedStates, "KNX CA", "E", 33.86f, -118.35f, 50, 0, 2400 },
    { 1120, Radio::UnitedStates, "KMOX MO", "E", 38.72f, -90.06f, 50, 0, 2400 },
    { 1160, Radio::UnitedStates, "KSL UT", "E", 40.78f, -112.10f, 50, 0, 2400 },
    { 1200, Radio::UnitedStates, "WOAI TX", "E", 29.50f, -98.13f, 50, 0, 2400 },
    { 576, Radio::Australia, "Sydney", "E", -33.94f, 150.89f, 50, 0, 2400 },
    { 612, Radio::Australia, "Brisbane", "E", -27.31f, 153.01f, 50, 0, 2400 },
    { 774, Radio::Australia, "Melbourne", "E", -37.72f, 144.78f, 50, 0, 2400 },
    { 891, Radio::Australia, "Adelaide", "E", -35.10f, 138.52f, 50, 0, 2400 },
    { 558, Radio::Australia, "Wagin", "E", -33.34f, 117.09f, 50, 0, 2400 },
    { 630, Radio::Australia, "Townsville", "E", -19.51f, 147.34f, 50, 0, 2400 },
};
const int s_strongCount = sizeof( s_strong ) / sizeof( s_strong[0] );

// How far a transmitter of such a power is heard by day along the ground, and at night by way of the sky: rules of thumb.
struct Reach
{
    int kw;
    int groundKm;
    int skyKm;
};
const Reach s_reaches[] = { { 500, 700, 5000 }, { 200, 500, 3000 }, { 100, 350, 2200 }, { 0, 250, 1800 } };

const Reach &reachOf( int kw )
{
    int i = 0;
    while ( kw < s_reaches[i].kw ) {
        ++i;
    }
    return s_reaches[i];
}

// Keeps `heard` by distance; the farthest falls out of a full one.
void insert( Radio::Heard *heard, int &count, int most, const Radio::Heard &found )
{
    int place = count < most ? count++ : most;
    while ( place > 0 && heard[place - 1].km > found.km ) {
        if ( place < most ) {
            heard[place] = heard[place - 1];
        }
        --place;
    }
    if ( place < most ) {
        heard[place] = found;
    }
}

}  // namespace

int Radio::distance( const Astronomy::Observer &from, const Astronomy::Observer &to, int &wind )
{
    const double a = Angles::toRadians( from.latitude );
    const double b = Angles::toRadians( to.latitude );
    const double d = Angles::toRadians( to.longitude - from.longitude );
    const double cosine = std::sin( a ) * std::sin( b ) + std::cos( a ) * std::cos( b ) * std::cos( d );
    const double way = Angles::toDegrees( std::atan2( std::sin( d ) * std::cos( b ), std::cos( a ) * std::sin( b ) - std::sin( a ) * std::cos( b ) * std::cos( d ) ) );
    wind = static_cast<int>( std::lround( way / 45 ) ) & 7;
    return static_cast<int>( std::lround( 6371 * std::acos( std::fmax( -1.0, std::fmin( 1.0, cosine ) ) ) ) );
}

bool Radio::isNight( int64_t now, const Astronomy::Observer &observer )
{
    return Astronomy::sunPosition( now, observer ).altitude < s_night;
}

bool Radio::nextChange( int64_t now, const Astronomy::Observer &observer, int64_t &time )
{
    const bool night = isNight( now, observer );
    const int step = 600;
    int64_t before = now;
    for ( int64_t at = now + step; at <= now + 86400; at += step ) {
        if ( isNight( at, observer ) == night ) {
            before = at;
            continue;
        }
        int64_t after = at;
        while ( after - before > 30 ) {
            const int64_t middle = ( before + after ) / 2;
            if ( isNight( middle, observer ) == night ) {
                before = middle;
            } else {
                after = middle;
            }
        }
        time = after;
        return true;
    }
    return false;
}

int Radio::longWave( int64_t now, const Astronomy::Observer &observer, Heard *heard, int most )
{
    const bool night = isNight( now, observer );
    int count = 0;
    for ( int i = 0; i < s_transmitterCount; ++i ) {
        const Transmitter &t = s_transmitters[i];
        int wind = 0;
        const int km = distance( observer, t.place, wind );
        if ( km <= FarthestKm ) {
            insert( heard, count, most, { t.khz, t.country, nullptr, nullptr, km, wind, km <= GroundKm || ( night && isNight( now, t.place ) ) } );
        }
    }
    return count;
}

int Radio::mediumWave( int64_t now, const Astronomy::Observer &observer, Heard *heard, int most )
{
    const bool night = isNight( now, observer );
    const int minutes = static_cast<int>( now / 60 % 1440 );
    const int time = minutes / 60 * 100 + minutes % 60;
    int count = 0;
    for ( int i = 0; i < s_strongCount; ++i ) {
        const Strong &t = s_strong[i];
        const Astronomy::Observer place = { t.latitude, t.longitude };
        const bool on = t.from < t.to ? time >= t.from && time < t.to : time >= t.from || time < t.to;
        if ( !on ) {
            continue;
        }
        int wind = 0;
        const int km = distance( observer, place, wind );
        const Reach &reach = reachOf( t.kw );
        if ( km > reach.groundKm && !( km <= reach.skyKm && night && isNight( now, place ) ) ) {
            continue;
        }
        const Heard found = { t.khz, t.country, t.name, t.language, km, wind, true };
        // Of two on one frequency the nearer is heard.
        int same = 0;
        while ( same < count && heard[same].khz != t.khz ) {
            ++same;
        }
        if ( same < count ) {
            if ( heard[same].km <= km ) {
                continue;
            }
            for ( --count; same < count; ++same ) {
                heard[same] = heard[same + 1];
            }
        }
        insert( heard, count, most, found );
    }
    return count;
}

int Radio::shortWave( int64_t now, bool night, const ShortList &list, uint16_t *rows, int most )
{
    const int minute = static_cast<int>( now / 60 % 1440 );
    const int today = static_cast<int>( ( now / 86400 + 3 ) % 7 );  // 1970-01-01 was a Thursday
    int count = 0;
    for ( int i = 0; i < list.rowCount && count < most; ++i ) {
        const ShortList::Row &row = list.rows[i];
        // The 31 m band is the highest that stays open.
        if ( night != ( row.khz < 10000 ) ) {
            continue;
        }
        const bool wraps = row.from > row.to;
        const bool late = wraps && minute < row.to;  // it began yesterday
        const bool on = late || ( minute >= row.from && ( wraps || minute < row.to ) );
        const int day = late ? ( today + 6 ) % 7 : today;
        if ( on && ( row.days & 1 << day ) != 0 ) {
            rows[count++] = static_cast<uint16_t>( i );
        }
    }
    return count;
}

const Radio::Band &Radio::band( int index )
{
    return s_bands[index];
}
