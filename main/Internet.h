#pragma once

#include <atomic>
#include <cstdint>

#include "Asteroids.h"
#include "Comet.h"
#include "AnswerReader.h"
#include "Launches.h"
#include "NetworkLog.h"
#include "FmList.h"
#include "ShortList.h"
#include "Passes.h"
#include "Quakes.h"
#include "Radar.h"
#include "Air.h"
#include "TideLevels.h"
#include "Sea.h"
#include "Seeing.h"
#include "SpaceWeather.h"
#include "SyncRules.h"
#include "WifiNetworks.h"
#include "Weather.h"
#include "WorldClock.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

struct PictureWork;  // for the radar's pictures (Internet.cpp)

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

    // The parts of an update, in their order.
    enum Step : uint8_t
    {
        JoinStep,
        TimeStep,
        ForecastStep,
        SeeingStep,
        SeaStep,
        AirStep,
        TideStep,
        OrbitStep,
        MagneticStep,
        SunStep,
        QuakesStep,
        AsteroidsStep,
        LaunchesStep,
        CometStep,
        FmStep,
        ShortStep,
        RadarStep,
        PassesStep,
        StepCount
    };

    // How far a running update is, for the setup part.
    struct Progress
    {
        Step step;
        int number;  // from 1
        int count;   // only the steps this update makes
    };

    struct Outcome
    {
        Result result;
        SyncRules::Channels channels;  // Question::channels with what this update saw
        NetworkLog::Entry log;         // the network's part of it; main.cpp fills in the rest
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
        bool airValid;
        Air air;           // likewise
        bool tideValid;    // also that there is none
        TideLevels tide;   // likewise
        bool stationValid[Passes::StationCount];  // the station's passes were searched
        Passes::Station stations[Passes::StationCount];
        bool sunValid;     // asked for and answered
        SpaceWeather::Sun sun;
        bool magneticValid;
        SpaceWeather::Magnetic magnetic;
        bool quakesValid;  // asked for and answered, also that there were none
        Quakes quakes;
        bool asteroidsValid;
        Asteroids asteroids;
        bool launchesValid;
        Launches launches;
        bool cometValid;  // asked for and answered, also that there is none
        Comet comet;
        // The FM stations around the place; its new owner frees it (heap_caps_free). Null: none came.
        FmList *fm;
        // The short wave broadcasts, likewise.
        ShortList *shortWave;
        // Of a question for the radar alone; its new owner frees it (heap_caps_free). Null: none came.
        bool radarAsked;
        uint8_t *flashes;  // for Radar::flashes
    };

    // The network stack, once after each boot; shared with the portal.
    static esp_err_t prepareNetwork();

    struct Question
    {
        const char *zoneName;  // the own zone's IANA name; empty: the offset is not asked for
        bool weather;
        bool seeing;
        bool sea;
        bool air;
        bool tide;
        int latitude;          // tenths of a degree (Weather::tenths)
        int longitude;
        bool orbit[Passes::StationCount];   // the station's new elements
        bool sun;              // spots and flares
        bool magnetic;         // Kp
        bool quakes;
        Quakes::Limits quakeLimits;
        bool asteroids;
        bool launches;
        bool comet;
        int fmArea;            // the FM stations of FMbassy::area, 0: not asked for
        int shortSeason;       // the short wave broadcasts of EiBi::season, 0: not asked for
        bool shortBefore;      // else those of the season before: there is no list yet
        // Pictures of the rain radar, 0: none. Else nothing but them is asked for: the wearer waits.
        int radarFrames;
        bool passes[Passes::StationCount];  // its passes, with the elements below when no new ones come
        Satellite::Elements elements[Passes::StationCount];
        Astronomy::Observer observer;  // stays on the watch
        SyncRules::Channels channels;  // where to look for the networks first
        bool allChannels;      // scan all of them at once
        int weakestSignal;     // dBm
        int64_t now;           // the watch's clock, Unix time
    };
    esp_err_t start( const Question &question );
    bool isRunning() const;
    Progress progress() const;
    // Of a question for the radar, by the time its parts take.
    int radarPercent() const;
    bool asksRadar() const;
    // Its pictures, once, already while the lightning is asked for; the caller frees them (heap_caps_free). Null: none yet.
    Radar *takeRadar();

    // Once after an update ended (not for a cancelled one), valid until the next start(); else null.
    const Outcome *take();

    // Asks a running update to end; isRunning() tells when it has.
    void cancel();

    // Switches the radio off at once, before a deep sleep or a power-off.
    void abandon();

private:
    static void onEvent( void *user, esp_event_base_t base, int32_t id, void *data );
    static void task( void *user );
    void run( Outcome &outcome );
    // The questions once joined.
    Result askAll( Outcome &outcome );
    Result askRadar( Outcome &outcome );
    void askLightning( Outcome &outcome, PictureWork &work );
    bool wanted( Step step ) const;
    // Notes the step for progress() and for a crash.
    void begin( Step step );
    // What the scans found: the strongest access point of each known network.
    struct Found
    {
        wifi_ap_record_t best[WifiNetworks::MaxNetworks];
        bool seen[WifiNetworks::MaxNetworks];
        bool any;
        bool otherSecurity;
        uint16_t hiddenChannels;
        // The strongest known network, also when it is too weak; signal 0: none.
        int8_t signal;
        uint8_t network;
        uint8_t channel;
    };
    Result join( int64_t deadlineUs, SyncRules::Channels &channels, NetworkLog::Entry &log );
    // Result Ok: the scan ended, whatever it found.
    Result scan( wifi_scan_config_t &config, const WifiNetworks &networks, int64_t deadlineUs, SyncRules::Channels &channels, Found &found );
    bool askTime( Outcome &outcome );
    bool askForecast( Outcome &outcome );
    void askSeeing( Outcome &outcome );
    void askSea( Outcome &outcome );
    void askAir( Outcome &outcome );
    void askTide( Outcome &outcome );
    void askOrbit( Outcome &outcome );
    void askSun( Outcome &outcome );
    void askMagnetic( Outcome &outcome );
    void askQuakes( Outcome &outcome );
    void askAsteroids( Outcome &outcome );
    void askLaunches( Outcome &outcome );
    void askComet( Outcome &outcome );
    void askFm( Outcome &outcome );
    void askShort( Outcome &outcome );
    void findPasses( Outcome &outcome, int station );
    // Asks over HTTP or HTTPS and hands the answer to `reader` piece by piece; the bytes read, 0 without an answer. `keep`
    // leaves the connection open for the next question to the same server: a new HTTPS one costs most of its time.
    int fetch( const char *url, AnswerReader &reader, bool keep = false );
    void closeConnection();
    // Waits for one of `bits`; 0 at the deadline or when cancelled.
    EventBits_t wait( EventBits_t bits, int64_t deadlineUs );
    bool cancelled() const;

    char m_zoneName[WorldClock::ZoneNameLength] = {};
    Question m_question = {};
    EventGroupHandle_t m_events = nullptr;
    int64_t m_deadlineUs = 0;  // no new question after it
    int m_disconnectReason = 0;
    esp_http_client_handle_t m_client = nullptr;  // a connection kept open
    int m_status = 0;                             // of the last answer
    bool m_whole = false;                         // it came to its end
    volatile Step m_step = JoinStep;
    std::atomic<Radar *> m_radar = nullptr;
    volatile int m_radarDone = 0;  // quarters of a second, as measured
    volatile bool m_running = false;
    volatile bool m_hasOutcome = false;  // set last by the task, cleared by take()
    Outcome m_outcome = {};
};
