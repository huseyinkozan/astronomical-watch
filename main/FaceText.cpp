#include "FaceText.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Dates.h"
#include "FaceTable.h"
#include "Language.h"
#include "Sky.h"
#include "Zones.h"

static const Language::Text s_prayerNames[Sky::PrayerCount] = { Language::Imsak, Language::PrayerSunrise,
                                                                 Language::Dhuhr, Language::Asr,
                                                                 Language::Maghrib, Language::Isha };

// The bytes of one UTF-8 character starting with `lead`.
static int characterLength( unsigned char lead )
{
    if ( lead < 0x80 ) {
        return 1;
    }
    if ( ( lead & 0xE0 ) == 0xC0 ) {
        return 2;
    }
    if ( ( lead & 0xF0 ) == 0xE0 ) {
        return 3;
    }
    return 4;
}

int FaceText::fit( const char *text, int advance, int maxWidth )
{
    int bytes = 0;
    int width = advance;
    while ( text[bytes] != '\0' && width <= maxWidth ) {
        bytes += characterLength( static_cast<unsigned char>( text[bytes] ) );
        width += advance;
    }
    return bytes;
}

// "name value" in at most `maxCharacters`: the name loses letters (and a space they leave at its
// end), the value none.
static void nameAndValue( const char *name, const char *value, int maxCharacters, char *out, int size )
{
    const int valueLength = static_cast<int>( strlen( value ) );  // digits and signs: one byte each
    int bytes = FaceText::fit( name, 1, maxCharacters - valueLength - 1 );
    while ( bytes > 0 && name[bytes - 1] == ' ' ) {
        --bytes;
    }
    snprintf( out, size, "%.*s %s", bytes, name, value );
}

// "Name h:mm": the event's name and the time left, rounded to the minute as the faces did.
static void timeLeft( const char *name, int64_t seconds, int maxCharacters, char *out, int size )
{
    const int minutes = static_cast<int>( ( seconds + 30 ) / 60 );
    char value[16];
    snprintf( value, sizeof( value ), "%d:%02d", minutes / 60, minutes % 60 );
    nameAndValue( name, value, maxCharacters, out, size );
}

// `format` with the name of the Corners::Planet, the name alone when that is longer than
// `maxCharacters`; empty when unknown.
static void planet( Language::Text format, int planet, int maxCharacters, char *out, int size )
{
    static const Language::Text names[7] = { Language::PlanetSaturn, Language::PlanetJupiter, Language::PlanetMars, Language::Sun,
                                             Language::PlanetVenus, Language::PlanetMercury, Language::Moon };
    if ( planet >= Corners::Saturn && planet <= Corners::Moon ) {
        const char *name = Language::text( names[planet - 1] );
        snprintf( out, size, Language::text( format ), name );
        if ( out[FaceText::fit( out, 1, maxCharacters )] != '\0' ) {
            snprintf( out, size, "%s", name );
        }
    }
}

// Today's Hijri date from the table; after midnight the next day while the month certainly
// lasts (every month has at least 29 days). Past the 29th the day is the 30th or the 1st, which
// only the next sky day tells: `day` 0, shown as an "O" like the new Moon, with the old month.
static bool hijriDate( const FaceText::Inputs &in, int &day, int &month, int &year )
{
    if ( in.table == nullptr || !in.skyValid || in.table->hijriMonth <= 0 ) {
        return false;
    }
    const int today = Dates::dayNumber( in.year, in.month, in.day );
    const FaceTable &table = *in.table;
    if ( today < table.localDay ) {
        return false;
    }
    if ( today == table.localDay ) {
        day = table.hijriDay;
    } else if ( today == table.localDay + 1 && table.hijriDay > 0 && table.hijriDay < 29 ) {
        day = table.hijriDay + 1;
    } else {
        day = 0;
    }
    month = table.hijriMonth;
    year = table.hijriYear;
    return true;
}

// The Hijri day, "O" when it is not known.
static void hijriDay( int day, char *out, int size )
{
    if ( day > 0 ) {
        snprintf( out, size, "%d", day );
    } else {
        snprintf( out, size, "O" );
    }
}

static void altitude( bool valid, double degrees, char *out, int size )
{
    if ( valid && degrees >= 0 ) {
        snprintf( out, size, "%d°", static_cast<int>( lround( degrees ) ) );
    }
}

void FaceText::text( FaceConfig::TextItem item, int parameter, const Inputs &in, char *out, int size,
                     int maxCharacters )
{
    out[0] = '\0';
    // The emergency card needs no time: a helper reads it on a watch that lost its time too.
    if ( item == FaceConfig::EmergencyText ) {
        if ( in.table != nullptr && in.table->bloodType[0] != '\0' ) {
            snprintf( out, size, "%s", in.table->bloodType );
        } else if ( in.table != nullptr && in.table->emergencyCard ) {
            snprintf( out, size, "%s", Language::text( Language::CardTitle ) );
        }
        return;
    }
    if ( !in.timeValid ) {
        return;
    }
    int hijriDayNumber = 0;
    int hijriMonth = 0;
    int hijriYear = 0;
    FaceTable::Event event = {};
    switch ( item ) {
    case FaceConfig::LongDate:
        Language::longDate( out, size, in.weekday, in.day, in.month );
        break;
    case FaceConfig::ShortDate:
        if ( Language::current() == Language::Turkish ) {
            snprintf( out, size, "%d %s", in.day, Language::shortMonth( in.month ) );
        } else {
            snprintf( out, size, "%s %d", Language::shortMonth( in.month ), in.day );
        }
        break;
    case FaceConfig::HijriDate:
        if ( hijriDate( in, hijriDayNumber, hijriMonth, hijriYear ) ) {
            char dayText[12];
            hijriDay( hijriDayNumber, dayText, sizeof( dayText ) );
            snprintf( out, size, "%s %s %d", dayText, Language::hijriMonth( hijriMonth ), hijriYear );
        }
        break;
    case FaceConfig::NextSunEvent:
        if ( in.skyValid && in.table != nullptr && in.table->next( in.now, false, event ) ) {
            const bool sunset = event.kind == FaceTable::SunsetEvent;
            timeLeft( Language::text( sunset ? Language::Sunset : Language::Sunrise ), event.time - in.now,
                      maxCharacters, out, size );
        }
        break;
    case FaceConfig::NextPrayer:
        if ( in.skyValid && in.table != nullptr && in.table->next( in.now, true, event ) ) {
            timeLeft( Language::text( s_prayerNames[event.kind - FaceTable::PrayerEvent] ), event.time - in.now,
                      maxCharacters, out, size );
        }
        break;
    case FaceConfig::Seconds:
        snprintf( out, size, ":%02d", in.second );
        break;
    // The corners' short items in a line: the corner's text.
    case FaceConfig::TimeText:
        corner( FaceConfig::TimeCorner, in, out, size );
        break;
    case FaceConfig::WeekdayText:
        corner( FaceConfig::WeekdayShort, in, out, size );
        break;
    case FaceConfig::DayOfMonthText:
        corner( FaceConfig::DayOfMonth, in, out, size );
        break;
    case FaceConfig::MonthText:
        corner( FaceConfig::MonthShort, in, out, size );
        break;
    case FaceConfig::HijriDayText:
        corner( FaceConfig::HijriDayOfMonth, in, out, size );
        break;
    case FaceConfig::HijriMonthText:
        corner( FaceConfig::HijriMonthShort, in, out, size );
        break;
    case FaceConfig::HourText:
        corner( FaceConfig::HourCorner, in, out, size );
        break;
    case FaceConfig::MinuteText:
        corner( FaceConfig::MinuteCorner, in, out, size );
        break;
    case FaceConfig::BatteryPercent:
        if ( in.batteryPercent >= 0 ) {
            snprintf( out, size, "%d %%", in.batteryPercent );
        }
        break;
    case FaceConfig::CityTime:
        if ( in.table != nullptr && parameter >= 0 && parameter < FaceTable::CityCount &&
             in.table->cityNames[parameter][0] != '\0' ) {
            const int64_t local = in.now + Zones::offsetAt( in.table->cityZones[parameter], in.now ) * 60;
            const int minuteOfDay = static_cast<int>( ( ( local % 86400 ) + 86400 ) % 86400 / 60 );
            char value[8];
            snprintf( value, sizeof( value ), "%02d:%02d", minuteOfDay / 60, minuteOfDay % 60 );
            nameAndValue( in.table->cityNames[parameter], value, maxCharacters, out, size );
        }
        break;
    case FaceConfig::DayCounter:
        if ( in.table != nullptr && parameter >= 0 && parameter < FaceTable::CounterCount &&
             in.table->counterNames[parameter][0] != '\0' ) {
            const int today = Dates::dayNumber( in.year, in.month, in.day );
            char value[12];
            snprintf( value, sizeof( value ), "%d", in.table->counterDays[parameter] - today );
            nameAndValue( in.table->counterNames[parameter], value, maxCharacters, out, size );
        }
        break;
    case FaceConfig::DialTime:
        if ( in.dialText != nullptr ) {
            const char *value = strrchr( in.dialText, ' ' );
            if ( value == nullptr ) {
                snprintf( out, size, "%s", in.dialText );
            } else {
                char name[24];
                snprintf( name, sizeof( name ), "%.*s", static_cast<int>( value - in.dialText ), in.dialText );
                nameAndValue( name, value + 1, maxCharacters, out, size );
            }
        }
        break;
    case FaceConfig::PlanetOfHour:
        if ( in.corners != nullptr && in.skyValid ) {
            const int64_t local = static_cast<int64_t>( Dates::dayNumber( in.year, in.month, in.day ) ) * 86400 + in.hour * 3600 +
                                  in.minute * 60 + in.second;
            planet( Language::PlanetHourFmt, Corners::planetOfHour( *in.corners, in.now, local ), maxCharacters, out, size );
        }
        break;
    case FaceConfig::PlanetOfDay:
        planet( Language::PlanetDayFmt, Corners::planetOfDay( in.weekday ), maxCharacters, out, size );
        break;
    case FaceConfig::SunAltitude:
        altitude( in.altitudesValid && in.skyValid, in.sunAltitude, out, size );
        break;
    case FaceConfig::MoonAltitude:
        altitude( in.altitudesValid && in.skyValid, in.moonAltitude, out, size );
        break;
    default:
        break;
    }
}

// The first three characters of a name ("Muh" of "Muharrem").
static void shortName( const char *name, char *out, int size )
{
    int bytes = 0;
    for ( int i = 0; i < 3 && name[bytes] != '\0'; ++i ) {
        bytes += characterLength( static_cast<unsigned char>( name[bytes] ) );
    }
    snprintf( out, size, "%.*s", bytes, name );
}

void FaceText::corner( FaceConfig::CornerItem item, const Inputs &in, char *out, int size )
{
    out[0] = '\0';
    if ( !in.timeValid ) {
        return;
    }
    int hijriDayNumber = 0;
    int hijriMonth = 0;
    int hijriYear = 0;
    switch ( item ) {
    case FaceConfig::WeekdayShort:
        snprintf( out, size, "%s", Language::shortDay( in.weekday ) );
        break;
    case FaceConfig::DayOfMonth:
        snprintf( out, size, "%d", in.day );
        break;
    case FaceConfig::HijriDayOfMonth:
        if ( hijriDate( in, hijriDayNumber, hijriMonth, hijriYear ) ) {
            hijriDay( hijriDayNumber, out, size );
        }
        break;
    case FaceConfig::MonthShort:
        snprintf( out, size, "%s", Language::shortMonth( in.month ) );
        break;
    case FaceConfig::HijriMonthShort:
        if ( hijriDate( in, hijriDayNumber, hijriMonth, hijriYear ) ) {
            shortName( Language::hijriMonth( hijriMonth ), out, size );
        }
        break;
    case FaceConfig::SunAltitudeCorner:
        altitude( in.altitudesValid && in.skyValid, in.sunAltitude, out, size );
        break;
    case FaceConfig::MoonAltitudeCorner:
        altitude( in.altitudesValid && in.skyValid, in.moonAltitude, out, size );
        break;
    case FaceConfig::HourCorner:
        snprintf( out, size, "%02d", in.hour );
        break;
    case FaceConfig::MinuteCorner:
        snprintf( out, size, "%02d", in.minute );
        break;
    case FaceConfig::TimeCorner:
        snprintf( out, size, "%02d:%02d", in.hour, in.minute );
        break;
    case FaceConfig::SecondCorner:
        snprintf( out, size, "%02d", in.second );
        break;
    default:
        break;
    }
}
