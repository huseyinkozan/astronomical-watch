#include "RaiseWake.h"

#include <cstdio>
#include <sys/time.h>

#include "RaiseDetect.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "raise";
// No-Motion as measured worn (docs/hardware.md, "No-Motion engine"): low power 21 Hz, 62.5 mg
// between samples on each axis, 6 samples (about 0.29 s).
static const uint8_t s_stillCtrl2 = 0x0D;
static const uint8_t s_stillThreshold = 0x02;
static const uint8_t s_stillWindow = 6;

enum Armed
{
    ArmedNone,
    ArmedMotion,
    ArmedStill
};

// Kept in RTC memory: cleared on power-on and reset. Times are the system time, which runs
// through deep sleep.
RTC_DATA_ATTR static int s_sensitivity;
RTC_DATA_ATTR static bool s_turned;
RTC_DATA_ATTR static int s_armed;       // Armed
RTC_DATA_ATTR static bool s_stillPhase;  // waiting for the wrist to be still
RTC_DATA_ATTR static int s_wakes;
RTC_DATA_ATTR static int s_looks;

// The debug log (printWindows): worn, the watch wakes about once a second, so the ring keeps only
// the looks and the PWR presses; a press carries the two still wakes before it, which tell why a
// look was missed.
struct Window
{
    int32_t atS;      // system time
    uint16_t ms;      // a look: app time of the reading; PWR: seconds since the last still wake
    uint8_t result;   // 1 look, 3 PWR with the face dark, 4 PWR lit by a look
    uint8_t angle;    // a look: to the look axis; PWR: the last still wake's angle; 255 none
    uint8_t angle2;   // PWR: the still wake before that, 255 none
    uint8_t age2S;    // PWR: seconds since that one, at most 255
};
static const int s_windowCount = 160;
RTC_DATA_ATTR static Window s_windows[s_windowCount];
RTC_DATA_ATTR static int s_windowNext;
// The last two still wakes, newest first (atS 0: none), for the PWR marks.
RTC_DATA_ATTR static int32_t s_stillAtS[2];
RTC_DATA_ATTR static uint8_t s_stillAngle[2];

static int64_t systemUs()
{
    timeval now = {};
    gettimeofday( &now, nullptr );
    return static_cast<int64_t>( now.tv_sec ) * 1000000 + now.tv_usec;
}

static void addWindow( const Window &record )
{
    s_windows[s_windowNext] = record;
    s_windowNext = ( s_windowNext + 1 ) % s_windowCount;
}

// INT1 as a digital input: the sleep leaves it an RTC pin, isolated and held when motion did not
// wake.
static int intLevel()
{
    const gpio_num_t pin = static_cast<gpio_num_t>( RaiseWake::IntGpio );
    rtc_gpio_hold_dis( pin );
    rtc_gpio_deinit( pin );
    gpio_config_t config = {};
    config.pin_bit_mask = 1ULL << pin;
    config.mode = GPIO_MODE_INPUT;
    gpio_config( &config );
    return gpio_get_level( pin );
}

void RaiseWake::begin( int sensitivity, bool turned )
{
    s_sensitivity = sensitivity;
    s_turned = turned;
    s_stillPhase = false;
    s_wakes = 0;
    s_looks = 0;
    s_stillAtS[0] = 0;
    s_stillAtS[1] = 0;
}

bool RaiseWake::isOn() const
{
    return s_sensitivity > 0;
}

RaiseWake::Result RaiseWake::wake( Motion &motion )
{
    // Saturated: worn, about 0.9 wakes a second would wrap the event log's 16 bits in a day.
    s_wakes += s_wakes < 65535 ? 1 : 0;
    Window record = {};
    record.atS = static_cast<int32_t>( systemUs() / 1000000 );
    record.angle = 255;
    Result result = NoLook;
    if ( !s_stillPhase ) {
        // The wrist moves: wait for it to be still (prepareSleep arms No-Motion).
        disarm( motion );
        s_stillPhase = true;
    } else {
        uint8_t status1 = 0;
        int16_t mg[3] = {};
        const esp_err_t err = motion.readNoMotion( status1, mg );
        record.ms = static_cast<uint16_t>( esp_timer_get_time() / 1000 );
        // STATUS1 bit6: the engine saw the wrist still (set at every still wake measured worn);
        // without it the wake came early and the reading may be of a moving wrist.
        if ( err == ESP_OK && ( status1 & 0x40 ) != 0 ) {
            const int angle = RaiseDetect::lookAngle( mg, s_turned );
            record.angle = static_cast<uint8_t>( angle );
            result = angle < RaiseDetect::params( s_sensitivity ).coneDeg ? Look : NoLook;
        }
        s_stillAtS[1] = s_stillAtS[0];
        s_stillAngle[1] = s_stillAngle[0];
        s_stillAtS[0] = record.atS;
        s_stillAngle[0] = record.angle;
        // Still outside the cone, the engine would wake every 0.3 s: wake-on-motion again.
        disarm( motion );
        s_stillPhase = false;
    }
    s_looks += result == Look ? 1 : 0;
    record.result = static_cast<uint8_t>( result );
    if ( result == Look ) {
        addWindow( record );
    }
    ESP_LOGI( TAG, "Wake %d (%s): %s, angle %u", s_wakes, s_stillPhase ? "motion" : "still",
              result == Look ? "look" : "no look", record.angle );
    return result;
}

int RaiseWake::prepareSleep( Motion &motion )
{
    if ( !isOn() ) {
        return -1;
    }
    const int wanted = s_stillPhase ? ArmedStill : ArmedMotion;
    if ( s_armed != wanted ) {
        disarm( motion );
        const esp_err_t err = s_stillPhase ? motion.armNoMotion( s_stillCtrl2, s_stillThreshold, s_stillWindow )
                                           : motion.armWakeOnMotion( static_cast<uint8_t>(
                                                 RaiseDetect::params( s_sensitivity ).womMg ) );
        if ( err != ESP_OK ) {
            // Tried again at the next sleep; the timers and the PWR key still wake.
            ESP_LOGE( TAG, "%s not armed: %s", s_stillPhase ? "No-Motion" : "Wake-on-motion", esp_err_to_name( err ) );
            if ( s_stillPhase ) {
                motion.endNoMotion();
                // Wake-on-motion at the next sleep, so that a failing engine does not leave Raise blind.
                s_stillPhase = false;
            }
            return -1;
        }
        s_armed = wanted;
    }
    // No-Motion pulses INT1 HIGH at each still sample; wake-on-motion toggles it at each event
    // (docs/hardware.md): wait for the other level.
    // intLevel() also releases the pin from an earlier sleep's isolation.
    const int level = intLevel();
    if ( s_stillPhase ) {
        return 1;
    }
    return level == 0 ? 1 : 0;
}

void RaiseWake::disarm( Motion &motion )
{
    const int armed = s_armed;
    s_armed = ArmedNone;
    if ( armed == ArmedNone ) {
        return;
    }
    const esp_err_t err = armed == ArmedStill ? motion.endNoMotion() : motion.endWakeOnMotion();
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "%s not ended: %s", armed == ArmedStill ? "No-Motion" : "Wake-on-motion", esp_err_to_name( err ) );
    }
}

int RaiseWake::wakes() const
{
    return s_wakes;
}

int RaiseWake::looks() const
{
    return s_looks;
}

void RaiseWake::markPowerKey( bool lit )
{
    Window record = {};
    record.atS = static_cast<int32_t>( systemUs() / 1000000 );
    record.result = lit ? 4 : 3;
    record.angle = 255;
    record.angle2 = 255;
    record.age2S = 255;
    record.ms = 65535;
    if ( s_stillAtS[0] != 0 ) {
        const int32_t age = record.atS - s_stillAtS[0];
        record.ms = static_cast<uint16_t>( age < 65535 ? age : 65535 );
        record.angle = s_stillAngle[0];
    }
    if ( s_stillAtS[1] != 0 ) {
        const int32_t age = record.atS - s_stillAtS[1];
        record.age2S = static_cast<uint8_t>( age < 255 ? age : 255 );
        record.angle2 = s_stillAngle[1];
    }
    addWindow( record );
}

// The windows of the last power-off, kept in NVS: RTC memory is lost then, and the owner often
// takes the watch off and lets it power off before the log is read.
struct Saved
{
    uint32_t utcTime;  // of the save, 0 without a valid time
    int32_t atS;       // system time of the save
    int32_t sensitivity;
    int32_t wakes;
    int32_t looks;
    int32_t next;
    Window windows[s_windowCount];
};
static const char *s_namespace = "raise";
static const char *s_key = "saved";
// One buffer for save() and printWindows(): too large for the main task's stack.
static Saved s_saved;

void RaiseWake::save( uint32_t utcTime )
{
    bool any = false;
    for ( int i = 0; i < s_windowCount; ++i ) {
        any = any || s_windows[i].atS != 0;
    }
    if ( !any ) {
        return;
    }
    s_saved.utcTime = utcTime;
    s_saved.atS = static_cast<int32_t>( systemUs() / 1000000 );
    s_saved.sensitivity = s_sensitivity;
    s_saved.wakes = s_wakes;
    s_saved.looks = s_looks;
    s_saved.next = s_windowNext;
    for ( int i = 0; i < s_windowCount; ++i ) {
        s_saved.windows[i] = s_windows[i];
    }
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_flash_init();
    if ( err == ESP_OK ) {
        err = nvs_open( s_namespace, NVS_READWRITE, &handle );
    }
    if ( err == ESP_OK ) {
        // The old copy first: NVS keeps it until the new one is written, and the partition has
        // no room for both (ESP_ERR_NVS_NOT_ENOUGH_SPACE, 2026-12-17).
        nvs_erase_key( handle, s_key );
        err = nvs_set_blob( handle, s_key, &s_saved, sizeof( s_saved ) );
        if ( err == ESP_OK ) {
            err = nvs_commit( handle );
        }
        nvs_close( handle );
    }
    if ( err != ESP_OK ) {
        ESP_LOGW( TAG, "Saving the windows failed: %s", esp_err_to_name( err ) );
    }
}

static void printRing( const Window windows[], int next, int32_t nowS )
{
    for ( int i = 0; i < s_windowCount; ++i ) {
        const Window &w = windows[( next + i ) % s_windowCount];
        if ( w.atS == 0 ) {
            continue;
        }
        const long ago = static_cast<long>( nowS - w.atS );
        if ( w.result == 1 ) {
            printf( "RAISE ago=%ld look angle=%u ms=%u\n", ago, w.angle, w.ms );
        } else {
            printf( "RAISE ago=%ld pwr=%s still=%u/%u still2=%u/%u\n", ago, w.result == 4 ? "lit" : "dark",
                    w.angle, w.ms, w.angle2, w.age2S );
        }
    }
}

void RaiseWake::printWindows()
{
    // Saved at a power-off (the last one with wakes): "ago" counts back from the save's time.
    nvs_handle_t handle = 0;
    if ( nvs_open( s_namespace, NVS_READONLY, &handle ) == ESP_OK ) {
        size_t size = sizeof( s_saved );
        if ( nvs_get_blob( handle, s_key, &s_saved, &size ) == ESP_OK && size == sizeof( s_saved ) ) {
            printf( "RAISE SAVED utc=%lu sensitivity=%ld wakes=%ld looks=%ld\n",
                    static_cast<unsigned long>( s_saved.utcTime ), static_cast<long>( s_saved.sensitivity ),
                    static_cast<long>( s_saved.wakes ), static_cast<long>( s_saved.looks ) );
            printRing( s_saved.windows, s_saved.next, s_saved.atS );
        }
        nvs_close( handle );
    }
    printf( "RAISE BEGIN sensitivity=%d wakes=%d looks=%d\n", s_sensitivity, s_wakes, s_looks );
    printRing( s_windows, s_windowNext, static_cast<int32_t>( systemUs() / 1000000 ) );
    printf( "RAISE END\n" );
}
