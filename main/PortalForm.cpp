#include "PortalForm.h"

#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Dates.h"
#include "TableText.h"

// Field names of the save request, one per Settings::Item.
static const char *s_settingNames[] = { "timeout", "alwaysOn", "devMode",    "autoOff", "usbStayOn", "language", "nightMode",
                                                         "bootCounter",
                                                         "offset",  "lat",      "lon",        "hijri", "isha",
                                                         "face",
                                                         "brightness", "aodDay", "aodNight",
                                                         "chg1",    "aft1",     "chg2",       "aft2",
                                                         // Set by the watch itself; the page never sends them.
                                                         "rtcOffset", "rtcSet",
                                                         "clockOrder", "clockHidden", "infoOrder", "infoHidden",
                                                         "settingsOrder",
                                                         // Set by the watch itself.
                                                         "pwrPullUp", "unplugged",
                                                         "settingsHidden", "mirror", "planetsOrder", "planetsHidden",
                                                         "pagesOrder", "toolsOrder", "toolsHidden", "observingOrder",
                                                         "observingHidden",
                                                         // Set by the watch itself (the counter).
                                                         "counter", "counterTarget", "counterStart",
                                                         "scopeFocal", "scopeAperture", "ep1Focal", "ep1Field",
                                                         "ep2Focal", "ep2Field", "ep3Focal", "ep3Field", "ep4Focal",
                                                         "ep4Field", "camFocal", "camFNumber", "camSensor",
                                                         "baseShutter", "ndStops", "trailMinutes", "trailInterval",
                                                         "satLon", "cycleOrder", "cycleHidden", "tideInterval",
                                                         "raiseWake", "powerSound", "hijriSunset",
                                                         "calendarOrder", "calendarHidden", "internet", "syncHours",
                                                         // Set by the watch itself.
                                                         "syncMinute", "syncTried", "syncResult",
                                                         "weatherPlace", "weatherOrder", "weatherHidden",
                                                         "skyNewsPlace", "skyNewsOrder", "skyNewsHidden",
                                                         "quakeNearKm", "quakeNearMag", "quakeFarKm", "quakeFarMag",
                                                         "tiangong", "fmArea", "tideSource" };
// One name per setting: a missing one would be read as a null name.
static_assert( sizeof( s_settingNames ) / sizeof( s_settingNames[0] ) == Settings::ItemCount, "a field name per setting" );
// The emergency card's fields (EmergencyCard::Field), in /api/card.
static const char *s_cardNames[EmergencyCard::FieldCount] = { "name",    "blood", "allergies", "medication",
                                                              "contact", "phone", "note" };

// The RTC keeps the years 2000 to 2099; before the first one no watch was made.
static const int64_t s_firstMs = 1700000000000LL;
static const int64_t s_lastMs = 4102444800000LL;
// No zone is further from UTC (Zones), in minutes.
static const int s_mostOffset = 24 * 60;

const char *PortalForm::settingName( int item )
{
    return s_settingNames[item];
}

const char *PortalForm::cardName( int field )
{
    return s_cardNames[field];
}

static bool isOffset( int minutes )
{
    return minutes >= -s_mostOffset && minutes <= s_mostOffset;
}

// In place: "+" is a space, "%XX" a byte.
static void urlDecode( char *text )
{
    char *out = text;
    for ( const char *in = text; *in != '\0'; ++in ) {
        if ( *in == '+' ) {
            *out++ = ' ';
        } else if ( *in == '%' && isxdigit( static_cast<unsigned char>( in[1] ) ) &&
                    isxdigit( static_cast<unsigned char>( in[2] ) ) ) {
            const char hex[3] = { in[1], in[2], '\0' };
            *out++ = static_cast<char>( strtol( hex, nullptr, 16 ) );
            in += 2;
        } else {
            *out++ = *in;
        }
    }
    *out = '\0';
}

// As strtol, but within an int on every machine.
static int toInt( const char *text )
{
    const long long number = strtoll( text, nullptr, 10 );
    return static_cast<int>( number > INT_MAX ? INT_MAX : number < INT_MIN ? INT_MIN : number );
}

// The decoded value; false when the name is not there or its value, still encoded, is longer than `out`.
bool PortalForm::value( const char *body, const char *name, char *out, size_t size )
{
    const size_t nameLength = strlen( name );
    for ( const char *at = body; at != nullptr; at = strchr( at, '&' ) ) {
        if ( *at == '&' ) {
            ++at;
        }
        if ( strncmp( at, name, nameLength ) != 0 || at[nameLength] != '=' ) {
            continue;
        }
        const char *start = at + nameLength + 1;
        const size_t length = strcspn( start, "&" );
        if ( length >= size ) {
            return false;
        }
        memcpy( out, start, length );
        out[length] = '\0';
        urlDecode( out );
        return true;
    }
    return false;
}

bool PortalForm::number( const char *body, const char *name, int &out )
{
    char text[24];
    if ( !value( body, name, text, sizeof( text ) ) ) {
        return false;
    }
    out = toInt( text );
    return true;
}

void PortalForm::read( char *body, int64_t arrivedUs, Received &received )
{
    received = {};
    readTime( body, arrivedUs, received );
    readSettings( body, received );
    readCities( body, received );
    readCounters( body, received );
    readAlarms( body, received );
    readFaces( body, received );
    char text[WorldClock::NameLength * 3];
    received.placeValid = value( body, "place", text, sizeof( text ) );
    if ( received.placeValid ) {
        TableText::copyPlain( text, received.place, sizeof( received.place ) );
    }
    if ( !number( body, "show", received.faceShow ) ) {
        received.faceShow = -1;
    }
    received.keepRunning = value( body, "keep", text, sizeof( text ) );
}

void PortalForm::readTime( const char *body, int64_t arrivedUs, Received &received )
{
    char text[24];
    if ( !value( body, "time", text, sizeof( text ) ) ) {
        return;
    }
    int roundTrip = 0;
    number( body, "rtt", roundTrip );
    // The page sent its time when the request left; half the measured round trip later it arrived here.
    const int64_t sent = strtoll( text, nullptr, 10 );
    if ( sent <= s_firstMs || sent >= s_lastMs || roundTrip < 0 ) {
        return;
    }
    received.unixMs = sent + roundTrip / 2;
    received.atTimerUs = arrivedUs;
    received.timeValid = true;
}

// Each value's range: Settings::setValue.
void PortalForm::readSettings( const char *body, Received &received )
{
    for ( int i = 0; i < Settings::ItemCount; ++i ) {
        if ( i != Settings::Latitude && i != Settings::Longitude ) {
            received.valueValid[i] = number( body, s_settingNames[i], received.values[i] );
            continue;
        }
        char text[24];
        if ( value( body, s_settingNames[i], text, sizeof( text ) ) ) {
            const double degrees = strtod( text, nullptr );
            // Also false for "nan".
            received.valueValid[i] = fabs( degrees ) <= 180;
            received.values[i] = received.valueValid[i] ? static_cast<int>( lround( degrees * 1e6 ) ) : 0;
        }
    }
}

// The world clock: "cities=<count>", "c0".."c3" = "name|zone|offset|change1|after1|change2|after2".
void PortalForm::readCities( const char *body, Received &received )
{
    int count = 0;
    received.citiesValid = number( body, "cities", count );
    if ( !received.citiesValid ) {
        return;
    }
    // Two names with every byte "%XX", five numbers.
    char text[256];
    if ( value( body, "zone", text, sizeof( text ) ) ) {
        TableText::copyPlain( text, received.homeZoneName, sizeof( received.homeZoneName ) );
    }
    for ( int i = 0; i < count && i < WorldClock::MaxCities; ++i ) {
        const char name[3] = { 'c', static_cast<char>( '0' + i ), '\0' };
        if ( !value( body, name, text, sizeof( text ) ) ) {
            continue;
        }
        char *fields[7] = {};
        char *rest = text;
        for ( int f = 0; f < 7 && rest != nullptr; ++f ) {
            fields[f] = rest;
            rest = strchr( rest, '|' );
            if ( rest != nullptr ) {
                *rest++ = '\0';
            }
        }
        if ( fields[6] == nullptr ) {
            continue;
        }
        WorldClock::City city = {};
        TableText::copyPlain( fields[0], city.name, sizeof( city.name ) );
        TableText::copyPlain( fields[1], city.zoneName, sizeof( city.zoneName ) );
        city.zone.offset = toInt( fields[2] );
        city.zone.changeAt[0] = toInt( fields[3] );
        city.zone.offsetAfter[0] = toInt( fields[4] );
        city.zone.changeAt[1] = toInt( fields[5] );
        city.zone.offsetAfter[1] = toInt( fields[6] );
        if ( isOffset( city.zone.offset ) && isOffset( city.zone.offsetAfter[0] ) && isOffset( city.zone.offsetAfter[1] ) ) {
            received.cities[received.cityCount++] = city;
        }
    }
}

// The day counters: "days=<count>", "d0".."d3" = "name|YYYY-MM-DD".
void PortalForm::readCounters( const char *body, Received &received )
{
    int count = 0;
    received.countersValid = number( body, "days", count );
    for ( int i = 0; i < count && i < DayCounters::MaxCounters; ++i ) {
        const char name[3] = { 'd', static_cast<char>( '0' + i ), '\0' };
        char text[96];
        if ( !value( body, name, text, sizeof( text ) ) ) {
            continue;
        }
        char *date = strrchr( text, '|' );
        int year = 0;
        int month = 0;
        int day = 0;
        if ( date == nullptr || sscanf( date + 1, "%4d-%2d-%2d", &year, &month, &day ) != 3 || year < 1 || month < 1 ||
             month > 12 || day < 1 || day > Dates::daysInMonth( year, month ) ) {
            continue;
        }
        *date = '\0';
        DayCounters::Counter &counter = received.counters[received.counterCount++];
        TableText::copyPlain( text, counter.name, sizeof( counter.name ) );
        counter.day = Dates::dayNumber( year, month, day );
    }
}

// The alarms: "alarms=<count>", "a0".."a3" = Alarms::encode's text.
void PortalForm::readAlarms( const char *body, Received &received )
{
    int count = 0;
    received.alarmsValid = number( body, "alarms", count );
    for ( int i = 0; i < count && i < Alarms::MaxAlarms; ++i ) {
        const char name[3] = { 'a', static_cast<char>( '0' + i ), '\0' };
        char text[48];
        if ( value( body, name, text, sizeof( text ) ) && Alarms::decode( text, received.alarms.alarms[received.alarms.count] ) ) {
            ++received.alarms.count;
        }
    }
}

// The face pages: FaceConfig::encode's text. Read in place: a copy of them would take 3.5 KB while the Wi-Fi leaves
// little heap.
void PortalForm::readFaces( char *body, Received &received )
{
    char *faces = strncmp( body, "faces=", 6 ) == 0 ? body : strstr( body, "&faces=" );
    if ( faces == nullptr ) {
        return;
    }
    faces = strchr( faces, '=' ) + 1;
    char *end = strchr( faces, '&' );
    if ( end != nullptr ) {
        *end = '\0';
    }
    received.facesValid = FaceConfig::decode( faces, received.faces );
    if ( end != nullptr ) {
        *end = '&';
    }
}

void PortalForm::readCard( const char *body, EmergencyCard &card )
{
    card = {};
    for ( int i = 0; i < EmergencyCard::FieldCount; ++i ) {
        // A field three times as long as it may be: every byte "%XX".
        char text[EmergencyCard::FieldSize * 3 + 8];
        if ( value( body, s_cardNames[i], text, sizeof( text ) ) ) {
            card.set( static_cast<EmergencyCard::Field>( i ), text );
        }
    }
}

void PortalForm::readNetworks( const char *body, const WifiNetworks &stored, WifiNetworks &networks )
{
    networks = {};
    for ( int i = 0; i < WifiNetworks::MaxNetworks; ++i ) {
        // Every byte may come as "%XX".
        char name[WifiNetworks::NameSize * 3];
        char password[WifiNetworks::PasswordSize * 3];
        const char nameKey[3] = { 'n', static_cast<char>( '0' + i ), '\0' };
        const char passwordKey[3] = { 'p', static_cast<char>( '0' + i ), '\0' };
        if ( !value( body, nameKey, name, sizeof( name ) ) || !value( body, passwordKey, password, sizeof( password ) ) ) {
            continue;
        }
        const int known = stored.find( name );
        networks.add( name, password[0] == '\0' && known >= 0 ? stored.networks[known].password : password );
    }
}
