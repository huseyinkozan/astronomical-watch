#include "SystemLoad.h"

#include "driver/temperature_sensor.h"
#include "esp_heap_caps.h"
#include "esp_ipc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "FaceConfig.h"

static uint32_t s_time = 0;  // of the last reading, microseconds
static uint32_t s_idle[portNUM_PROCESSORS] = {};
static int s_load = -1;
static temperature_sensor_handle_t s_sensor = nullptr;

static void nothing( void * )
{
}

// Both cores' busy share since the last call in percent, half of it from the value before.
static int cpuLoad()
{
    uint32_t idle = 0;
    for ( int core = 0; core < portNUM_PROCESSORS; ++core ) {
        // FreeRTOS counts a task's time when it leaves the core: a call there makes the idle task leave.
        esp_ipc_call_blocking( core, nothing, nullptr );
        const uint32_t counter = ulTaskGetIdleRunTimeCounterForCore( core );
        idle += counter - s_idle[core];
        s_idle[core] = counter;
    }
    const uint32_t now = static_cast<uint32_t>( esp_timer_get_time() );
    const uint32_t span = now - s_time;
    s_time = now;
    const int free = static_cast<int>( static_cast<uint64_t>( idle ) * 100 / ( static_cast<uint64_t>( span ) * portNUM_PROCESSORS + 1 ) );
    const int load = free > 100 ? 0 : 100 - free;
    s_load = s_load < 0 ? load : ( s_load + load + 1 ) / 2;
    return s_load;
}

// Of the internal RAM, the scarce one; the external 8 MB are nearly empty.
static int ramUsed()
{
    const size_t total = heap_caps_get_total_size( MALLOC_CAP_INTERNAL );
    return total == 0 ? -1 : static_cast<int>( ( total - heap_caps_get_free_size( MALLOC_CAP_INTERNAL ) ) * 100 / total );
}

// In degrees Celsius; the sensor is on only for the reading.
static bool chipTemperature( float &celsius )
{
    if ( s_sensor == nullptr ) {
        const temperature_sensor_config_t config = TEMPERATURE_SENSOR_CONFIG_DEFAULT( -10, 80 );
        if ( temperature_sensor_install( &config, &s_sensor ) != ESP_OK ) {
            s_sensor = nullptr;
            return false;
        }
    }
    if ( temperature_sensor_enable( s_sensor ) != ESP_OK ) {
        return false;
    }
    const bool read = temperature_sensor_get_celsius( s_sensor, &celsius ) == ESP_OK;
    temperature_sensor_disable( s_sensor );
    return read;
}

void SystemLoad::read( const uint8_t gauges[Corners::CornerCount], Corners::Context &context )
{
    context.cpuLoad = -1;
    context.ramUsed = -1;
    context.temperatureValid = false;
    for ( int i = 0; i < Corners::CornerCount; ++i ) {
        if ( gauges[i] == FaceConfig::CpuGauge && context.cpuLoad < 0 ) {
            context.cpuLoad = cpuLoad();
        } else if ( gauges[i] == FaceConfig::RamGauge ) {
            context.ramUsed = ramUsed();
        } else if ( gauges[i] == FaceConfig::TemperatureGauge && !context.temperatureValid ) {
            context.temperatureValid = chipTemperature( context.temperature );
        }
    }
}
