#include "Motion.h"
#include "Screen.h"

#include <cinttypes>
#include <cstdlib>
#include <sys/time.h>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "sdkconfig.h"

[[maybe_unused]] static const char *TAG = "motion";

static const uint8_t s_address = 0x6B;
// Short so that a stuck bus cannot keep the watch awake.
static const int s_timeoutMs = 50;

static const uint8_t REG_CTRL1 = 0x02;
static const uint8_t REG_CTRL2 = 0x03;
static const uint8_t REG_CTRL7 = 0x08;
static const uint8_t REG_CTRL8 = 0x09;
static const uint8_t REG_CTRL9 = 0x0A;
static const uint8_t REG_CAL1_L = 0x0B;
static const uint8_t REG_CAL1_H = 0x0C;
static const uint8_t REG_CAL2_L = 0x0D;
static const uint8_t REG_CAL2_H = 0x0E;
static const uint8_t REG_CAL3_L = 0x0F;
static const uint8_t REG_CAL3_H = 0x10;
static const uint8_t REG_CAL4_L = 0x11;
static const uint8_t REG_CAL4_H = 0x12;
static const uint8_t REG_STATUSINT = 0x2D;
static const uint8_t REG_STATUS1 = 0x2F;
static const uint8_t REG_TIMESTAMP_L = 0x30;
static const uint8_t REG_AX_L = 0x35;

// CTRL1: address auto-increment, little-endian data, INT pins high-Z, oscillator on (bit0 = 0).
static const uint8_t CTRL1_ON = 0x40;
static const uint8_t CTRL1_SENSOR_DISABLE = 0x01;
// CTRL2: +-2 g, ODR code 0110 (112 Hz from the internal oscillator when only the accelerometer runs).
static const uint8_t CTRL2_2G_112HZ = 0x06;
// ODR code 0111: 62.5 Hz nominal, about 56 Hz from the internal oscillator (validated on the board
// as valid output, docs/hardware.md); read 25 times a second by the level and the alidade.
static const uint8_t CTRL2_2G_56HZ = 0x07;
static const uint8_t CTRL7_ACCEL_ON = 0x01;
static const int s_lsbPerG = 16384;

// The first samples are dropped while the filter settles (t5 = 3/ODR, datasheet 7.3).
static const int s_settleSamples = 3;
static const int s_averageSamples = 8;
static const int s_maxWaitMs = 200;

// No-motion threshold, the largest change of one axis between two checks. Measured on this
// board 10 min apart (docs/hardware.md, QMI8658A section): at most 3 mg on a desk, at least
// 21 mg on the wrist.
static const int s_thresholdMg = 10;

// Kept in RTC memory: cleared on power-on and reset.
RTC_DATA_ATTR static int s_offMinutes;
RTC_DATA_ATTR static bool s_hasReference;
RTC_DATA_ATTR static uint32_t s_lastCheckSeconds;
RTC_DATA_ATTR static int16_t s_referenceMg[3];
RTC_DATA_ATTR static int s_stillChecks;

esp_err_t Motion::init( i2c_master_bus_handle_t bus )
{
    if ( m_device != nullptr ) {
        return ESP_OK;
    }
    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = s_address;
    config.scl_speed_hz = 400000;
    return i2c_master_bus_add_device( bus, &config, &m_device );
}

esp_err_t Motion::readRegisters( uint8_t reg, uint8_t *values, int count )
{
    return i2c_master_transmit_receive( m_device, &reg, 1, values, count, s_timeoutMs );
}

esp_err_t Motion::writeRegister( uint8_t reg, uint8_t value )
{
    const uint8_t data[2] = { reg, value };
    return i2c_master_transmit( m_device, data, sizeof( data ), s_timeoutMs );
}

esp_err_t Motion::powerUp( uint8_t ctrl2 )
{
    esp_err_t err = writeRegister( REG_CTRL1, CTRL1_ON );
    if ( err == ESP_OK ) {
        // System turn-on time after power-down: at most 15 ms (datasheet 7.3).
        esp_rom_delay_us( 15000 );
        err = writeRegister( REG_CTRL2, ctrl2 );
    }
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CTRL7, CTRL7_ACCEL_ON );
    }
    return err;
}

// Back to power-down (about 6 uA): both writes are tried whatever happened before.
esp_err_t Motion::powerDown()
{
    const esp_err_t accelOff = writeRegister( REG_CTRL7, 0x00 );
    const esp_err_t oscillatorOff = writeRegister( REG_CTRL1, CTRL1_ON | CTRL1_SENSOR_DISABLE );
    return accelOff != ESP_OK ? accelOff : oscillatorOff;
}

// The values validated on this board (docs/hardware.md, archive/wom-validator): CTRL1 0x48 (INT1
// enabled), CTRL2 0x0D (low power 21 Hz), CAL1_H 0x08 (INT1, initial LOW, blanking 8 samples).
esp_err_t Motion::armWakeOnMotion( uint8_t thresholdMg )
{
    esp_err_t err = writeRegister( REG_CTRL7, 0x00 );
    // The No-Motion engine off (RaiseWake's still phase routes it to INT1 as well).
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CTRL8, 0x00 );
    }
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CTRL1, 0x48 );
    }
    if ( err == ESP_OK ) {
        esp_rom_delay_us( 15000 );
        err = writeRegister( REG_CTRL2, 0x0D );
    }
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CAL1_L, thresholdMg );
    }
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CAL1_H, 0x08 );
    }
    if ( err == ESP_OK ) {
        err = ctrl9Command( 0x08 );
    }
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CTRL7, CTRL7_ACCEL_ON );
    }
    if ( err != ESP_OK ) {
        powerDown();
    }
    return err;
}

void Motion::traceWakeOnMotion( uint8_t thresholdMg, bool statusHandshake, int intGpio, int seconds )
{
    const gpio_num_t pin = static_cast<gpio_num_t>( intGpio );
    const int64_t startUs = esp_timer_get_time();
    auto level = [&]( const char *step ) {
        uint8_t statusInt = 0;
        readRegisters( REG_STATUSINT, &statusInt, 1 );
        printf( "TRACE %6lld ms %-22s INT1 %d STATUSINT 0x%02X\n", ( esp_timer_get_time() - startUs ) / 1000, step,
                gpio_get_level( pin ), statusInt );
    };
    writeRegister( REG_CTRL7, 0x00 );
    writeRegister( REG_CTRL1, 0x48 );
    esp_rom_delay_us( 15000 );
    writeRegister( REG_CTRL8, statusHandshake ? 0x80 : 0x00 );
    writeRegister( REG_CTRL2, 0x0D );
    writeRegister( REG_CAL1_L, thresholdMg );
    writeRegister( REG_CAL1_H, 0x08 );
    level( "before CTRL9" );
    writeRegister( REG_CTRL9, 0x08 );
    uint8_t status = 0;
    for ( int i = 0; i < 100 && ( status & 0x80 ) == 0; ++i ) {
        esp_rom_delay_us( 1000 );
        readRegisters( REG_STATUSINT, &status, 1 );
    }
    level( "CmdDone" );
    writeRegister( REG_CTRL9, 0x00 );
    level( "after ACK" );
    for ( int i = 0; i < 100 && ( status & 0x80 ) != 0; ++i ) {
        esp_rom_delay_us( 1000 );
        readRegisters( REG_STATUSINT, &status, 1 );
    }
    level( "CmdDone cleared" );
    writeRegister( REG_CTRL7, CTRL7_ACCEL_ON );
    level( "accelerometer on" );
    if ( seconds == 0 ) {
        printf( "TRACE left in WoM\n" );
        return;
    }
    int last = gpio_get_level( pin );
    bool readOnce = false;
    int events = 0;
    int rises = 0;
    while ( esp_timer_get_time() - startUs < seconds * 1000000LL ) {
        const int now = gpio_get_level( pin );
        const int64_t ms = ( esp_timer_get_time() - startUs ) / 1000;
        if ( now != last ) {
            printf( "TRACE %6lld ms INT1 %d -> %d\n", ms, last, now );
            last = now;
            rises += now;
        }
        // After 3 s: STATUS1 once, then at each rise (as the sleep loop does).
        if ( ( !readOnce && ms >= 3000 ) || ( readOnce && now == 1 ) ) {
            uint8_t status1 = 0;
            readRegisters( REG_STATUS1, &status1, 1 );
            esp_rom_delay_us( 1000 );
            const int after = gpio_get_level( pin );
            if ( !readOnce || ( status1 & 0x04 ) || after != now ) {
                printf( "TRACE %6lld ms STATUS1 0x%02X, INT1 %d -> %d\n", ms, status1, now, after );
            }
            events += ( status1 & 0x04 ) ? 1 : 0;
            last = after;
            readOnce = true;
            if ( after == 1 ) {
                // Still HIGH after the read: driven or floating? The internal pull-down tells.
                gpio_pulldown_en( pin );
                esp_rom_delay_us( 100 );
                const int pulled = gpio_get_level( pin );
                gpio_pulldown_dis( pin );
                printf( "TRACE %6lld ms INT1 stays HIGH; with the pull-down %d\n", ms, pulled );
                vTaskDelay( pdMS_TO_TICKS( 500 ) );
            }
        }
        vTaskDelay( 1 );
    }
    printf( "TRACE done: %d mg, handshake on %s, %d s, rises %d, WoM events %d, INT1 %d\n", thresholdMg,
            statusHandshake ? "STATUSINT" : "INT1", seconds, rises, events, gpio_get_level( pin ) );
    endWakeOnMotion();
}

esp_err_t Motion::armNoMotion( uint8_t ctrl2, uint8_t threshold, uint8_t window )
{
    // DS 9.4: configured with the sensors off; two CTRL9 0x0E commands, CAL4_H telling which set.
    esp_err_t err = writeRegister( REG_CTRL7, 0x00 );
    err = err == ESP_OK ? writeRegister( REG_CTRL1, 0x48 ) : err;  // address auto-increment, INT1 on
    esp_rom_delay_us( 15000 );
    // Handshake on STATUSINT (bit7), motion events on INT1 (bit6); the engine enabled below.
    err = err == ESP_OK ? writeRegister( REG_CTRL8, 0xC0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CTRL2, ctrl2 ) : err;
    // First set: Any-Motion thresholds unused (0), No-Motion X/Y/Z, MOTION_MODE_CTRL = No-Motion
    // with AND logic on X, Y and Z (0xF0).
    err = err == ESP_OK ? writeRegister( REG_CAL1_L, 0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL1_H, 0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL2_L, 0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL2_H, threshold ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL3_L, threshold ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL3_H, threshold ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL4_L, 0xF0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL4_H, 0x01 ) : err;
    err = err == ESP_OK ? ctrl9Command( 0x0E ) : err;
    // Second set: Any-Motion window, No-Motion window, Significant-Motion windows unused.
    err = err == ESP_OK ? writeRegister( REG_CAL1_L, 1 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL1_H, window ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL2_L, 0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL2_H, 0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL3_L, 0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL3_H, 0 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CAL4_H, 0x02 ) : err;
    err = err == ESP_OK ? ctrl9Command( 0x0E ) : err;
    err = err == ESP_OK ? writeRegister( REG_CTRL8, 0xC4 ) : err;
    err = err == ESP_OK ? writeRegister( REG_CTRL7, CTRL7_ACCEL_ON ) : err;
    return err;
}

// The sensor's axes follow the panel (+X to its top edge, +Y to its right edge); the turned
// picture has its top at the panel's left edge and its right side at the panel's top.
static void toPicture( int16_t mg[3] )
{
    if ( Screen::Landscape ) {
        const int16_t x = mg[0];
        mg[0] = static_cast<int16_t>( -mg[1] );
        mg[1] = x;
    }
}

esp_err_t Motion::readNoMotion( uint8_t &status1, int16_t mg[3] )
{
    esp_err_t err = readRegisters( REG_STATUS1, &status1, 1 );
    uint8_t raw[6] = {};
    err = err == ESP_OK ? readRegisters( REG_AX_L, raw, 6 ) : err;
    for ( int i = 0; i < 3; ++i ) {
        mg[i] = static_cast<int16_t>( static_cast<int16_t>( raw[2 * i] | raw[2 * i + 1] << 8 ) * 1000 / s_lsbPerG );
    }
    toPicture( mg );
    return err;
}

esp_err_t Motion::endNoMotion()
{
    const esp_err_t err = writeRegister( REG_CTRL8, 0x00 );
    const esp_err_t downErr = powerDown();
    return err != ESP_OK ? err : downErr;
}

void Motion::traceNoMotion( uint8_t ctrl2, uint8_t threshold, uint8_t window, int intGpio, int seconds )
{
    const gpio_num_t pin = static_cast<gpio_num_t>( intGpio );
    const int64_t startUs = esp_timer_get_time();
    const esp_err_t err = armNoMotion( ctrl2, threshold, window );
    printf( "NOMO start: CTRL2 0x%02X, threshold 0x%02X, window %u, %d s: %s\n", ctrl2, threshold, window, seconds,
            esp_err_to_name( err ) );
    int highMs = 0;
    while ( err == ESP_OK && esp_timer_get_time() - startUs < seconds * 1000000LL ) {
        const int64_t ms = ( esp_timer_get_time() - startUs ) / 1000;
        uint8_t status1 = 0;
        int16_t mg[3] = {};
        readNoMotion( status1, mg );
        // INT1 every 2 ms for 100 ms: its rises (the engine pulses it at each still sample).
        int rises = 0;
        int last = gpio_get_level( pin );
        for ( int k = 0; k < 50; ++k ) {
            const int level = gpio_get_level( pin );
            rises += level == 1 && last == 0 ? 1 : 0;
            highMs += level ? 2 : 0;
            last = level;
            esp_rom_delay_us( 2000 );
        }
        printf( "NOMO %6lld ms rises %d STATUS1 0x%02X mg %d %d %d\n", ms, rises, status1, mg[0], mg[1], mg[2] );
        vTaskDelay( 1 );
    }
    printf( "NOMO done: INT1 high %d ms of %d s\n", highMs, seconds );
    endNoMotion();
}

esp_err_t Motion::ctrl9Command( uint8_t command )
{
    esp_err_t err = writeRegister( REG_CTRL9, command );
    bool done = false;
    for ( int i = 0; i < 100 && err == ESP_OK && !done; ++i ) {
        uint8_t status = 0;
        err = readRegisters( REG_STATUSINT, &status, 1 );
        done = ( status & 0x80 ) != 0;
        if ( !done ) {
            esp_rom_delay_us( 1000 );
        }
    }
    if ( err == ESP_OK && !done ) {
        err = ESP_ERR_TIMEOUT;
    }
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CTRL9, 0x00 );
    }
    for ( int i = 0; i < 100 && err == ESP_OK && done; ++i ) {
        uint8_t status = 0;
        err = readRegisters( REG_STATUSINT, &status, 1 );
        done = ( status & 0x80 ) != 0;
        if ( done ) {
            esp_rom_delay_us( 1000 );
        }
    }
    return err;
}

esp_err_t Motion::endWakeOnMotion()
{
    esp_err_t err = writeRegister( REG_CTRL7, 0x00 );
    // The No-Motion engine of a validator interrupted by a reset off too (CTRL8's default).
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CTRL8, 0x00 );
    }
    // The oscillator on for the CTRL9 command (after a power-down), INT pins high-Z.
    if ( err == ESP_OK ) {
        err = writeRegister( REG_CTRL1, CTRL1_ON );
    }
    if ( err == ESP_OK ) {
        esp_rom_delay_us( 15000 );
        err = writeRegister( REG_CAL1_L, 0x00 );
    }
    if ( err == ESP_OK ) {
        err = ctrl9Command( 0x08 );
    }
    const esp_err_t downErr = powerDown();
    return err != ESP_OK ? err : downErr;
}

esp_err_t Motion::readWakeStatus( bool &wom )
{
    uint8_t status = 0;
    const esp_err_t err = readRegisters( REG_STATUS1, &status, 1 );
    wom = err == ESP_OK && ( status & 0x04 ) != 0;
    return err;
}

esp_err_t Motion::sample( Reading &reading )
{
    reading = {};
    reading.readyMs = 255;
    esp_err_t err = powerUp( CTRL2_2G_112HZ );
    if ( err == ESP_OK ) {
        err = readUntilSamples( s_settleSamples + s_averageSamples, reading );
    }
    const esp_err_t off = powerDown();
    return err != ESP_OK ? err : off;
}

static const int64_t s_streamSettleUs = 40000;

esp_err_t Motion::setStreaming( bool on )
{
    if ( m_device == nullptr || on == m_streaming ) {
        return ESP_OK;
    }
    const esp_err_t err = on ? powerUp( CTRL2_2G_56HZ ) : powerDown();
    // Off only once the power-down worked, so that the next call (the display's stop at the
    // latest) tries again: the sensor keeps its power across the ESP32's sleep. A power-up that
    // failed counts as on, for the same reason; its reads fail and are skipped.
    m_streaming = on || err != ESP_OK;
    if ( on ) {
        m_streamStartUs = esp_timer_get_time();
    }
    ESP_LOGI( TAG, "Accelerometer streaming %s: %s", on ? "on" : "off", esp_err_to_name( err ) );
    return err;
}

bool Motion::streaming() const
{
    return m_streaming;
}

esp_err_t Motion::readLatest( int16_t mg[3] )
{
    if ( m_device == nullptr || !m_streaming ) {
        return ESP_ERR_INVALID_STATE;
    }
    // Until two samples' time after the power-up (56 Hz) the data registers still hold the value
    // from before the power-down, or zeros: the level's filter would start from it.
    if ( esp_timer_get_time() - m_streamStartUs < s_streamSettleUs ) {
        return ESP_ERR_NOT_FINISHED;
    }
    uint8_t data[6] = {};
    const esp_err_t err = readRegisters( REG_AX_L, data, sizeof( data ) );
    if ( err != ESP_OK ) {
        return err;
    }
    for ( int axis = 0; axis < 3; ++axis ) {
        const int16_t value = static_cast<int16_t>( data[2 * axis] | ( data[2 * axis + 1] << 8 ) );
        mg[axis] = static_cast<int16_t>( value * 1000 / s_lsbPerG );
    }
    toPicture( mg );
    return ESP_OK;
}

void Motion::restart( int offMinutes )
{
    s_offMinutes = offMinutes;
    s_hasReference = false;
    s_stillChecks = 0;
}

// System time starts at power-on and keeps running in deep sleep.
static uint32_t systemSeconds()
{
    timeval now = {};
    gettimeofday( &now, nullptr );
    return static_cast<uint32_t>( now.tv_sec );
}

bool Motion::checkDue() const
{
    // 30 s early still counts: the minute wakes do not land on exact seconds.
    const uint32_t intervalS = CONFIG_WATCH_MOTION_CHECK_MIN * 60 - 30;
    return s_offMinutes > 0 && !( s_hasReference && systemSeconds() - s_lastCheckSeconds < intervalS );
}

bool Motion::stillTooLong()
{
    if ( !checkDue() ) {
        return false;
    }
    s_lastCheckSeconds = systemSeconds();

    Reading reading = {};
    const esp_err_t err = sample( reading );
    if ( err != ESP_OK ) {
        // Counted as no motion, so that a broken sensor cannot keep the watch out of off mode.
        ++s_stillChecks;
        ESP_LOGE( TAG, "Motion check failed: %s", esp_err_to_name( err ) );
    } else if ( !s_hasReference ) {
        s_stillChecks = 0;
        ESP_LOGI( TAG, "Motion reference x=%d y=%d z=%d mg", reading.mg[0], reading.mg[1], reading.mg[2] );
    } else {
        int change = 0;
        for ( int axis = 0; axis < 3; ++axis ) {
            const int axisChange = abs( reading.mg[axis] - s_referenceMg[axis] );
            if ( axisChange > change ) {
                change = axisChange;
            }
        }
        s_stillChecks = change > s_thresholdMg ? 0 : s_stillChecks + 1;
        ESP_LOGI( TAG, "Motion check: change %d mg, still for %d checks", change, s_stillChecks );
    }
    if ( err == ESP_OK ) {
        s_hasReference = true;
        for ( int axis = 0; axis < 3; ++axis ) {
            s_referenceMg[axis] = reading.mg[axis];
        }
    }
    return s_stillChecks * CONFIG_WATCH_MOTION_CHECK_MIN >= s_offMinutes;
}

int Motion::offShareLeft() const
{
    if ( s_offMinutes <= 0 ) {
        return -1;
    }
    // The checks that must find no motion, a check interval apart (stillTooLong()).
    const int intervalS = CONFIG_WATCH_MOTION_CHECK_MIN * 60;
    const int needed = ( s_offMinutes + CONFIG_WATCH_MOTION_CHECK_MIN - 1 ) / CONFIG_WATCH_MOTION_CHECK_MIN;
    const int totalS = needed * intervalS;
    if ( !s_hasReference ) {
        return 1000;
    }
    timeval now = {};
    gettimeofday( &now, nullptr );
    const int sinceCheckS = static_cast<int>( static_cast<uint32_t>( now.tv_sec ) - s_lastCheckSeconds );
    int leftS = ( needed - s_stillChecks ) * intervalS - sinceCheckS;
    leftS = leftS < 0 ? 0 : ( leftS > totalS ? totalS : leftS );
    return static_cast<int>( static_cast<int64_t>( leftS ) * 1000 / totalS );
}

esp_err_t Motion::readUntilSamples( int samples, Reading &reading )
{
    // Power-down keeps the output registers, so a new sample shows only as a new time stamp.
    // One read covers TIMESTAMP 0x30-0x32, TEMP 0x33-0x34 and AX, AY, AZ 0x35-0x3A.
    uint8_t data[11] = {};
    const int64_t start = esp_timer_get_time();
    esp_err_t err = readRegisters( REG_TIMESTAMP_L, data, sizeof( data ) );
    uint32_t lastStamp = data[0] | ( data[1] << 8 ) | ( data[2] << 16 );
    int count = 0;
    int32_t sum[3] = { 0, 0, 0 };
    int16_t low[3] = { 0, 0, 0 };
    int16_t high[3] = { 0, 0, 0 };
    while ( err == ESP_OK && count < samples ) {
        const int64_t elapsedUs = esp_timer_get_time() - start;
        if ( elapsedUs > s_maxWaitMs * 1000 ) {
            return ESP_ERR_TIMEOUT;
        }
        esp_rom_delay_us( 1000 );
        err = readRegisters( REG_TIMESTAMP_L, data, sizeof( data ) );
        const uint32_t stamp = data[0] | ( data[1] << 8 ) | ( data[2] << 16 );
        if ( err != ESP_OK || stamp == lastStamp ) {
            continue;
        }
        lastStamp = stamp;
        ++count;
        if ( count == 1 ) {
            reading.readyMs = static_cast<uint8_t>( ( esp_timer_get_time() - start ) / 1000 );
        }
        if ( count <= s_settleSamples ) {
            continue;
        }
        for ( int axis = 0; axis < 3; ++axis ) {
            const int16_t value = static_cast<int16_t>( data[5 + 2 * axis] | ( data[6 + 2 * axis] << 8 ) );
            sum[axis] += value;
            if ( count == s_settleSamples + 1 || value < low[axis] ) {
                low[axis] = value;
            }
            if ( count == s_settleSamples + 1 || value > high[axis] ) {
                high[axis] = value;
            }
        }
    }
    if ( err != ESP_OK ) {
        return err;
    }
    const int averaged = samples - s_settleSamples;
    int spread = 0;
    for ( int axis = 0; axis < 3; ++axis ) {
        reading.mg[axis] = static_cast<int16_t>( sum[axis] / averaged * 1000 / s_lsbPerG );
        const int axisSpread = ( high[axis] - low[axis] ) * 1000 / s_lsbPerG;
        if ( axisSpread > spread ) {
            spread = axisSpread;
        }
    }
    reading.spreadMg = static_cast<uint8_t>( spread > 255 ? 255 : spread );
    return ESP_OK;
}

#if CONFIG_WATCH_MOTION_LOG
struct MotionLogEntry
{
    uint32_t seconds;
    Motion::Reading reading;
};

static const int s_logCapacity = 160;

// Kept in RTC memory: cleared on power-on and reset.
RTC_DATA_ATTR static MotionLogEntry s_log[s_logCapacity];
RTC_DATA_ATTR static uint32_t s_logCount;
#endif

void Motion::recordLog()
{
#if CONFIG_WATCH_MOTION_LOG
    if ( s_logCount >= s_logCapacity ) {
        return;
    }
    const int64_t start = esp_timer_get_time();
    Reading reading = {};
    const esp_err_t err = sample( reading );
    const int awakeMs = static_cast<int>( ( esp_timer_get_time() - start ) / 1000 );
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Motion sample failed: %s", esp_err_to_name( err ) );
        return;
    }
    // System time starts at power-on and keeps running in deep sleep.
    timeval now = {};
    gettimeofday( &now, nullptr );
    s_log[s_logCount].seconds = static_cast<uint32_t>( now.tv_sec );
    s_log[s_logCount].reading = reading;
    ++s_logCount;
    ESP_LOGI( TAG, "Motion x=%d y=%d z=%d mg, spread %u mg, ready %u ms, %d ms in all", reading.mg[0],
              reading.mg[1], reading.mg[2], reading.spreadMg, reading.readyMs, awakeMs );
#endif
}

void Motion::printLog()
{
#if CONFIG_WATCH_MOTION_LOG
    ESP_LOGI( TAG, "Motion log: %" PRIu32 " of %d samples", s_logCount, s_logCapacity );
    for ( uint32_t i = 0; i < s_logCount; ++i ) {
        const MotionLogEntry &entry = s_log[i];
        ESP_LOGI( TAG, "Motion sample %" PRIu32 ": t=%" PRIu32 " s, x=%d y=%d z=%d mg, spread=%u mg, ready=%u ms",
                  i, entry.seconds, entry.reading.mg[0], entry.reading.mg[1], entry.reading.mg[2],
                  entry.reading.spreadMg, entry.reading.readyMs );
    }
#endif
}
