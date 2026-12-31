#include "OpenMeteo.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

enum Field
{
    HourTime,
    HourTemperature,
    HourFeels,
    HourCode,
    HourIsDay,
    HourRain,
    HourWind,
    HourDirection,
    HourHumidity,
    HourCloud,
    HourPressure,
    DayTime,
    DayCode,
    DayLowest,
    DayHighest,
    DayRain
};

// By Field. The question is made of the same names, without the times, which come with every answer.
struct FieldName
{
    const char *section;
    const char *key;
    bool needed;
};
const FieldName s_fields[] = {
    { "hourly", "time", true },
    { "hourly", "temperature_2m", true },
    { "hourly", "apparent_temperature", false },
    { "hourly", "weather_code", true },
    { "hourly", "is_day", false },
    { "hourly", "precipitation_probability", false },
    { "hourly", "wind_speed_10m", false },
    { "hourly", "wind_direction_10m", false },
    { "hourly", "relative_humidity_2m", false },
    { "hourly", "cloud_cover", false },
    { "hourly", "pressure_msl", false },
    { "daily", "time", true },
    { "daily", "weather_code", true },
    { "daily", "temperature_2m_min", true },
    { "daily", "temperature_2m_max", true },
    { "daily", "precipitation_probability_max", false },
};
const int s_fieldCount = sizeof( s_fields ) / sizeof( s_fields[0] );
const char *const s_offsetKey = "utc_offset_seconds";
const char *const s_address = "http://api.open-meteo.com/v1/forecast";

const char *const s_seaAddress = "http://marine-api.open-meteo.com/v1/marine";
const char *const s_airAddress = "http://air-quality-api.open-meteo.com/v1/air-quality";
const char *const s_airIndex = "european_aqi";
const char *const s_airFine = "pm2_5";
const char *const s_airDesert = "dust";
const char *const s_airUv = "uv_index";
// By Air::Plant.
const char *const s_airPollen[Air::PlantCount] = { "alder_pollen", "birch_pollen", "grass_pollen", "mugwort_pollen", "olive_pollen", "ragweed_pollen" };
const char *const s_seaLevel = "sea_level_height_msl";  // m
const char *const s_seaWave = "wave_height";
const char *const s_seaDirection = "wave_direction";
const char *const s_seaPeriod = "wave_period";
const char *const s_seaWater = "sea_surface_temperature";
const char *const s_seaCurrent = "ocean_current_velocity";  // km/h

bool isHour( int field )
{
    return field < DayTime;
}

bool isHeavy( int code )
{
    return code == 65 || code == 67 || code == 75 || code == 82 || code == 86;
}

// The WMO weather codes that Open-Meteo uses.
Weather::Kind kindOf( int code )
{
    static const struct
    {
        int last;  // up to this code
        Weather::Kind kind;
    } s_kinds[] = { { 0, Weather::Clear },    { 1, Weather::MostlyClear }, { 2, Weather::PartlyCloudy }, { 3, Weather::Overcast },
                    { 48, Weather::Fog },     { 57, Weather::Drizzle },    { 67, Weather::Rain },        { 77, Weather::Snow },
                    { 82, Weather::Showers }, { 86, Weather::SnowShowers } };
    for ( int i = 0; i < static_cast<int>( sizeof( s_kinds ) / sizeof( s_kinds[0] ) ); ++i ) {
        if ( code <= s_kinds[i].last ) {
            return s_kinds[i].kind;
        }
    }
    return Weather::Thunderstorm;
}

int8_t degrees( double value )
{
    return static_cast<int8_t>( std::lround( std::fmin( std::fmax( value, -99 ), 99 ) ) );
}

// Below Weather::Unknown.
uint8_t small( double value )
{
    return static_cast<uint8_t>( std::lround( std::fmin( std::fmax( value, 0 ), 254 ) ) );
}

// Appends the zone's name with its slashes as %2F; returns the new length, 0 when it does not fit.
int addZone( const char *zoneName, char *url, int size, int length )
{
    for ( const char *c = zoneName; *c != '\0'; ++c ) {
        if ( length <= 0 || length >= size - 4 ) {
            return 0;
        }
        const bool plain = isalnum( static_cast<unsigned char>( *c ) ) || *c == '-' || *c == '_';
        length += snprintf( url + length, size - length, plain ? "%c" : "%%%02X", static_cast<unsigned char>( *c ) );
    }
    return length;
}

}  // namespace

int OpenMeteo::offsetUrl( const char *zoneName, char *url, int size )
{
    // The place in the question is 0, 0: the zone's name is enough.
    const int length = snprintf( url, size, "%s?latitude=0&longitude=0&timezone=", s_address );
    return length < size ? addZone( zoneName, url, size, length ) : 0;
}

int OpenMeteo::forecastUrl( int latitude, int longitude, const char *zoneName, char *url, int size )
{
    int length = snprintf( url, size, "%s?latitude=%.1f&longitude=%.1f&timeformat=unixtime&forecast_hours=%d&forecast_days=%d",
                           s_address, latitude / 10.0, longitude / 10.0, Weather::HourCount, Weather::DayCount );
    for ( int i = 0; i < s_fieldCount && length < size; ++i ) {
        if ( i == HourTime || i == DayTime ) {
            length += snprintf( url + length, size - length, "&%s=", s_fields[i].section );
            continue;
        }
        const bool first = i == HourTime + 1 || i == DayTime + 1;
        length += snprintf( url + length, size - length, "%s%s", first ? "" : ",", s_fields[i].key );
    }
    if ( length < size ) {
        length += snprintf( url + length, size - length, "&timezone=" );
    }
    return length < size ? addZone( zoneName[0] != '\0' ? zoneName : "auto", url, size, length ) : 0;
}

OpenMeteo::OpenMeteo( Weather &weather )
    : m_weather( weather )
{
    static_assert( s_fieldCount == FieldCount && s_fieldCount == DayRain + 1, "a counter per field" );
    m_weather.clear();
}

void OpenMeteo::onObjectEnd( const char *object )
{
    if ( object[0] == '\0' ) {
        // The local midnight as Unix time: the offset may stand anywhere in the answer.
        m_weather.firstDay = static_cast<int32_t>( ( m_firstDayTime + m_offsetSeconds ) / 86400 );
    }
}

void OpenMeteo::onValue( const char *object, const char *key, int index, const char *text )
{
    double value = 0;
    if ( !numberOf( text, value ) ) {
        return;
    }
    if ( object[0] == '\0' && index < 0 && strcmp( key, s_offsetKey ) == 0 ) {
        m_hasOffset = true;
        m_offsetSeconds = static_cast<int>( value );
        return;
    }
    int field = 0;
    while ( field < s_fieldCount && ( strcmp( object, s_fields[field].section ) != 0 || strcmp( key, s_fields[field].key ) != 0 ) ) {
        ++field;
    }
    if ( field == s_fieldCount || index < 0 || index >= ( isHour( field ) ? Weather::HourCount : Weather::DayCount ) ) {
        return;
    }
    ++m_received[field];
    // Of the hours or of the days, whichever the field belongs to.
    Weather::Hour &hour = m_weather.hours[index];
    Weather::Day &day = m_weather.days[isHour( field ) ? 0 : index];
    switch ( field ) {
    case HourTime:
        if ( index == 0 ) {
            m_weather.firstHour = static_cast<int64_t>( value );
        }
        m_weather.hourCount = static_cast<uint8_t>( index + 1 );
        break;
    case HourTemperature: hour.temperature = Weather::tenths( std::fmin( std::fmax( value, -99 ), 99 ) ); break;
    case HourFeels: hour.feels = degrees( value ); break;
    case HourCode:
        hour.kind = kindOf( static_cast<int>( value ) );
        hour.heavy = isHeavy( static_cast<int>( value ) );
        break;
    case HourIsDay: hour.night = value == 0; break;
    case HourRain: hour.rain = small( value ); break;
    case HourWind: hour.wind = small( value ); break;
    case HourDirection: hour.direction = static_cast<uint8_t>( std::lround( value / 45 ) & 7 ); break;
    case HourHumidity: hour.humidity = small( value ); break;
    case HourCloud: hour.cloud = small( value ); break;
    case HourPressure: hour.pressure = static_cast<int16_t>( std::lround( std::fmin( std::fmax( value, 0 ), 2000 ) ) ); break;
    case DayTime:
        if ( index == 0 ) {
            m_firstDayTime = static_cast<int64_t>( value );
        }
        m_weather.dayCount = static_cast<uint8_t>( index + 1 );
        break;
    case DayCode: day.kind = kindOf( static_cast<int>( value ) ); break;
    case DayLowest: day.lowest = degrees( value ); break;
    case DayHighest: day.highest = degrees( value ); break;
    case DayRain: day.rain = small( value ); break;
    default: break;
    }
}

bool OpenMeteo::complete() const
{
    bool all = ended();
    for ( int i = 0; i < s_fieldCount; ++i ) {
        all = all && ( !s_fields[i].needed || m_received[i] == ( isHour( i ) ? Weather::HourCount : Weather::DayCount ) );
    }
    return all;
}

bool OpenMeteo::offsetMinutes( int &minutes ) const
{
    minutes = m_offsetSeconds / 60;
    // Only an answer that arrived whole: a number cut in the middle would be believed otherwise.
    return ended() && m_hasOffset && m_offsetSeconds % 60 == 0 && minutes >= -12 * 60 && minutes <= 14 * 60;
}

int OpenMeteoSea::url( int latitude, int longitude, char *url, int size )
{
    // From the place's own midnight on. Three-hour steps bring seven days in 2.4 KB; the sea changes slowly.
    static_assert( Sea::StepHours == 3 && Sea::StepCount == 7 * 24 / 3, "as asked" );
    const int length = snprintf( url, size,
                                 "%s?latitude=%.1f&longitude=%.1f&timeformat=unixtime&forecast_days=7&temporal_resolution=hourly_3"
                                 "&timezone=auto&hourly=%s,%s,%s,%s,%s",
                                 s_seaAddress, latitude / 10.0, longitude / 10.0, s_seaWave, s_seaDirection, s_seaPeriod, s_seaWater,
                                 s_seaCurrent );
    return length < size ? length : 0;
}

OpenMeteoSea::OpenMeteoSea( Sea &sea )
    : m_sea( sea )
{
    m_sea.clear();
}

void OpenMeteoSea::onObjectEnd( const char * )
{
}

void OpenMeteoSea::onValue( const char *object, const char *key, int index, const char *text )
{
    double value = 0;
    if ( strcmp( object, "hourly" ) != 0 || index < 0 || index >= Sea::StepCount || !numberOf( text, value ) ) {
        return;
    }
    Sea::Step &step = m_sea.steps[index];
    if ( strcmp( key, "time" ) == 0 ) {
        const int64_t time = static_cast<int64_t>( value );
        if ( index == 0 ) {
            m_sea.firstStep = time;
        }
        m_uneven = m_uneven || time != m_sea.firstStep + index * Sea::StepHours * 3600LL;
        m_sea.count = static_cast<uint8_t>( index + 1 );
    } else if ( strcmp( key, s_seaWave ) == 0 ) {
        step.wave = small( value * 10 );
        m_sea.exists = true;
    } else if ( strcmp( key, s_seaDirection ) == 0 ) {
        step.direction = static_cast<uint8_t>( ( std::lround( value / 10 ) % 36 + 36 ) % 36 );
    } else if ( strcmp( key, s_seaPeriod ) == 0 ) {
        step.period = small( value * 10 );
    } else if ( strcmp( key, s_seaWater ) == 0 ) {
        step.water = degrees( value );
    } else if ( strcmp( key, s_seaCurrent ) == 0 ) {
        step.current = small( value * 10 );
    }
}

bool OpenMeteoSea::complete() const
{
    return ended() && m_sea.firstStep != 0 && m_sea.count == Sea::StepCount && !m_uneven;
}

int OpenMeteoAir::url( int latitude, int longitude, char *url, int size )
{
    // From the place's own midnight on: three days in 4.4 KB, so that 24 hours are left when the data gets too old.
    static_assert( Air::HourCount == 3 * 24, "as asked" );
    int length = snprintf( url, size, "%s?latitude=%.1f&longitude=%.1f&timeformat=unixtime&forecast_days=3&timezone=auto&hourly=%s,%s,%s,%s",
                           s_airAddress, latitude / 10.0, longitude / 10.0, s_airIndex, s_airFine, s_airDesert, s_airUv );
    for ( int i = 0; i < Air::PlantCount && length < size; ++i ) {
        length += snprintf( url + length, size - length, ",%s", s_airPollen[i] );
    }
    return length < size ? length : 0;
}

OpenMeteoAir::OpenMeteoAir( Air &air )
    : m_air( air )
{
    m_air.clear();
}

void OpenMeteoAir::onObjectEnd( const char * )
{
}

void OpenMeteoAir::onValue( const char *object, const char *key, int index, const char *text )
{
    double value = 0;
    if ( strcmp( object, "hourly" ) != 0 || index < 0 || index >= Air::HourCount || !numberOf( text, value ) ) {
        return;
    }
    Air::Hour &hour = m_air.hours[index];
    const uint16_t dust = static_cast<uint16_t>( std::lround( std::fmin( std::fmax( value, 0 ), 9999 ) ) );
    if ( strcmp( key, "time" ) == 0 ) {
        const int64_t time = static_cast<int64_t>( value );
        if ( index == 0 ) {
            m_air.firstHour = time;
        }
        m_uneven = m_uneven || time != m_air.firstHour + index * 3600LL;
        m_air.count = static_cast<uint8_t>( index + 1 );
    } else if ( strcmp( key, s_airIndex ) == 0 ) {
        hour.index = small( value );
        m_hasIndex = true;
    } else if ( strcmp( key, s_airFine ) == 0 ) {
        hour.fine = dust;
    } else if ( strcmp( key, s_airDesert ) == 0 ) {
        hour.desert = dust;
    } else if ( strcmp( key, s_airUv ) == 0 ) {
        hour.uv = small( value * 10 );
    }
    for ( int i = 0; i < Air::PlantCount; ++i ) {
        const uint8_t grains = small( value );
        if ( strcmp( key, s_airPollen[i] ) == 0 && ( hour.pollen == Air::Unknown || grains > hour.pollen ) ) {
            hour.pollen = grains;
            hour.plant = static_cast<uint8_t>( i );
        }
    }
}

bool OpenMeteoAir::complete() const
{
    return ended() && m_hasIndex && m_air.firstHour != 0 && m_air.count == Air::HourCount && !m_uneven;
}

int OpenMeteoTide::url( int latitude, int longitude, char *url, int size )
{
    // Whole days of UTC; the one before covers this morning everywhere. 3.5 KB.
    static_assert( TideLevels::HourCount == ( 1 + 8 ) * 24, "as asked" );
    const int length = snprintf( url, size, "%s?latitude=%.1f&longitude=%.1f&timeformat=unixtime&past_days=1&forecast_days=8&hourly=%s", s_seaAddress,
                                 latitude / 10.0, longitude / 10.0, s_seaLevel );
    return length < size ? length : 0;
}

OpenMeteoTide::OpenMeteoTide( TideLevels &tide )
    : m_tide( tide )
{
    m_tide = {};
    for ( int i = 0; i < TideLevels::HourCount; ++i ) {
        m_hours[i] = TideLevels::Unknown;
    }
}

void OpenMeteoTide::onObjectEnd( const char * )
{
}

void OpenMeteoTide::onValue( const char *object, const char *key, int index, const char *text )
{
    double value = 0;
    if ( strcmp( object, "hourly" ) != 0 || index < 0 || index >= TideLevels::HourCount || !numberOf( text, value ) ) {
        return;
    }
    if ( strcmp( key, "time" ) == 0 ) {
        const int64_t time = static_cast<int64_t>( value );
        if ( index == 0 ) {
            m_firstHour = time;
        }
        m_uneven = m_uneven || time != m_firstHour + index * 3600LL;
        m_count = index + 1;
    } else if ( strcmp( key, s_seaLevel ) == 0 ) {
        // No tide is higher than 17 m.
        m_hours[index] = static_cast<int16_t>( std::lround( std::fmin( std::fmax( value, -20 ), 20 ) * 100 ) );
    }
}

bool OpenMeteoTide::complete()
{
    if ( !ended() || m_firstHour <= 0 || m_count != TideLevels::HourCount || m_uneven ) {
        return false;
    }
    m_tide.fill( m_hours, TideLevels::HourCount, m_firstHour );
    return true;
}
