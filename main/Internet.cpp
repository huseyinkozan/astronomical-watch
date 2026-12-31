#include "Internet.h"

#include <cstdio>
#include <cstring>

#include "CelesTrak.h"
#include "CrashNote.h"
#include "Cobs.h"
#include "Emsc.h"
#include "EiBi.h"
#include "FMbassy.h"
#include "JplCad.h"
#include "LaunchLibrary.h"
#include "NoaaSwpc.h"
#include "OpenMeteo.h"
#include "RadarPicture.h"
#include "EumetView.h"
#include "RainViewer.h"
#include "SevenTimer.h"
#include "SyncRules.h"
#include "WifiNetworks.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "miniz.h"
#include "freertos/task.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"

static const char *TAG = "internet";

static const EventBits_t s_scanDone = 1 << 0;
static const EventBits_t s_haveAddress = 1 << 1;
static const EventBits_t s_disconnected = 1 << 2;
static const EventBits_t s_cancel = 1 << 3;

// The joining as a whole (the scan takes about 2.5 s of it), and one network's share.
static const int64_t s_joinUs = 20 * 1000000LL;
static const int64_t s_oneJoinUs = 9 * 1000000LL;
// The whole update: no new question after it.
static const int64_t s_updateUs = 30 * 1000000LL;
static const int s_answerMs = 2000;
// An HTTPS answer is asked for in parts of this size: a server encrypts up to 16 KB as one block, which has to fit the
// internal heap in one piece, and few servers agree to smaller ones.
static const int s_partSize = 4096;
// What the parts of a question for the radar take, in quarters of a second (docs/internet.md).
static const int s_radarSearch = 1;
static const int s_radarJoin = 8;
static const int s_radarList = 1;
static const int s_radarPicture = 2;  // each, and that of where radars see
static const int s_radarSecure = 3;    // the lightning's server, over HTTPS
static const int s_radarFlashes = 3;   // each of its pictures
// More than any service sends (the longest are the FM lists, up to 890 KB): the rest of such an answer is not waited for.
static const int s_longestAnswer = 1024 * 1024;
// The radio lists get this long each after the rest of the update: twice a year, with the display on or on USB.
static const int64_t s_listUs = 60 * 1000000LL;
// The lightning comes to a radar picture that shows already.
static const int64_t s_lightningUs = 12 * 1000000LL;
static const int s_noContent = 204;  // HTTP: answered, with nothing to tell

// Public time servers open to every device; pool.ntp.org asks makers for a zone of their own.
static const char *const s_timeServers[2] = { "time.cloudflare.com", "time.google.com" };

esp_err_t Internet::prepareNetwork()
{
    static bool s_ready = false;
    if ( s_ready ) {
        return ESP_OK;
    }
    esp_err_t err = esp_netif_init();
    if ( err == ESP_OK ) {
        err = esp_event_loop_create_default();
    }
    s_ready = err == ESP_OK;
    if ( !s_ready ) {
        ESP_LOGE( TAG, "Network init failed: %s", esp_err_to_name( err ) );
    }
    return err;
}

esp_err_t Internet::start( const Question &question )
{
    if ( m_running ) {
        return ESP_ERR_INVALID_STATE;
    }
    if ( m_events == nullptr ) {
        m_events = xEventGroupCreate();
    }
    if ( m_events == nullptr ) {
        return ESP_ERR_NO_MEM;
    }
    xEventGroupClearBits( m_events, s_scanDone | s_haveAddress | s_disconnected | s_cancel );
    if ( m_hasOutcome ) {
        heap_caps_free( m_outcome.flashes );  // never taken
        heap_caps_free( m_outcome.fm );
        heap_caps_free( m_outcome.shortWave );
    }
    heap_caps_free( takeRadar() );
    snprintf( m_zoneName, sizeof( m_zoneName ), "%s", question.zoneName != nullptr ? question.zoneName : "" );
    m_question = question;
    m_question.zoneName = m_zoneName;
    m_step = JoinStep;
    m_radarDone = 0;
    m_hasOutcome = false;
    m_running = true;
    if ( xTaskCreate( task, "internet", 12288, this, 2, nullptr ) != pdPASS ) {
        m_running = false;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

bool Internet::isRunning() const
{
    return m_running;
}

bool Internet::wanted( Step step ) const
{
    switch ( step ) {
    case TimeStep:
        return m_question.radarFrames == 0;
    case ForecastStep:
        return m_question.weather || m_zoneName[0] != '\0';
    case SeeingStep:
        return m_question.seeing;
    case SeaStep:
        return m_question.sea;
    case AirStep:
        return m_question.air;
    case TideStep:
        return m_question.tide;
    case OrbitStep:
        return m_question.orbit[Passes::Iss] || m_question.orbit[Passes::Tiangong];
    case MagneticStep:
        return m_question.magnetic;
    case SunStep:
        return m_question.sun;
    case QuakesStep:
        return m_question.quakes;
    case AsteroidsStep:
        return m_question.asteroids;
    case LaunchesStep:
        return m_question.launches;
    case CometStep:
        return m_question.comet;
    case FmStep:
        return m_question.fmArea != 0;
    case ShortStep:
        return m_question.shortSeason != 0;
    case RadarStep:
        return m_question.radarFrames > 0;
    case PassesStep:
        return m_question.passes[Passes::Iss] || m_question.passes[Passes::Tiangong];
    default:
        return true;
    }
}

void Internet::begin( Step step )
{
    static const char *s_names[StepCount] = { "join", "time", "forecast", "seeing", "sea", "air", "tide", "orbit", "magnetic",
                                              "sun", "quakes", "asteroids", "launches", "comet", "fm", "short wave", "radar", "passes" };
    m_step = step;
    CrashNote::work( CrashNote::Internet, s_names[step] );
}

bool Internet::asksRadar() const
{
    return m_question.radarFrames > 0;
}

Radar *Internet::takeRadar()
{
    return m_radar.exchange( nullptr );
}

int Internet::radarPercent() const
{
    return m_radarDone * 100 / ( s_radarSearch + s_radarJoin + s_radarList + s_radarPicture * ( 1 + m_question.radarFrames ) + s_radarSecure +
                                 s_radarFlashes * EumetView::PictureCount );
}

Internet::Progress Internet::progress() const
{
    Progress progress = { m_step, 0, 0 };
    for ( int i = 0; i < StepCount; ++i ) {
        if ( wanted( static_cast<Step>( i ) ) ) {
            ++progress.count;
            progress.number += i <= progress.step ? 1 : 0;
        }
    }
    return progress;
}

const Internet::Outcome *Internet::take()
{
    if ( !m_hasOutcome ) {
        return nullptr;
    }
    m_hasOutcome = false;
    return &m_outcome;
}

void Internet::cancel()
{
    if ( m_running ) {
        xEventGroupSetBits( m_events, s_cancel );
    }
}

void Internet::abandon()
{
    if ( m_running ) {
        cancel();
        esp_wifi_stop();
    }
}

bool Internet::cancelled() const
{
    return ( xEventGroupGetBits( m_events ) & s_cancel ) != 0;
}

EventBits_t Internet::wait( EventBits_t bits, int64_t deadlineUs )
{
    const int64_t leftUs = deadlineUs - esp_timer_get_time();
    const TickType_t ticks = leftUs > 0 ? pdMS_TO_TICKS( leftUs / 1000 ) : 0;
    const EventBits_t set = xEventGroupWaitBits( m_events, bits | s_cancel, pdFALSE, pdFALSE, ticks );
    return ( set & s_cancel ) != 0 ? 0 : set & bits;
}

void Internet::onEvent( void *user, esp_event_base_t base, int32_t id, void *data )
{
    Internet *internet = static_cast<Internet *>( user );
    if ( base == IP_EVENT ) {
        xEventGroupSetBits( internet->m_events, s_haveAddress );
    } else if ( id == WIFI_EVENT_SCAN_DONE ) {
        xEventGroupSetBits( internet->m_events, s_scanDone );
    } else if ( id == WIFI_EVENT_STA_DISCONNECTED ) {
        internet->m_disconnectReason = static_cast<wifi_event_sta_disconnected_t *>( data )->reason;
        xEventGroupSetBits( internet->m_events, s_disconnected );
    }
}

void Internet::task( void *user )
{
    Internet *internet = static_cast<Internet *>( user );
    // In place, nobody reads it before m_hasOutcome: it is too long for the stacks, so not `= {}` through a copy either.
    Outcome &outcome = internet->m_outcome;
    memset( static_cast<void *>( &outcome ), 0, sizeof( outcome ) );
    outcome.result = Failed;
    outcome.channels = internet->m_question.channels;
    outcome.log.flags = internet->m_question.allChannels                             ? NetworkLog::Thorough
                        : internet->m_question.weakestSignal < SyncRules::StrongSignal ? NetworkLog::LowLimit
                                                                                       : 0;
    const int64_t startUs = esp_timer_get_time();
    outcome.radarAsked = internet->m_question.radarFrames > 0;
    internet->run( outcome );
    CrashNote::work( CrashNote::Internet, "" );
    outcome.totalMs = static_cast<uint32_t>( ( esp_timer_get_time() - startUs ) / 1000 );
    ESP_LOGI( TAG, "Update ended: result %d, joined after %u ms, %u ms in all, stack free %u", outcome.result,
              static_cast<unsigned>( outcome.joinedMs ), static_cast<unsigned>( outcome.totalMs ),
              static_cast<unsigned>( uxTaskGetStackHighWaterMark( nullptr ) ) );
    if ( !internet->cancelled() ) {
        internet->m_hasOutcome = true;
    } else {
        heap_caps_free( internet->takeRadar() );
        heap_caps_free( outcome.flashes );
        heap_caps_free( outcome.fm );
        heap_caps_free( outcome.shortWave );
    }
    internet->m_running = false;
    vTaskDelete( nullptr );
}

void Internet::run( Outcome &outcome )
{
    if ( prepareNetwork() != ESP_OK ) {
        return;
    }
    const int64_t startUs = esp_timer_get_time();
    m_deadlineUs = startUs + s_updateUs;
    esp_netif_t *netif = esp_netif_create_default_wifi_sta();
    wifi_init_config_t initConfig = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t err = esp_wifi_init( &initConfig );
    esp_event_handler_instance_t wifiHandler = nullptr;
    esp_event_handler_instance_t addressHandler = nullptr;
    esp_event_handler_instance_register( WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, this, &wifiHandler );
    esp_event_handler_instance_register( IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, this, &addressHandler );
    if ( err == ESP_OK ) {
        // The passwords stay in the watch's own list only.
        err = esp_wifi_set_storage( WIFI_STORAGE_RAM );
    }
    if ( err == ESP_OK ) {
        err = esp_wifi_set_mode( WIFI_MODE_STA );
    }
    if ( err == ESP_OK ) {
        err = esp_wifi_start();
    }
    if ( err == ESP_OK ) {
        // A few seconds at full power end sooner than with the modem's naps.
        esp_wifi_set_ps( WIFI_PS_NONE );
        begin( JoinStep );
        outcome.result = join( startUs + s_joinUs, outcome.channels, outcome.log );
    } else {
        ESP_LOGE( TAG, "Wi-Fi start failed: %s", esp_err_to_name( err ) );
    }
    if ( outcome.result == Ok ) {
        outcome.joinedMs = static_cast<uint32_t>( ( esp_timer_get_time() - startUs ) / 1000 );
        outcome.result = m_question.radarFrames > 0 ? askRadar( outcome ) : askAll( outcome );
    }
    esp_event_handler_instance_unregister( WIFI_EVENT, ESP_EVENT_ANY_ID, wifiHandler );
    esp_event_handler_instance_unregister( IP_EVENT, IP_EVENT_STA_GOT_IP, addressHandler );
    esp_wifi_disconnect();
    esp_wifi_stop();
    esp_wifi_deinit();
    esp_netif_destroy_default_wifi( netif );
    // With the radio off: it takes a while.
    if ( wanted( PassesStep ) && outcome.joinedMs != 0 ) {
        begin( PassesStep );
        for ( int i = 0; i < Passes::StationCount; ++i ) {
            if ( m_question.passes[i] ) {
                findPasses( outcome, i );
            }
        }
    }
}

Internet::Result Internet::askAll( Outcome &outcome )
{
    begin( TimeStep );
    const bool timeGood = askTime( outcome );
    bool forecastGood = true;
    if ( wanted( ForecastStep ) ) {
        begin( ForecastStep );
        forecastGood = askForecast( outcome );
    }
    if ( wanted( SeeingStep ) ) {
        begin( SeeingStep );
        askSeeing( outcome );
    }
    if ( wanted( SeaStep ) ) {
        begin( SeaStep );
        askSea( outcome );
    }
    if ( wanted( AirStep ) ) {
        begin( AirStep );
        askAir( outcome );
    }
    if ( wanted( TideStep ) ) {
        begin( TideStep );
        askTide( outcome );
    }
    for ( int i = 0; i < Passes::StationCount; ++i ) {
        outcome.stations[i].elements = m_question.elements[i];
    }
    if ( wanted( OrbitStep ) ) {
        begin( OrbitStep );
        askOrbit( outcome );
    }
    const int64_t secureUs = esp_timer_get_time();
    if ( wanted( MagneticStep ) ) {
        begin( MagneticStep );
        askMagnetic( outcome );
    }
    if ( wanted( SunStep ) ) {
        begin( SunStep );
        askSun( outcome );
    }
    if ( wanted( QuakesStep ) ) {
        begin( QuakesStep );
        askQuakes( outcome );
    }
    if ( wanted( AsteroidsStep ) ) {
        begin( AsteroidsStep );
        askAsteroids( outcome );
    }
    if ( wanted( LaunchesStep ) ) {
        begin( LaunchesStep );
        askLaunches( outcome );
    }
    if ( wanted( CometStep ) ) {
        begin( CometStep );
        askComet( outcome );
    }
    if ( wanted( FmStep ) ) {
        begin( FmStep );
        askFm( outcome );
    }
    if ( wanted( ShortStep ) ) {
        begin( ShortStep );
        askShort( outcome );
    }
    closeConnection();
    const int secureMs = static_cast<int>( ( esp_timer_get_time() - secureUs ) / 1000 );
    ESP_LOGI( TAG, "HTTPS part: %d ms, least internal heap so far %u", secureMs,
              static_cast<unsigned>( heap_caps_get_minimum_free_size( MALLOC_CAP_INTERNAL ) ) );
    return timeGood && forecastGood ? Ok : NoAnswer;
}

static_assert( SyncRules::NetworkCount == WifiNetworks::MaxNetworks, "a channel per network" );

Internet::Result Internet::scan( wifi_scan_config_t &config, const WifiNetworks &networks, int64_t deadlineUs, SyncRules::Channels &channels, Found &found )
{
    config.show_hidden = true;
    xEventGroupClearBits( m_events, s_scanDone );
    const esp_err_t err = esp_wifi_scan_start( &config, false );
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Scan failed: %s", esp_err_to_name( err ) );
        return Failed;
    }
    if ( wait( s_scanDone, deadlineUs ) == 0 ) {
        esp_wifi_scan_stop();
        esp_wifi_clear_ap_list();
        return NoNetwork;
    }
    wifi_ap_record_t record = {};
    while ( esp_wifi_scan_get_ap_record( &record ) == ESP_OK ) {
        if ( record.ssid[0] == '\0' ) {
            found.hiddenChannels |= 1U << record.primary;
            continue;
        }
        const int known = networks.find( reinterpret_cast<const char *>( record.ssid ) );
        if ( known < 0 ) {
            continue;
        }
        // An open network with a stored one's name is not it, and a password missing here cannot
        // be guessed.
        const bool open = record.authmode == WIFI_AUTH_OPEN;
        if ( open != ( networks.networks[known].password[0] == '\0' ) ) {
            found.otherSecurity = true;
            continue;
        }
        if ( found.signal == 0 || record.rssi > found.signal ) {
            found.signal = record.rssi;
            found.network = static_cast<uint8_t>( known + 1 );
            found.channel = record.primary;
        }
        // Also of a weak one: it is looked for there when the watch is nearer.
        if ( !found.seen[known] ) {
            channels.of[known] = record.primary;
        }
        if ( record.rssi < m_question.weakestSignal ) {
            ESP_LOGI( TAG, "Network %d of the list is too weak: %d dBm", known + 1, record.rssi );
            continue;
        }
        if ( !found.seen[known] || record.rssi > found.best[known].rssi ) {
            found.best[known] = record;
            channels.of[known] = record.primary;
            found.seen[known] = true;
            found.any = true;
        }
    }
    esp_wifi_clear_ap_list();
    return Ok;
}

Internet::Result Internet::join( int64_t deadlineUs, SyncRules::Channels &channels, NetworkLog::Entry &log )
{
    WifiNetworks networks;
    networks.load();
    if ( networks.count == 0 ) {
        return NoNetwork;
    }
    Found found = {};
    const bool all = m_question.allChannels || SyncRules::scansAll( channels, m_question.now );
    // By its name on its last channel (0.1 to 0.2 s): the network joined last, then the others.
    const int last = channels.last < networks.count ? channels.last : 0;
    for ( int i = -1; i < networks.count && !m_question.allChannels && !found.any; ++i ) {
        const int network = i < 0 ? last : i;
        if ( i == last || channels.of[network] == 0 ) {
            continue;
        }
        wifi_scan_config_t config = {};
        config.ssid = reinterpret_cast<uint8_t *>( networks.networks[network].name );
        config.channel = channels.of[network];
        const Result result = scan( config, networks, deadlineUs, channels, found );
        if ( result != Ok ) {
            return result;
        }
        if ( found.any ) {
            log.foundBy = i < 0 ? NetworkLog::LastChannel : NetworkLog::KnownChannel;
        }
    }
    // Then all channels (2.5 s); where some networks hide their names, each known one not found is
    // called by its name there.
    wifi_scan_config_t config = {};
    for ( int i = -1; i < networks.count && all && ( i >= 0 || !found.any ); ++i ) {
        if ( i >= 0 ) {
            if ( found.hiddenChannels == 0 || found.seen[i] ) {
                continue;
            }
            config.ssid = reinterpret_cast<uint8_t *>( networks.networks[i].name );
            config.channel_bitmap.ghz_2_channels = found.hiddenChannels;
        } else {
            channels.scannedAt = m_question.now;
            log.scansOfAll = 1;
        }
        const Result result = scan( config, networks, deadlineUs, channels, found );
        if ( result != Ok ) {
            return result;
        }
    }
    if ( found.any && log.foundBy == NetworkLog::NotFound ) {
        log.foundBy = NetworkLog::AllChannels;
    }
    log.searchMs = static_cast<uint32_t>( ( esp_timer_get_time() - ( deadlineUs - s_joinUs ) ) / 1000 );
    log.signal = found.signal;
    log.network = found.network;
    log.channel = found.channel;
    ESP_LOGI( TAG, "Scanned %s after %u ms, channels with hidden networks: 0x%04x", log.scansOfAll != 0 ? "all channels" : "the known channels",
              static_cast<unsigned>( log.searchMs ), found.hiddenChannels );

    m_radarDone = s_radarSearch;
    Result result = found.otherSecurity ? WrongPassword : NoNetwork;
    bool again = false;
    while ( !cancelled() && esp_timer_get_time() < deadlineUs ) {
        int next = -1;
        for ( int i = 0; i < networks.count; ++i ) {
            if ( found.seen[i] && ( next < 0 || found.best[i].rssi > found.best[next].rssi ) ) {
                next = i;
            }
        }
        if ( next < 0 ) {
            break;
        }
        found.seen[next] = false;
        const WifiNetworks::Network &network = networks.networks[next];
        wifi_config_t config = {};
        // Neither field needs its final 0 at full length.
        memcpy( config.sta.ssid, found.best[next].ssid, sizeof( config.sta.ssid ) );
        memcpy( config.sta.password, network.password, strnlen( network.password, sizeof( config.sta.password ) ) );
        memcpy( config.sta.bssid, found.best[next].bssid, sizeof( config.sta.bssid ) );
        config.sta.bssid_set = true;
        config.sta.channel = found.best[next].primary;
        config.sta.threshold.authmode = network.password[0] == '\0' ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA_PSK;
        config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
        xEventGroupClearBits( m_events, s_haveAddress | s_disconnected );
        m_disconnectReason = 0;
        if ( esp_wifi_set_config( WIFI_IF_STA, &config ) != ESP_OK || esp_wifi_connect() != ESP_OK ) {
            result = NotJoined;
            continue;
        }
        const int64_t oneUs = esp_timer_get_time() + s_oneJoinUs;
        const EventBits_t bits = wait( s_haveAddress | s_disconnected, oneUs < deadlineUs ? oneUs : deadlineUs );
        if ( ( bits & s_haveAddress ) != 0 ) {
            ESP_LOGI( TAG, "Joined network %d of the list, %d dBm", next + 1, found.best[next].rssi );
            channels.last = static_cast<uint8_t>( next );
            log.signal = found.best[next].rssi;
            log.network = static_cast<uint8_t>( next + 1 );
            log.channel = found.best[next].primary;
            return Ok;
        }
        const bool wrong = m_disconnectReason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                           m_disconnectReason == WIFI_REASON_AUTH_FAIL ||
                           m_disconnectReason == WIFI_REASON_HANDSHAKE_TIMEOUT;
        ESP_LOGW( TAG, "Network %d of the list not joined: reason %d", next + 1, m_disconnectReason );
        result = wrong ? WrongPassword : NotJoined;
        // A lost packet looks the same as a wrong password: only a second try tells.
        if ( wrong && !again ) {
            again = true;
            found.seen[next] = true;
        }
        esp_wifi_disconnect();
        // Its own event must not end the next network's wait.
        vTaskDelay( pdMS_TO_TICKS( 100 ) );
    }
    return result;
}

// One NTP question (RFC 5905, client mode). ESP-IDF's SNTP client would set the system clock,
// whose steady run the always-on timing relies on (systemUs() in main.cpp).
bool Internet::askTime( Outcome &outcome )
{
    int64_t bestTripUs = 0;
    for ( int i = 0; i < 4 && !cancelled() && esp_timer_get_time() < m_deadlineUs; ++i ) {
        addrinfo hints = {};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        addrinfo *address = nullptr;
        if ( getaddrinfo( s_timeServers[i / 2], "123", &hints, &address ) != 0 || address == nullptr ) {
            continue;
        }
        const int socketId = socket( AF_INET, SOCK_DGRAM, 0 );
        bool good = false;
        if ( socketId >= 0 ) {
            timeval timeout = {};
            timeout.tv_sec = s_answerMs / 1000;
            setsockopt( socketId, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof( timeout ) );
            uint8_t packet[SyncRules::NtpSize] = {};
            packet[0] = 0x23;  // version 4, client
            // Random instead of the time: only a true answer brings it back.
            uint8_t cookie[8];
            esp_fill_random( cookie, sizeof( cookie ) );
            memcpy( packet + 40, cookie, sizeof( cookie ) );
            const int64_t sentUs = esp_timer_get_time();
            int64_t unixMs = 0;
            if ( sendto( socketId, packet, sizeof( packet ), 0, address->ai_addr, address->ai_addrlen ) == sizeof( packet ) &&
                 recv( socketId, packet, sizeof( packet ), 0 ) == sizeof( packet ) &&
                 SyncRules::parseNtp( packet, cookie, unixMs ) ) {
                const int64_t tripUs = esp_timer_get_time() - sentUs;
                good = true;
                if ( !outcome.timeValid || tripUs < bestTripUs ) {
                    bestTripUs = tripUs;
                    outcome.timeValid = true;
                    outcome.unixMs = unixMs;
                    // The answer left the server about halfway.
                    outcome.atTimerUs = sentUs + tripUs / 2;
                }
            }
            close( socketId );
        }
        freeaddrinfo( address );
        // The first trip includes the address lookups on the way; a second one from the same
        // server is enough.
        if ( good && i % 2 == 1 ) {
            break;
        }
    }
    ESP_LOGI( TAG, "Time: %s, %d ms there and back", outcome.timeValid ? "answered" : "no answer",
              static_cast<int>( bestTripUs / 1000 ) );
    return outcome.timeValid;
}

int Internet::fetch( const char *url, AnswerReader &reader, bool keep )
{
    m_whole = false;
    if ( cancelled() || esp_timer_get_time() >= m_deadlineUs ) {
        closeConnection();
        return 0;
    }
    if ( m_client == nullptr ) {
        esp_http_client_config_t config = {};
        config.url = url;
        config.timeout_ms = 5000;
        // The request line holds the whole address.
        config.buffer_size_tx = 1024;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        m_client = esp_http_client_init( &config );
    } else if ( esp_http_client_set_url( m_client, url ) != ESP_OK ) {
        closeConnection();
    }
    if ( m_client == nullptr ) {
        return 0;
    }
    const bool secure = strncmp( url, "https", 5 ) == 0;
    int status = 0;
    int received = 0;
    int part = 0;
    do {
        if ( secure ) {
            char range[32];
            snprintf( range, sizeof( range ), "bytes=%d-%d", received, received + s_partSize - 1 );
            esp_http_client_set_header( m_client, "Range", range );
        }
        status = 0;
        part = 0;
        if ( esp_http_client_open( m_client, 0 ) == ESP_OK && esp_http_client_fetch_headers( m_client ) >= 0 ) {
            status = esp_http_client_get_status_code( m_client );
            char piece[256];
            int read = 0;
            while ( ( status == 200 || status == 206 ) && !cancelled() && esp_timer_get_time() < m_deadlineUs && received + part < s_longestAnswer &&
                    ( read = esp_http_client_read( m_client, piece, sizeof( piece ) ) ) > 0 ) {
                reader.feed( piece, read );
                part += read;
            }
        }
        received += part;
        // A server that knows no parts sent the whole (200).
    } while ( status == 206 && part == s_partSize && received < s_longestAnswer && !reader.enough() );
    // 416: the answer ended with the part before.
    m_status = status;
    const bool good = status == 200 || status == s_noContent || status == 206 || ( status == 416 && received > 0 );
    if ( !good ) {
        ESP_LOGW( TAG, "HTTP status %d", status );
    }
    m_whole = good && received < s_longestAnswer && ( status == 416 || esp_http_client_is_complete_data_received( m_client ) );
    // Only after a whole answer is the next one on this connection its own.
    if ( !keep || !good || status == 416 || received >= s_longestAnswer || !esp_http_client_is_complete_data_received( m_client ) ) {
        closeConnection();
    }
    return received;
}

void Internet::closeConnection()
{
    if ( m_client != nullptr ) {
        esp_http_client_cleanup( m_client );
        m_client = nullptr;
    }
}

// How steady and clear the air is. Not part of the update's result: without it the sky page shows "--".
void Internet::askSeeing( Outcome &outcome )
{
    char url[160];
    if ( SevenTimer::url( m_question.latitude, m_question.longitude, url, sizeof( url ) ) == 0 ) {
        return;
    }
    SevenTimer answer( outcome.seeing );
    const int received = fetch( url, answer );
    outcome.seeingValid = answer.complete();
    outcome.seeing.latitude = static_cast<int16_t>( m_question.latitude );
    outcome.seeing.longitude = static_cast<int16_t>( m_question.longitude );
    ESP_LOGI( TAG, "Seeing: %d bytes, %s", received, outcome.seeingValid ? "complete" : "not complete" );
}

// The sea, or that there is none. Not part of the update's result either.
void Internet::askSea( Outcome &outcome )
{
    char url[320];
    if ( OpenMeteoSea::url( m_question.latitude, m_question.longitude, url, sizeof( url ) ) == 0 ) {
        return;
    }
    OpenMeteoSea answer( outcome.sea );
    const int received = fetch( url, answer );
    outcome.seaValid = answer.complete();
    outcome.sea.latitude = static_cast<int16_t>( m_question.latitude );
    outcome.sea.longitude = static_cast<int16_t>( m_question.longitude );
    ESP_LOGI( TAG, "Sea: %d bytes, %s", received,
              !outcome.seaValid ? "not complete" : ( outcome.sea.exists ? "complete" : "none at this place" ) );
}

// The air quality. Not part of the update's result either.
void Internet::askAir( Outcome &outcome )
{
    char url[320];
    if ( OpenMeteoAir::url( m_question.latitude, m_question.longitude, url, sizeof( url ) ) == 0 ) {
        return;
    }
    OpenMeteoAir answer( outcome.air );
    const int received = fetch( url, answer );
    outcome.airValid = answer.complete();
    outcome.air.latitude = static_cast<int16_t>( m_question.latitude );
    outcome.air.longitude = static_cast<int16_t>( m_question.longitude );
    ESP_LOGI( TAG, "Air: %d bytes, %s", received, outcome.airValid ? "complete" : "not complete" );
}

// The high and low waters. Not part of the update's result either.
void Internet::askTide( Outcome &outcome )
{
    char url[320];
    if ( OpenMeteoTide::url( m_question.latitude, m_question.longitude, url, sizeof( url ) ) == 0 ) {
        return;
    }
    OpenMeteoTide answer( outcome.tide );
    const int received = fetch( url, answer );
    outcome.tideValid = answer.complete();
    outcome.tide.latitude = static_cast<int16_t>( m_question.latitude );
    outcome.tide.longitude = static_cast<int16_t>( m_question.longitude );
    ESP_LOGI( TAG, "Tide: %d bytes, %s, %d waters", received, outcome.tideValid ? "complete" : "not complete", outcome.tide.count );
}

// The space stations' orbits. Not part of the update's result: the passes are then searched with the last ones.
void Internet::askOrbit( Outcome &outcome )
{
    for ( int i = 0; i < Passes::StationCount; ++i ) {
        if ( !m_question.orbit[i] ) {
            continue;
        }
        Satellite::Elements elements = {};
        CelesTrak answer( elements );
        const int received = fetch( CelesTrak::Urls[i], answer );
        if ( answer.complete() ) {
            elements.takenAt = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
            outcome.stations[i].elements = elements;
        }
        ESP_LOGI( TAG, "Orbit %d: %d bytes, %s", i, received, answer.complete() ? "complete" : "not complete" );
    }
}

// The Sun and the Earth's magnetic field, from the same server. Not part of the update's result.
void Internet::askSun( Outcome &outcome )
{
    const int64_t now = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
    NoaaSwpc::FlaresReader flares( outcome.sun, now );
    int received = fetch( NoaaSwpc::FlaresUrl, flares, true );
    outcome.sun.flaresKnown = flares.ended();
    NoaaSwpc::WindReader wind( outcome.sun );
    received += fetch( NoaaSwpc::WindUrl, wind, true );
    NoaaSwpc::RegionsReader regions( outcome.sun );
    received += fetch( NoaaSwpc::RegionsUrl, regions );
    outcome.sun.takenAt = now;
    outcome.sunValid = regions.complete();
    ESP_LOGI( TAG, "Sun: %d bytes, %s", received, outcome.sunValid ? "complete" : "not complete" );
}

void Internet::askMagnetic( Outcome &outcome )
{
    const int64_t now = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
    NoaaSwpc::KpReader kp( outcome.magnetic, now );
    int received = fetch( NoaaSwpc::KpUrl, kp, true );
    NoaaSwpc::ScalesReader scales( outcome.magnetic );
    received += fetch( NoaaSwpc::ScalesUrl, scales, m_question.sun );
    outcome.magnetic.takenAt = now;
    outcome.magneticValid = kp.complete();
    ESP_LOGI( TAG, "Magnetic field: %d bytes, %s", received, outcome.magneticValid ? "complete" : "not complete" );
}

// The near ones, then the strong ones of the ring around. Not part of the update's result.
void Internet::askQuakes( Outcome &outcome )
{
    const int64_t now = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
    const Quakes::Limits &limits = m_question.quakeLimits;
    Quakes &quakes = outcome.quakes;
    const int rings = limits.hasFar() ? 2 : 1;
    int received = 0;
    bool good = true;
    for ( int i = 0; i < rings && good; ++i ) {
        char url[256];
        good = Emsc::url( m_question.latitude, m_question.longitude, i == 0 ? 0 : limits.nearKm, i == 0 ? limits.nearKm : limits.farKm,
                          i == 0 ? limits.nearMagnitude : limits.farMagnitude, now, url, sizeof( url ) ) > 0;
        if ( good ) {
            Emsc answer( quakes, now );
            m_status = 0;
            received += fetch( url, answer, i + 1 < rings );
            // Without a single earthquake there is no list either.
            good = answer.ended() || m_status == s_noContent;
        }
    }
    outcome.quakesValid = good;
    quakes.takenAt = now;
    quakes.latitude = static_cast<int16_t>( m_question.latitude );
    quakes.longitude = static_cast<int16_t>( m_question.longitude );
    quakes.limits = limits;
    ESP_LOGI( TAG, "Earthquakes: %d bytes, %s, %d kept", received, good ? "complete" : "not complete", quakes.count );
}

// Two files of the chosen country, read as they come: the frequencies around the place are kept on the watch, the place is not
// sent. Not part of the update's result.
void Internet::askFm( Outcome &outcome )
{
    char url[128];
    const int64_t startUs = esp_timer_get_time();
    FmList *list = static_cast<FmList *>( heap_caps_calloc( 1, sizeof( FmList ), MALLOC_CAP_SPIRAM ) );
    FMbassy::Found *found = static_cast<FMbassy::Found *>( heap_caps_calloc( 1, sizeof( FMbassy::Found ), MALLOC_CAP_SPIRAM ) );
    bool good = list != nullptr && found != nullptr && FMbassy::transmittersUrl( m_question.fmArea, url, sizeof( url ) );
    int received = 0;
    if ( good ) {
        m_deadlineUs = startUs + s_listUs;
        FMbassy::Transmitters transmitters( *list, *found, m_question.observer );
        received = fetch( url, transmitters, true );
        transmitters.finish();
        good = m_whole && transmitters.any() && FMbassy::stationsUrl( m_question.fmArea, url, sizeof( url ) );
    }
    if ( good ) {
        FMbassy::Stations stations( *list, *found );
        received += fetch( url, stations );
        stations.finish();
        good = m_whole && stations.any();
    }
    heap_caps_free( found );
    if ( good ) {
        FMbassy::sort( *list );
        list->takenAt = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
        list->area = m_question.fmArea;
        list->latitude = static_cast<int16_t>( m_question.latitude );
        list->longitude = static_cast<int16_t>( m_question.longitude );
        outcome.fm = list;
    }
    ESP_LOGI( TAG, "FM: %d bytes in %d ms, %s, %d stations", received, static_cast<int>( ( esp_timer_get_time() - startUs ) / 1000 ),
              good ? "complete" : "not complete", good ? static_cast<int>( list->count ) : 0 );
    if ( !good ) {
        heap_caps_free( list );
    }
}

// The same file for the whole world, of which the watch keeps its part. Not part of the update's result.
void Internet::askShort( Outcome &outcome )
{
    const int64_t startUs = esp_timer_get_time();
    ShortList *list = static_cast<ShortList *>( heap_caps_calloc( 1, sizeof( ShortList ), MALLOC_CAP_SPIRAM ) );
    if ( list == nullptr ) {
        return;
    }
    m_deadlineUs = startUs + s_listUs;
    bool good = false;
    int received = 0;
    // A new season's file may come some days late.
    for ( int back = 0; back < ( m_question.shortBefore ? 2 : 1 ) && !good; ++back ) {
        char url[64];
        list->season = m_question.shortSeason - back;
        EiBi::url( list->season, url, sizeof( url ) );
        EiBi answer( *list, m_question.observer );
        received = fetch( url, answer );
        answer.finish();
        good = m_whole && answer.any();
    }
    if ( good ) {
        list->takenAt = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
        list->latitude = static_cast<int16_t>( m_question.latitude );
        list->longitude = static_cast<int16_t>( m_question.longitude );
        outcome.shortWave = list;
    }
    ESP_LOGI( TAG, "Short wave: %d bytes in %d ms, %s, %d broadcasts, %d stations", received, static_cast<int>( ( esp_timer_get_time() - startUs ) / 1000 ),
              good ? "complete" : "not complete", static_cast<int>( list->rowCount ), static_cast<int>( list->nameCount ) );
    if ( !good ) {
        heap_caps_free( list );
    }
}

// The same for every place. Not part of the update's result, as the launches.
void Internet::askAsteroids( Outcome &outcome )
{
    JplCad answer( outcome.asteroids );
    const int received = fetch( JplCad::Url, answer );
    outcome.asteroidsValid = answer.complete();
    outcome.asteroids.takenAt = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
    ESP_LOGI( TAG, "Asteroids: %d bytes, %s, %d kept", received, outcome.asteroidsValid ? "complete" : "not complete", outcome.asteroids.count );
}

void Internet::askLaunches( Outcome &outcome )
{
    LaunchLibrary answer( outcome.launches );
    const int received = fetch( LaunchLibrary::Url, answer );
    outcome.launchesValid = answer.complete();
    outcome.launches.takenAt = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
    ESP_LOGI( TAG, "Launches: %d bytes, %s, %d kept", received, outcome.launchesValid ? "complete" : "not complete", outcome.launches.count );
}

void Internet::askComet( Outcome &outcome )
{
    char url[160];
    if ( Cobs::url( m_question.latitude, m_question.longitude, url, sizeof( url ) ) == 0 ) {
        return;
    }
    Cobs answer( outcome.comet );
    const int received = fetch( url, answer );
    outcome.cometValid = answer.complete();
    outcome.comet.takenAt = outcome.timeValid ? outcome.unixMs / 1000 : m_question.now;
    outcome.comet.latitude = static_cast<int16_t>( m_question.latitude );
    outcome.comet.longitude = static_cast<int16_t>( m_question.longitude );
    ESP_LOGI( TAG, "Comet: %d bytes, %s, %s", received, outcome.cometValid ? "complete" : "not complete",
              outcome.comet.exists ? outcome.comet.name : "none" );
}

// Too large for the task's stack; one for all pictures of a question.
struct PictureWork
{
    tinfl_decompressor inflater;
    uint8_t window[TINFL_LZ_DICT_SIZE];
    RadarPicture::Rows rows;
};

namespace {

// A radar picture unpacked with the ROM's inflater.
class UnpackedPicture final : public RadarPicture
{
public:
    UnpackedPicture( Kind kind, int latitude, uint8_t *cells, PictureWork &work ) : RadarPicture( kind, latitude, cells, work.rows ), m_work( work )
    {
        tinfl_init( &m_work.inflater );
    }

private:
    void onPacked( const uint8_t *data, int length ) override
    {
        while ( !m_ended ) {
            size_t taken = length;
            size_t made = sizeof( m_work.window ) - m_at;
            const tinfl_status status = tinfl_decompress( &m_work.inflater, data, &taken, m_work.window, m_work.window + m_at, &made,
                                                          TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_HAS_MORE_INPUT );
            data += taken;
            length -= static_cast<int>( taken );
            unpacked( m_work.window + m_at, static_cast<int>( made ) );
            m_at = ( m_at + made ) % sizeof( m_work.window );
            m_ended = status <= TINFL_STATUS_DONE;
            if ( status != TINFL_STATUS_HAS_MORE_OUTPUT ) {
                break;
            }
        }
    }

    PictureWork &m_work;
    size_t m_at = 0;
    bool m_ended = false;  // also by an error: then the picture is not complete
};

}  // namespace

// Only with a radar picture, which it is drawn on.
void Internet::askLightning( Outcome &outcome, PictureWork &work )
{
    uint8_t *flashes = static_cast<uint8_t *>( heap_caps_calloc( 1, Radar::Size * Radar::Size, MALLOC_CAP_SPIRAM ) );
    if ( flashes == nullptr ) {
        return;
    }
    const int64_t startUs = esp_timer_get_time();
    m_deadlineUs = startUs + s_lightningUs < m_deadlineUs ? startUs + s_lightningUs : m_deadlineUs;
    int pictures = 0;
    for ( int back = 0; back < EumetView::PictureCount; ++back ) {
        char url[320];
        if ( EumetView::url( back, m_question.now, m_question.latitude, m_question.longitude, url, sizeof( url ) ) == 0 ) {
            break;
        }
        UnpackedPicture picture( RadarPicture::Lightning, m_question.latitude, flashes, work );
        fetch( url, picture, back < EumetView::PictureCount - 1 );
        pictures += picture.complete();
        m_radarDone = m_radarDone + ( back == 0 ? s_radarSecure : 0 ) + s_radarFlashes;
    }
    closeConnection();
    if ( pictures > 0 ) {
        outcome.flashes = flashes;
    } else {
        heap_caps_free( flashes );
    }
    ESP_LOGI( TAG, "Lightning: %d pictures in %d ms", pictures, static_cast<int>( ( esp_timer_get_time() - startUs ) / 1000 ) );
}

// The newest picture, or those of the last hour. The place goes out rounded to 0.1 degrees, as everywhere.
Internet::Result Internet::askRadar( Outcome &outcome )
{
    begin( RadarStep );
    m_radarDone = s_radarSearch + s_radarJoin;
    const int64_t startUs = esp_timer_get_time();
    RainViewer list;
    int received = fetch( RainViewer::Url, list );
    m_radarDone = m_radarDone + s_radarList;
    Radar *radar = list.complete() ? static_cast<Radar *>( heap_caps_calloc( 1, sizeof( Radar ), MALLOC_CAP_SPIRAM ) ) : nullptr;
    PictureWork *work = static_cast<PictureWork *>( heap_caps_malloc( sizeof( PictureWork ), MALLOC_CAP_SPIRAM ) );
    if ( radar == nullptr || work == nullptr ) {
        heap_caps_free( radar );
        heap_caps_free( work );
        ESP_LOGW( TAG, "Radar: no list (%d bytes) or no memory", received );
        return NoAnswer;
    }
    radar->latitude = static_cast<int16_t>( m_question.latitude );
    radar->longitude = static_cast<int16_t>( m_question.longitude );
    radar->askedAt = m_question.now;
    char url[160];
    bool good = list.coverUrl( radar->latitude, radar->longitude, url, sizeof( url ) ) > 0;
    if ( good ) {
        UnpackedPicture cover( RadarPicture::Cover, radar->latitude, radar->cover, *work );
        received += fetch( url, cover, true );
        good = cover.complete();
        m_radarDone = m_radarDone + s_radarPicture;
    }
    const int frames = m_question.radarFrames < list.count() ? m_question.radarFrames : list.count();
    bool newest = false;
    for ( int back = frames - 1; back >= 0 && good; --back ) {
        newest = false;
        if ( list.frameUrl( back, radar->latitude, radar->longitude, url, sizeof( url ) ) == 0 ) {
            continue;
        }
        UnpackedPicture picture( RadarPicture::Rain, radar->latitude, radar->rain[radar->count], *work );
        received += fetch( url, picture, back > 0 );
        m_radarDone = m_radarDone + s_radarPicture;
        if ( picture.complete() ) {
            radar->times[radar->count++] = list.timeOfFrame( back );
            newest = true;
        }
    }
    closeConnection();
    const int askedMs = static_cast<int>( ( esp_timer_get_time() - startUs ) / 1000 );
    if ( newest ) {
        radar->drawLines();
    }
    ESP_LOGI( TAG, "Radar: %d bytes, %s, %d of %d pictures, asked %d ms, map %d ms, least internal heap so far %u", received,
              newest ? "complete" : "not complete", newest ? radar->count : 0, frames, askedMs,
              static_cast<int>( ( esp_timer_get_time() - startUs ) / 1000 ) - askedMs,
              static_cast<unsigned>( heap_caps_get_minimum_free_size( MALLOC_CAP_INTERNAL ) ) );
    if ( newest ) {
        // Shown at once: the lightning's server may take its time. From here on the radar is the main task's.
        m_radar = radar;
        if ( EumetView::sees( m_question.latitude, m_question.longitude ) ) {
            askLightning( outcome, *work );
        }
    } else {
        heap_caps_free( radar );
    }
    heap_caps_free( work );
    return newest ? Ok : NoAnswer;
}

void Internet::findPasses( Outcome &outcome, int station )
{
    Passes::Station &found = outcome.stations[station];
    const int64_t startUs = esp_timer_get_time();
    Passes passes;
    if ( !passes.start( found.elements, m_question.observer, outcome.timeValid ? outcome.unixMs / 1000 : m_question.now ) ) {
        ESP_LOGW( TAG, "No usable orbit" );
        return;
    }
    while ( !passes.step() ) {
        if ( cancelled() ) {
            return;
        }
        // The idle task's turn (its watchdog).
        vTaskDelay( 1 );
    }
    found.latitude = static_cast<int16_t>( m_question.latitude );
    found.longitude = static_cast<int16_t>( m_question.longitude );
    found.list = passes.list();
    outcome.stationValid[station] = true;
    ESP_LOGI( TAG, "Passes of station %d: %d in %d ms", station, passes.list().count, static_cast<int>( ( esp_timer_get_time() - startUs ) / 1000 ) );
}

// The weather and the UTC offset of the zone now, daylight saving included, in one question; without a place
// for the weather only the offset.
bool Internet::askForecast( Outcome &outcome )
{
    if ( cancelled() || esp_timer_get_time() >= m_deadlineUs ) {
        return false;
    }
    char url[600];
    const int length = m_question.weather
                           ? OpenMeteo::forecastUrl( m_question.latitude, m_question.longitude, m_zoneName, url, sizeof( url ) )
                           : OpenMeteo::offsetUrl( m_zoneName, url, sizeof( url ) );
    if ( length == 0 ) {
        return false;
    }
    OpenMeteo answer( outcome.weather );
    const int received = fetch( url, answer );
    // Without a zone of its own (an offset set by hand) the watch keeps its offset.
    outcome.offsetValid = m_zoneName[0] != '\0' && answer.offsetMinutes( outcome.offsetMinutes );
    outcome.weatherValid = m_question.weather && answer.complete();
    outcome.weather.latitude = static_cast<int16_t>( m_question.latitude );
    outcome.weather.longitude = static_cast<int16_t>( m_question.longitude );
    ESP_LOGI( TAG, "Forecast: %d bytes, weather %s, UTC offset %s", received,
              outcome.weatherValid ? "complete" : ( m_question.weather ? "not complete" : "not asked" ),
              outcome.offsetValid ? "answered" : "none" );
    return ( outcome.weatherValid || !m_question.weather ) && ( outcome.offsetValid || m_zoneName[0] == '\0' );
}
