#pragma once

#include <cstdint>

#include "driver/i2c_master.h"
#include "esp_err.h"

// QMI8658A accelerometer, sampled once at wide intervals (docs/power.md): it is
// switched on, a few samples are averaged and it is powered down again (about 6 uA).
// Register meanings: QMI8658A datasheet Rev A; board notes in docs/hardware.md.
class Motion
{
public:
    struct Reading
    {
        int16_t mg[3];      // average of the samples, x, y, z in mg
        uint8_t spreadMg;   // largest max - min of one axis over the samples (noise or motion)
        uint8_t readyMs;    // from enabling the accelerometer to its first new sample, 255 if none
    };

    // Adds the device to the bus once; later calls keep it.
    esp_err_t init( i2c_master_bus_handle_t bus );

    // Takes one reading and powers the accelerometer down again, also after an error.
    esp_err_t sample( Reading &reading );

    // A new always-on period (after a PWR wake): the next check takes a new reference.
    // `offMinutes` is the auto-off setting, kept in RTC memory for the minute wakes; 0 is never.
    void restart( int offMinutes );

    // Always-on minute wake: every CONFIG_WATCH_MOTION_CHECK_MIN it takes a reading and compares
    // it with the one before. True once `offMinutes` have passed without a change above the
    // no-motion threshold; always false, without a reading, when it is 0.
    bool stillTooLong();
    // The next stillTooLong() takes a reading (a wake-on-motion must end before it).
    bool checkDue() const;

    // Always-on: the share of the time until stillTooLong() powers the watch off, if it stays
    // still, in thousandths (for the timeout gauge); -1 when it never does (the setting 0).
    int offShareLeft() const;

    // Active mode (the spirit level, the alidade): while on, the accelerometer runs at about 56 Hz
    // (ODR code 0111 from the internal oscillator) and readLatest() takes its newest sample; off
    // powers it down again (about 6 uA). Only the part that shows the readings keeps it on.
    esp_err_t setStreaming( bool on );
    bool streaming() const;
    // The newest sample, x y z in mg (the sensor's axes, docs/hardware.md).
    esp_err_t readLatest( int16_t mg[3] );

    // Wake-on-motion (RaiseWake; docs/hardware.md, "QMI8658"): the accelerometer at low power (21 Hz, +-2 g), INT1 push-pull starting LOW, each change above
    // `thresholdMg` (1-255) between two samples toggles INT1 (GPIO21). powerDown() through
    // sample() or setStreaming() ends it.
    esp_err_t armWakeOnMotion( uint8_t thresholdMg );
    // Ends wake-on-motion as datasheet section 12.6 says (sensors off, threshold 0, the WoM
    // command again), then power-down: in WoM mode the chip generates no data, and it keeps the
    // mode through ESP32 resets. A soft reset would do it too, but the chip then restores
    // CTRL1's default (no address auto-increment) at its next power-up (docs/hardware.md).
    esp_err_t endWakeOnMotion();
    // Reads STATUS1, which clears its WoM bit; `wom` is that bit. INT1 stays as it is: on this
    // chip it only toggles at each event (docs/hardware.md), whatever the datasheet says.
    esp_err_t readWakeStatus( bool &wom );
    // Validator trace (docs/hardware.md, open question 10): arms WoM as armWakeOnMotion() does,
    // with the CTRL9 handshake on INT1 (CTRL8.bit7 = 0) or on STATUSINT only (1), printing INT1's
    // level (`intGpio`) after each step; then watches INT1 for `seconds`, reading STATUS1 only
    // after 3 s and at each rise, and counts the WoM events. `seconds` 0: armed and left so, to
    // check endWakeOnMotion() at the next reset.
    void traceWakeOnMotion( uint8_t thresholdMg, bool statusHandshake, int intGpio, int seconds );
    // Validator trace of the No-Motion engine (DS section 9; docs/hardware.md, "QMI8658"): only
    // No-Motion on all three axes with AND logic, routed to INT1, the accelerometer at `ctrl2`
    // (0x0D low power 21 Hz, 0x07 normal 56 Hz), the raw threshold byte `threshold` for each
    // axis and `window` samples. For `seconds` prints every 100 ms INT1's rises (sampled every
    // 2 ms), STATUS1 and a reading. Ends in power-down.
    void traceNoMotion( uint8_t ctrl2, uint8_t threshold, uint8_t window, int intGpio, int seconds );
    // The No-Motion engine as traceNoMotion() arms it, left running (it outlives ESP32 deep
    // sleep); readNoMotion() takes STATUS1 and the newest sample in mg, endNoMotion() switches the
    // engine off and powers the accelerometer down.
    esp_err_t armNoMotion( uint8_t ctrl2, uint8_t threshold, uint8_t window );
    esp_err_t readNoMotion( uint8_t &status1, int16_t mg[3] );
    esp_err_t endNoMotion();

    // Measurement build (CONFIG_WATCH_MOTION_LOG): one reading per call kept in RTC memory,
    // printed on a PWR wake. Used to choose the no-motion threshold (docs/hardware.md).
    void recordLog();
    void printLog();

private:
    // The CTRL9 protocol (QMI8658A): the command, CmdDone in STATUSINT bit7, the ACK, CmdDone
    // cleared (the handshake may hold INT1 HIGH until then).
    esp_err_t ctrl9Command( uint8_t command );
    esp_err_t readRegisters( uint8_t reg, uint8_t *values, int count );
    esp_err_t writeRegister( uint8_t reg, uint8_t value );
    esp_err_t readUntilSamples( int samples, Reading &reading );

    esp_err_t powerUp( uint8_t ctrl2 );
    esp_err_t powerDown();

    i2c_master_dev_handle_t m_device = nullptr;
    bool m_streaming = false;
    // When the stream was powered up (esp_timer time): its first samples are not read yet.
    int64_t m_streamStartUs = 0;
};
