#include "NoaaSwpc.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"

const char *const NoaaSwpc::KpUrl = "https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json";
const char *const NoaaSwpc::ScalesUrl = "https://services.swpc.noaa.gov/products/noaa-scales.json";
const char *const NoaaSwpc::FlaresUrl = "https://services.swpc.noaa.gov/json/goes/primary/xray-flares-7-day.json";
const char *const NoaaSwpc::WindUrl = "https://services.swpc.noaa.gov/products/summary/solar-wind-speed.json";
const char *const NoaaSwpc::RegionsUrl = "https://services.swpc.noaa.gov/json/solar_regions.json";

// "2026-12-30T06:00:00", with or without a Z, or the day alone, in UTC; 0: not a time.
static int64_t timeOf( const char *text )
{
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    const int read = sscanf( text, "%4d-%2d-%2dT%2d:%2d", &year, &month, &day, &hour, &minute );
    if ( ( read != 3 && read != 5 ) || year < 2001 || month < 1 || month > 12 ) {
        return 0;
    }
    return Dates::dayNumber( year, month, day ) * 86400LL + hour * 3600 + minute * 60;
}

static bool numberOf( const char *text, double &value )
{
    char *end = nullptr;
    value = strtod( text, &end );
    return end != text && *end == '\0' && std::isfinite( value );
}

// ---- Kp ----

NoaaSwpc::KpReader::KpReader( SpaceWeather::Magnetic &magnetic, int64_t now )
    : m_magnetic( magnetic )
    , m_from( now - 86400 - SpaceWeather::Magnetic::StepSeconds )
{
    m_magnetic.count = 0;
}

void NoaaSwpc::KpReader::onValue( const char *, const char *key, int, const char *text )
{
    double value = 0;
    if ( strcmp( key, "time_tag" ) == 0 ) {
        m_time = timeOf( text );
    } else if ( strcmp( key, "kp" ) == 0 && numberOf( text, value ) && value >= 0 && value <= 9 ) {
        m_tenths = static_cast<int>( std::lround( value * 10 ) );
    }
}

void NoaaSwpc::KpReader::onObjectEnd( const char * )
{
    if ( m_time > m_from && m_tenths >= 0 && m_magnetic.count < SpaceWeather::Magnetic::StepCount ) {
        if ( m_magnetic.count == 0 ) {
            m_magnetic.firstStep = m_time;
        }
        m_uneven = m_uneven || m_time != m_magnetic.firstStep + m_magnetic.count * SpaceWeather::Magnetic::StepSeconds;
        m_magnetic.steps[m_magnetic.count++] = static_cast<uint8_t>( m_tenths );
    }
    m_time = 0;
    m_tenths = -1;
}

bool NoaaSwpc::KpReader::complete() const
{
    // The day gone and at least the present.
    return ended() && !m_uneven && m_magnetic.count > 8;
}

// ---- The scales: "0" is now, "1" today's forecast. ----

NoaaSwpc::ScalesReader::ScalesReader( SpaceWeather::Magnetic &magnetic )
    : m_magnetic( magnetic )
{
    m_magnetic.radio = SpaceWeather::Unknown;
    m_magnetic.particles = SpaceWeather::Unknown;
    m_magnetic.flareChance = SpaceWeather::Unknown;
}

void NoaaSwpc::ScalesReader::onValue( const char *object, const char *key, int, const char *text )
{
    double value = 0;
    if ( !numberOf( text, value ) || value < 0 || value > 100 ) {
        return;
    }
    const uint8_t number = static_cast<uint8_t>( value );
    if ( strcmp( key, "Scale" ) == 0 && number <= 5 ) {
        if ( strcmp( object, "R" ) == 0 ) {
            m_radio = number;
        } else if ( strcmp( object, "S" ) == 0 ) {
            m_particles = number;
        }
    } else if ( strcmp( key, "MinorProb" ) == 0 && strcmp( object, "R" ) == 0 ) {
        m_chance = number;
    }
}

void NoaaSwpc::ScalesReader::onObjectEnd( const char *object )
{
    if ( object[0] >= 'A' ) {
        return;  // a scale inside a day
    }
    if ( strcmp( object, "0" ) == 0 ) {
        m_magnetic.radio = m_radio;
        m_magnetic.particles = m_particles;
    } else if ( strcmp( object, "1" ) == 0 ) {
        m_magnetic.flareChance = m_chance;
    }
    m_radio = SpaceWeather::Unknown;
    m_particles = SpaceWeather::Unknown;
    m_chance = SpaceWeather::Unknown;
}

// ---- Flares ----

NoaaSwpc::FlaresReader::FlaresReader( SpaceWeather::Sun &sun, int64_t now )
    : m_sun( sun )
    , m_now( now )
{
    m_sun.flareAt = 0;
}

void NoaaSwpc::FlaresReader::onValue( const char *, const char *key, int, const char *text )
{
    double value = 0;
    if ( strcmp( key, "max_time" ) == 0 ) {
        m_time = timeOf( text );
    } else if ( strcmp( key, "max_class" ) == 0 && text[0] != '\0' && strchr( "ABCMX", text[0] ) != nullptr && numberOf( text + 1, value ) &&
                value > 0 && value < 1000 ) {
        m_class = text[0];
        m_tenths = static_cast<uint16_t>( std::lround( value * 10 ) );
    }
}

void NoaaSwpc::FlaresReader::onObjectEnd( const char * )
{
    // The letters stand in the order of their strength.
    if ( m_class != '\0' && m_time > m_now - 86400 && m_time <= m_now + 3600 &&
         ( m_sun.flareAt == 0 || m_class > m_sun.flareClass || ( m_class == m_sun.flareClass && m_tenths > m_sun.flareTenths ) ) ) {
        m_sun.flareAt = m_time;
        m_sun.flareClass = m_class;
        m_sun.flareTenths = m_tenths;
    }
    m_time = 0;
    m_class = '\0';
}

// ---- Solar wind ----

NoaaSwpc::WindReader::WindReader( SpaceWeather::Sun &sun )
    : m_sun( sun )
{
    m_sun.wind = 0;
}

void NoaaSwpc::WindReader::onValue( const char *, const char *key, int, const char *text )
{
    double value = 0;
    if ( strcmp( key, "proton_speed" ) == 0 && numberOf( text, value ) && value > 100 && value < 5000 ) {
        m_sun.wind = static_cast<uint16_t>( std::lround( value ) );
    }
}

void NoaaSwpc::WindReader::onObjectEnd( const char * )
{
}

// ---- Spots ----

NoaaSwpc::RegionsReader::RegionsReader( SpaceWeather::Sun &sun )
    : m_sun( sun )
{
    m_sun.spotCount = 0;
    m_sun.spotNumber = 0;
}

void NoaaSwpc::RegionsReader::onValue( const char *, const char *key, int, const char *text )
{
    double value = 0;
    if ( strcmp( key, "observed_date" ) == 0 ) {
        m_day = timeOf( text );
    } else if ( !numberOf( text, value ) || std::fabs( value ) > 10000 ) {
        return;
    } else if ( strcmp( key, "latitude" ) == 0 ) {
        m_latitude = static_cast<int>( value );
    } else if ( strcmp( key, "longitude" ) == 0 ) {
        m_longitude = static_cast<int>( value );
    } else if ( strcmp( key, "area" ) == 0 ) {
        m_area = static_cast<int>( value );
    } else if ( strcmp( key, "number_spots" ) == 0 ) {
        m_count = static_cast<int>( value );
    }
}

void NoaaSwpc::RegionsReader::onObjectEnd( const char * )
{
    if ( m_day > m_newest ) {
        m_newest = m_day;
        m_sun.spotCount = 0;
        m_sun.spotNumber = 0;
    }
    m_older = m_older || ( m_day != 0 && m_day < m_newest );
    // A region without spots left has no area.
    if ( m_day != 0 && m_day == m_newest && m_area > 0 && std::abs( m_latitude ) <= 90 && std::abs( m_longitude ) <= 90 ) {
        // Wolf's number: ten for each group, one for each spot.
        m_sun.spotNumber = static_cast<uint16_t>( m_sun.spotNumber + 10 + m_count );
        if ( m_sun.spotCount < SpaceWeather::Sun::MaxSpots ) {
            const int tens = m_area / 10;
            m_sun.spots[m_sun.spotCount++] = { static_cast<int8_t>( m_latitude ), static_cast<int8_t>( m_longitude ),
                                               static_cast<uint8_t>( tens < 1 ? 1 : ( tens > 255 ? 255 : tens ) ) };
        }
    }
    m_day = 0;
    m_area = 0;
    m_count = 0;
}

bool NoaaSwpc::RegionsReader::enough() const
{
    return m_older;
}

bool NoaaSwpc::RegionsReader::complete() const
{
    return m_newest != 0 && ( m_older || ended() );
}
