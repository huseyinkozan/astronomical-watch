#include "RaiseWake.h"

#include <cstdio>
#include <sys/time.h>

#include "RaiseDetect.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "raise";
static const int64_t s_windowUs = 1500 * 1000;
static const int s_sampleMs = 20;  // the recordings' rate (tests/raise_left.csv)

// Kept in RTC memory: cleared on power-on and reset. Times are the system time, which runs
// through deep sleep.
RTC_DATA_ATTR static int s_sensitivity;
RTC_DATA_ATTR static bool s_turned;
RTC_DATA_ATTR static bool s_armed;
RTC_DATA_ATTR static int s_failures;
RTC_DATA_ATTR static int64_t s_restUntilUs;
RTC_DATA_ATTR static int64_t s_lastWakeUs;
RTC_DATA_ATTR static int s_wakes;
RTC_DATA_ATTR static int s_looks;

// One motion window for the debug log (printWindows); a ring of the last ones.
struct Window
{
    int32_t atS;        // system time at the end
    uint16_t firstMs;   // the first sample, from the wake
    uint8_t samples;
    uint8_t result;     // RaiseWake::Result
    uint8_t minAngle;   // RaiseDetect::minAngle
    uint8_t heldLate;   // RaiseDetect::heldLate
    uint8_t restS;      // the rest that followed (0 after a look)
    uint8_t failures;
    uint16_t stillMs;   // RaiseDetect::longestStillMs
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
    s_failures = 0;
    s_restUntilUs = 0;
    s_lastWakeUs = 0;
    s_wakes = 0;
    s_looks = 0;
}

bool RaiseWake::isOn() const
{
    return s_sensitivity > 0;
}

RaiseWake::Result RaiseWake::window( Motion &motion, int keyGpio )
{
    ++s_wakes;
    // The quiet minute counts from the end of the last rest, in which no motion is noticed.
    const int64_t quietSinceUs = s_restUntilUs > s_lastWakeUs ? s_restUntilUs : s_lastWakeUs;
    s_lastWakeUs = systemUs();
    if ( RaiseDetect::backoffResets( quietSinceUs / 1000000, s_lastWakeUs / 1000000 ) ) {
        s_failures = 0;
    }

    disarm( motion );
    motion.setStreaming( true );
    RaiseDetect detect;
    detect.reset( s_sensitivity, s_turned );
    Result result = NoLook;
    bool first = true;
    Window record = {};
    const int64_t startUs = esp_timer_get_time();
    while ( result == NoLook && esp_timer_get_time() - startUs < s_windowUs ) {
        vTaskDelay( pdMS_TO_TICKS( s_sampleMs ) );
        if ( gpio_get_level( static_cast<gpio_num_t>( keyGpio ) ) != 0 ) {
            result = KeyPressed;
            break;
        }
        int16_t mg[3] = {};
        if ( motion.readLatest( mg ) != ESP_OK ) {
            continue;
        }
        const int64_t ms = esp_timer_get_time() / 1000;
        if ( first ) {
            detect.movedAt( ms );
            record.firstMs = static_cast<uint16_t>( ms );
            first = false;
        }
        record.samples = static_cast<uint8_t>( record.samples < 255 ? record.samples + 1 : 255 );
        if ( detect.add( ms, mg ) ) {
            result = Look;
        }
    }
    motion.setStreaming( false );

    if ( result == NoLook ) {
        ++s_failures;
        s_restUntilUs = systemUs() + RaiseDetect::backoffSeconds( s_failures, s_sensitivity ) * 1000000LL;
    } else {
        s_failures = 0;
        s_restUntilUs = 0;
        s_looks += result == Look ? 1 : 0;
    }
    record.atS = static_cast<int32_t>( systemUs() / 1000000 );
    record.result = static_cast<uint8_t>( result );
    record.minAngle = static_cast<uint8_t>( detect.minAngle() );
    record.heldLate = detect.heldLate() ? 1 : 0;
    record.stillMs = static_cast<uint16_t>( detect.longestStillMs() );
    record.failures = static_cast<uint8_t>( s_failures < 255 ? s_failures : 255 );
    record.restS = static_cast<uint8_t>( result == NoLook ? RaiseDetect::backoffSeconds( s_failures, s_sensitivity ) : 0 );
    s_windows[s_windowNext] = record;
    s_windowNext = ( s_windowNext + 1 ) % s_windowCount;
    ESP_LOGI( TAG, "Motion wake %d: %s after %d ms, failures %d", s_wakes,
              result == Look ? "look" : ( result == KeyPressed ? "PWR key" : "no look" ),
              static_cast<int>( ( esp_timer_get_time() - startUs ) / 1000 ), s_failures );
    return result;
}

int RaiseWake::prepareSleep( Motion &motion, uint64_t &sleepUs )
{
    if ( !isOn() ) {
        return -1;
    }
    const int64_t restUs = s_restUntilUs - systemUs();
    if ( restUs > 0 ) {
        if ( static_cast<uint64_t>( restUs ) < sleepUs ) {
            sleepUs = static_cast<uint64_t>( restUs );
        }
        return -1;
    }
    if ( !s_armed ) {
        const esp_err_t err = motion.armWakeOnMotion( static_cast<uint8_t>( RaiseDetect::params( s_sensitivity ).womMg ) );
        if ( err != ESP_OK ) {
            // Tried again at the next sleep; the timers and the PWR key still wake.
            ESP_LOGE( TAG, "Wake-on-motion not armed: %s", esp_err_to_name( err ) );
            return -1;
        }
        s_armed = true;
    }
    // INT1 toggles at each event (docs/hardware.md): wait for the other level.
    return intLevel() == 0 ? 1 : 0;
}

void RaiseWake::disarm( Motion &motion )
{
    if ( !s_armed ) {
        return;
    }
    s_armed = false;
    const esp_err_t err = motion.endWakeOnMotion();
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Wake-on-motion not ended: %s", esp_err_to_name( err ) );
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
    record.failures = static_cast<uint8_t>( s_failures < 255 ? s_failures : 255 );
    s_windows[s_windowNext] = record;
    s_windowNext = ( s_windowNext + 1 ) % s_windowCount;
}

void RaiseWake::printWindows()
{
    static const char *s_results[5] = { "none", "look", "key", "pwr-dark", "pwr-lit" };
    const int32_t nowS = static_cast<int32_t>( systemUs() / 1000000 );
    printf( "RAISE BEGIN sensitivity=%d wakes=%d looks=%d\n", s_sensitivity, s_wakes, s_looks );
    for ( int i = 0; i < s_windowCount; ++i ) {
        const Window &w = s_windows[( s_windowNext + i ) % s_windowCount];
        if ( w.atS == 0 ) {
            continue;
        }
        printf( "RAISE ago=%ld first=%u samples=%u angle=%u still=%u late=%u result=%s failures=%u rest=%u\n",
                static_cast<long>( nowS - w.atS ), w.firstMs, w.samples, w.minAngle, w.stillMs, w.heldLate,
                s_results[w.result < 5 ? w.result : 0], w.failures, w.restS );
    }
    printf( "RAISE END\n" );
}
