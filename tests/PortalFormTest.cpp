// Host tests of the setup page's forms (main/PortalForm.*). tests/portal_save_form.txt is a save of the page itself, from
// the fake watch of tools/portal_preview.py, with a counter and a place of Turkish letters filled in.
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "Dates.h"
#include "PortalForm.h"

static int s_failures = 0;
static int s_checks = 0;

static void check( const char *name, long long value, long long expected )
{
    ++s_checks;
    if ( value != expected ) {
        ++s_failures;
        printf( "FAILED: %s: %lld, expected %lld\n", name, value, expected );
    }
}

static void checkText( const char *name, const char *value, const char *expected )
{
    ++s_checks;
    if ( strcmp( value, expected ) != 0 ) {
        ++s_failures;
        printf( "FAILED: %s: \"%s\", expected \"%s\"\n", name, value, expected );
    }
}

static std::unique_ptr<PortalForm::Received> read( std::string body )
{
    std::unique_ptr<PortalForm::Received> received( new PortalForm::Received() );
    const std::string before = body;
    PortalForm::read( &body[0], 5000, *received );
    check( "the form is as before", body == before, 1 );
    return received;
}

static void testPage( const char *fileName )
{
    std::string body( 16384, '\0' );
    FILE *file = fopen( fileName, "rb" );
    if ( file == nullptr ) {
        printf( "Cannot open %s\n", fileName );
        ++s_failures;
        return;
    }
    body.resize( fread( &body[0], 1, body.size(), file ) );
    fclose( file );
    const std::unique_ptr<PortalForm::Received> received = read( body );
    check( "time", received->timeValid, 1 );
    check( "arrival", received->atTimerUs, 5000 );
    check( "timeout", received->values[Settings::DisplayTimeout], 10 );
    check( "latitude", received->values[Settings::Latitude], 41008200 );
    check( "longitude", received->values[Settings::Longitude], 28978400 );
    check( "tide off", received->values[Settings::TideInterval], -1 );
    check( "never sent by the page", received->valueValid[Settings::RtcOffset], 0 );
    checkText( "place", received->place, "Çiğdem Işığı Kö" );
    checkText( "own zone", received->homeZoneName, "Europe/Istanbul" );
    check( "cities", received->cityCount, 1 );
    checkText( "city", received->cities[0].name, "London" );
    checkText( "city's zone", received->cities[0].zoneName, "Europe/London" );
    check( "city's change", received->cities[0].zone.changeAt[0], 30103260 );
    check( "city's offset after it", received->cities[0].zone.offsetAfter[0], 60 );
    check( "counters", received->counterCount, 2 );
    checkText( "counter", received->counters[1].name, "Düğün günü ışı" );
    check( "counter's day", received->counters[1].day, Dates::dayNumber( 2027, 2, 28 ) );
    check( "alarms", received->alarms.count, 2 );
    check( "alarm's offset", received->alarms.alarms[1].offsetMinutes, -10 );
    check( "faces", received->facesValid, 1 );
    check( "face pages", received->faces.count, 24 );
    check( "no face to show", received->faceShow, -1 );
    check( "the portal closes", received->keepRunning, 0 );
}

static void testRefused()
{
    check( "nothing", read( "" )->citiesValid, 0 );
    check( "before the watch", read( "time=1600000000000" )->timeValid, 0 );
    check( "beyond the RTC", read( "time=9223372036854775807&rtt=2147483647" )->timeValid, 0 );
    check( "half the round trip", read( "time=1798629060000&rtt=100" )->unixMs, 1798629060050LL );
    check( "a value of letters", read( "timeout=abc" )->values[Settings::DisplayTimeout], 0 );
    check( "a value too long", read( "timeout=1000000000000000000000000000" )->valueValid[Settings::DisplayTimeout], 0 );
    check( "latitude nan", read( "lat=nan" )->valueValid[Settings::Latitude], 0 );
    check( "latitude 1e300", read( "lat=1e300" )->valueValid[Settings::Latitude], 0 );
    check( "a name inside another", read( "xtimeout=10" )->valueValid[Settings::DisplayTimeout], 0 );
    check( "city without its numbers", read( "cities=1&c0=A%7CB%7C60" )->cityCount, 0 );
    check( "city a week from UTC", read( "cities=1&c0=A%7CB%7C10080%7C0%7C0%7C0%7C0" )->cityCount, 0 );
    check( "30 February", read( "days=1&d0=A%7C2027-02-30" )->counterCount, 0 );
    check( "more counters than fit", read( "days=9&d0=A%7C2027-01-01&d1=A%7C2027-01-01&d2=A%7C2027-01-01&d3=A%7C2027-01-01"
                                           "&d4=A%7C2027-01-01" )->counterCount, DayCounters::MaxCounters );
    check( "alarm at 25 o'clock", read( "alarms=1&a0=0%7C25%7C0%7C0%7C0%7C31%7C1" )->alarms.count, 0 );
    check( "faces cut off", read( "faces=1,1,1" )->facesValid, 0 );
    checkText( "quotes", read( "place=a%22b%5Cc%0Ad" )->place, "a b c d" );
    checkText( "half a letter", read( "place=a%C3b%87c%C3" )->place, "a b c " );
    // 24 bytes in the place's 23: cut before the letter that does not fit whole.
    checkText( "a cut letter", read( "place=12345678901234567890ab%C3%87" )->place, "12345678901234567890ab" );
    checkText( "all letters of two bytes", read( "place=%C3%87%C3%87%C3%87%C3%87%C3%87%C3%87%C3%87%C3%87%C3%87%C3%87%C3%87" )->place,
               "ÇÇÇÇÇÇÇÇÇÇÇ" );
    checkText( "a percent at the end", read( "place=50%" )->place, "50%" );
}

static void testCardAndNetworks()
{
    EmergencyCard card = {};
    PortalForm::readCard( "name=Ay%C5%9Fe&blood=A+Rh%2B&phone=%2B90+555", card );
    checkText( "card's name", card.fields[EmergencyCard::Name], "Ayşe" );
    checkText( "card's blood type", card.fields[EmergencyCard::BloodType], "A Rh+" );
    checkText( "card's phone", card.fields[EmergencyCard::ContactPhone], "+90 555" );
    checkText( "card's note", card.fields[EmergencyCard::Note], "" );

    WifiNetworks stored = {};
    stored.add( "Home", "old password" );
    WifiNetworks networks = {};
    PortalForm::readNetworks( "n0=Home&p0=&n1=Caf%26e&p1=a%3Db%26c%2Bd+e&n2=Open&p2=&n3=Short&p3=1234", stored, networks );
    check( "networks", networks.count, 3 );
    checkText( "the stored password stays", networks.networks[0].password, "old password" );
    checkText( "name with an ampersand", networks.networks[1].name, "Caf&e" );
    checkText( "password with signs", networks.networks[1].password, "a=b&c+d e" );
    checkText( "open network", networks.networks[2].password, "" );
}

int main( int argc, char **argv )
{
    testPage( argc > 1 ? argv[1] : "tests/portal_save_form.txt" );
    testRefused();
    testCardAndNetworks();
    printf( "Portal's forms: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
