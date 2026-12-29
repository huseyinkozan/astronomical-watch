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

bool isHour( int field )
{
    return field < DayTime;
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

void OpenMeteo::feed( const char *text, int length )
{
    for ( int i = 0; i < length; ++i ) {
        const char c = text[i];
        if ( m_inString ) {
            if ( c == '"' ) {
                m_inString = false;
            } else if ( m_wordLength < static_cast<int>( sizeof( m_word ) ) - 1 ) {
                m_word[m_wordLength++] = c;
                m_word[m_wordLength] = '\0';
            }
            continue;
        }
        switch ( c ) {
        case '"':
            m_inString = true;
            m_wordLength = 0;
            m_word[0] = '\0';
            break;
        case '{':
            ++m_depth;
            snprintf( m_section, sizeof( m_section ), "%.15s", m_depth == 2 ? m_word : "" );
            break;
        case '[':
            m_index = 0;
            break;
        case ',':
            endNumber();
            m_index += m_index >= 0 ? 1 : 0;
            break;
        case ']':
            endNumber();
            m_index = -1;
            break;
        case '}':
            endNumber();
            if ( --m_depth == 0 ) {
                // The local midnight as Unix time: the offset may stand anywhere in the answer.
                m_weather.firstDay = static_cast<int32_t>( ( m_firstDayTime + m_offsetSeconds ) / 86400 );
            }
            m_section[0] = '\0';
            break;
        case ':':
        case ' ':
        case '\n':
        case '\r':
        case '\t':
            break;
        default:
            // A number, or "null", "true", "false".
            if ( m_numberLength < static_cast<int>( sizeof( m_number ) ) - 1 ) {
                m_number[m_numberLength++] = c;
            }
            break;
        }
    }
}

void OpenMeteo::endNumber()
{
    if ( m_numberLength == 0 ) {
        return;
    }
    m_number[m_numberLength] = '\0';
    m_numberLength = 0;
    char *end = nullptr;
    const double value = strtod( m_number, &end );
    // Not for "null": a value missing at some places (the rain probability).
    if ( end != m_number && *end == '\0' && std::isfinite( value ) ) {
        take( value );
    }
}

void OpenMeteo::take( double value )
{
    if ( m_depth == 1 && m_index < 0 && strcmp( m_word, s_offsetKey ) == 0 ) {
        m_hasOffset = true;
        m_offsetSeconds = static_cast<int>( value );
        return;
    }
    int field = 0;
    while ( field < s_fieldCount && ( strcmp( m_section, s_fields[field].section ) != 0 || strcmp( m_word, s_fields[field].key ) != 0 ) ) {
        ++field;
    }
    if ( field == s_fieldCount || m_index < 0 || m_index >= ( isHour( field ) ? Weather::HourCount : Weather::DayCount ) ) {
        return;
    }
    ++m_received[field];
    // Of the hours or of the days, whichever the field belongs to.
    Weather::Hour &hour = m_weather.hours[m_index];
    Weather::Day &day = m_weather.days[isHour( field ) ? 0 : m_index];
    switch ( field ) {
    case HourTime:
        if ( m_index == 0 ) {
            m_weather.firstHour = static_cast<int64_t>( value );
        }
        m_weather.hourCount = static_cast<uint8_t>( m_index + 1 );
        break;
    case HourTemperature: hour.temperature = Weather::tenths( std::fmin( std::fmax( value, -99 ), 99 ) ); break;
    case HourFeels: hour.feels = degrees( value ); break;
    case HourCode: hour.kind = kindOf( static_cast<int>( value ) ); break;
    case HourIsDay: hour.night = value == 0; break;
    case HourRain: hour.rain = small( value ); break;
    case HourWind: hour.wind = small( value ); break;
    case HourDirection: hour.direction = static_cast<uint8_t>( std::lround( value / 45 ) & 7 ); break;
    case HourHumidity: hour.humidity = small( value ); break;
    case HourCloud: hour.cloud = small( value ); break;
    case HourPressure: hour.pressure = static_cast<int16_t>( std::lround( std::fmin( std::fmax( value, 0 ), 2000 ) ) ); break;
    case DayTime:
        if ( m_index == 0 ) {
            m_firstDayTime = static_cast<int64_t>( value );
        }
        m_weather.dayCount = static_cast<uint8_t>( m_index + 1 );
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
    bool all = m_depth == 0;
    for ( int i = 0; i < s_fieldCount; ++i ) {
        all = all && ( !s_fields[i].needed || m_received[i] == ( isHour( i ) ? Weather::HourCount : Weather::DayCount ) );
    }
    return all;
}

bool OpenMeteo::offsetMinutes( int &minutes ) const
{
    minutes = m_offsetSeconds / 60;
    // Only an answer that arrived whole: a number cut in the middle would be believed otherwise.
    return m_depth == 0 && m_hasOffset && m_offsetSeconds % 60 == 0 && minutes >= -12 * 60 && minutes <= 14 * 60;
}
