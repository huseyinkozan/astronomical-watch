#pragma once

#include <cstddef>
#include <cstdint>

#include "AlarmStore.h"
#include "DayCounters.h"
#include "EmergencyCard.h"
#include "FaceConfig.h"
#include "Settings.h"
#include "WifiNetworks.h"
#include "WorldClock.h"

// Reads the forms of the setup page (Portal): "name=value&name=value", the values URL-encoded. Without ESP-IDF, so that
// the host tests feed it damaged ones. A value that cannot be right is left out, as if the page had not sent it.
class PortalForm
{
public:
    // What the page sent, taken by the main task (Portal::takeReceived).
    struct Received
    {
        bool timeValid;
        int64_t unixMs;     // browser time, estimated for the moment the request arrived
        int64_t atTimerUs;  // esp_timer time of that moment
        bool valueValid[Settings::ItemCount];
        int values[Settings::ItemCount];
        // The world clock and the own zone's IANA name; citiesValid: the page sent them.
        bool citiesValid;
        int cityCount;
        WorldClock::City cities[WorldClock::MaxCities];
        char homeZoneName[WorldClock::ZoneNameLength];
        bool placeValid;
        char place[WorldClock::NameLength];
        // The day counters; countersValid: the page sent them.
        bool countersValid;
        int counterCount;
        DayCounters::Counter counters[DayCounters::MaxCounters];
        // The alarms; alarmsValid: the page sent them (invalid entries are left out).
        bool alarmsValid;
        AlarmStore::List alarms;
        // The face pages; facesValid: the page sent them and they decoded.
        bool facesValid;
        FaceConfig::Pages faces;
        // "Show on the watch": the face page to show now (-1: none), and the portal stays on.
        int faceShow;
        bool keepRunning;
    };

    // The name of a setting (Settings::Item) and of a card's field (EmergencyCard::Field) in the forms and answers.
    static const char *settingName( int item );
    static const char *cardName( int field );

    // The save: "time=<ms since 1970>&rtt=<ms>&timeout=10&...&lat=41.0082&lon=28.9784". `body` is as before afterwards.
    static void read( char *body, int64_t arrivedUs, Received &received );

    // "name=...&blood=...&...", every field of the card.
    static void readCard( const char *body, EmergencyCard &card );

    // "n0=<name>&p0=<password>&n1=...", the whole list. An empty password keeps the one stored for that name; a new
    // network without one is open.
    static void readNetworks( const char *body, const WifiNetworks &stored, WifiNetworks &networks );

private:
    static bool value( const char *body, const char *name, char *out, size_t size );
    static bool number( const char *body, const char *name, int &out );
    static void readTime( const char *body, int64_t arrivedUs, Received &received );
    static void readSettings( const char *body, Received &received );
    static void readCities( const char *body, Received &received );
    static void readCounters( const char *body, Received &received );
    static void readAlarms( const char *body, Received &received );
    static void readFaces( char *body, Received &received );
};
