#pragma once

#include <cstdint>

#include "JsonReader.h"
#include "Passes.h"
#include "Sea.h"
#include "Seeing.h"
#include "Weather.h"
#include "WorldClock.h"
#include "esp_err.h"
#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

// One internet update (docs/internet.md): joins the strongest known network, asks for the time
// and for the weather with the zone's UTC offset, and leaves again. It runs in a task of its own and changes nothing
// itself: the main task takes the outcome and applies it. Never together with the setup portal.
class Internet
{
public:
    // The event log keeps the numbers (EventLog::Internet).
    enum Result : uint8_t
    {
        Ok = 1,
        NoNetwork = 2,      // no known network in reach
        WrongPassword = 3,
        NotJoined = 4,      // the network did not let the watch in, or gave no address
        NoAnswer = 5,       // joined, but a server did not answer (what did arrive is valid)
        Failed = 6          // the Wi-Fi did not start
    };

    struct Outcome
    {
        Result result;
        uint32_t joinedMs;  // from the start to an address, 0: never
        uint32_t totalMs;
        bool timeValid;
        int64_t unixMs;     // valid at esp_timer time atTimerUs
        int64_t atTimerUs;
        bool offsetValid;
        int offsetMinutes;
        bool weatherValid;
        Weather weather;  // without the moment it was taken
        bool seeingValid;  // asked for and answered; without it the update is still good
        Seeing seeing;     // likewise
        bool seaValid;     // asked for and answered, also that there is no sea
        Sea sea;           // likewise
        bool stationValid; // the space station's passes were searched
        Passes::Station station;
    };

    // The network stack, once after each boot; shared with the portal.
    static esp_err_t prepareNetwork();

    struct Question
    {
        const char *zoneName;  // the own zone's IANA name; empty: the offset is not asked for
        bool weather;
        bool seeing;
        bool sea;
        int latitude;          // tenths of a degree (Weather::tenths)
        int longitude;
        bool orbit;            // the space station's new elements
        bool passes;           // its passes, with the elements below when no new ones come
        Satellite::Elements elements;
        Astronomy::Observer observer;  // stays on the watch
        int64_t now;           // the watch's clock, Unix time
    };
    esp_err_t start( const Question &question );
    bool isRunning() const;

    // True once after an update ended (not for a cancelled one).
    bool take( Outcome &outcome );

    // Asks a running update to end; isRunning() tells when it has.
    void cancel();

    // Switches the radio off at once, before a deep sleep or a power-off.
    void abandon();

private:
    static void onEvent( void *user, esp_event_base_t base, int32_t id, void *data );
    static void task( void *user );
    void run( Outcome &outcome );
    Result join( int64_t deadlineUs );
    bool askTime( Outcome &outcome );
    bool askForecast( Outcome &outcome );
    void askSeeing( Outcome &outcome );
    void askSea( Outcome &outcome );
    void askOrbit( Outcome &outcome );
    void findPasses( Outcome &outcome );
    // Asks over HTTP and hands the answer to `reader` piece by piece; the bytes read, 0 without an answer.
    int fetch( const char *url, JsonReader &reader );
    // Waits for one of `bits`; 0 at the deadline or when cancelled.
    EventBits_t wait( EventBits_t bits, int64_t deadlineUs );
    bool cancelled() const;

    char m_zoneName[WorldClock::ZoneNameLength] = {};
    Question m_question = {};
    EventGroupHandle_t m_events = nullptr;
    int64_t m_deadlineUs = 0;  // no new question after it
    int m_disconnectReason = 0;
    volatile bool m_running = false;
    volatile bool m_hasOutcome = false;  // set last by the task, cleared by take()
    Outcome m_outcome = {};
};
