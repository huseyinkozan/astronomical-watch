#include "RaiseWake.h"

#include <cstdio>
#include <sys/time.h>

#include "RaiseDetect.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"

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

// One wake for the debug log (printWindows); a ring of the last ones.
struct Window
{
    int32_t atS;      // system time
    uint16_t ms;      // app time of the reading, from the boot
    uint8_t phase;    // 0 a motion wake, 1 a still wake
    uint8_t result;   // 0 no look, 1 look, 3 PWR with the face dark, 4 PWR lit by a look
    uint8_t angle;    // to the look axis, 255 without a reading
};
static const int s_windowCount = 160;
RTC_DATA_ATTR static Window s_windows[s_windowCount];
RTC_DATA_ATTR static int s_windowNext;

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
}

bool RaiseWake::isOn() const
{
    return s_sensitivity > 0;
}

RaiseWake::Result RaiseWake::wake( Motion &motion )
{
    ++s_wakes;
    Window record = {};
    record.atS = static_cast<int32_t>( systemUs() / 1000000 );
    record.angle = 255;
    Result result = NoLook;
    if ( !s_stillPhase ) {
        // The wrist moves: wait for it to be still (prepareSleep arms No-Motion).
        disarm( motion );
        s_stillPhase = true;
    } else {
        record.phase = 1;
        uint8_t status1 = 0;
        int16_t mg[3] = {};
        const esp_err_t err = motion.readNoMotion( status1, mg );
        record.ms = static_cast<uint16_t>( esp_timer_get_time() / 1000 );
        if ( err == ESP_OK ) {
            const int angle = RaiseDetect::lookAngle( mg, s_turned );
            record.angle = static_cast<uint8_t>( angle );
            result = angle < RaiseDetect::params( s_sensitivity ).coneDeg ? Look : NoLook;
        }
        // Still outside the cone, the engine would wake every 0.3 s: wake-on-motion again.
        disarm( motion );
        s_stillPhase = false;
    }
    s_looks += result == Look ? 1 : 0;
    record.result = static_cast<uint8_t>( result );
    addWindow( record );
    ESP_LOGI( TAG, "Wake %d (%s): %s, angle %u", s_wakes, record.phase ? "still" : "motion",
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
    addWindow( record );
}

void RaiseWake::printWindows()
{
    static const char *s_results[5] = { "none", "look", "none", "pwr-dark", "pwr-lit" };
    const int32_t nowS = static_cast<int32_t>( systemUs() / 1000000 );
    printf( "RAISE BEGIN sensitivity=%d wakes=%d looks=%d\n", s_sensitivity, s_wakes, s_looks );
    for ( int i = 0; i < s_windowCount; ++i ) {
        const Window &w = s_windows[( s_windowNext + i ) % s_windowCount];
        if ( w.atS == 0 ) {
            continue;
        }
        printf( "RAISE ago=%ld phase=%s angle=%u ms=%u result=%s\n", static_cast<long>( nowS - w.atS ),
                w.phase ? "still" : "motion", w.angle, w.ms, s_results[w.result < 5 ? w.result : 0] );
    }
    printf( "RAISE END\n" );
}
