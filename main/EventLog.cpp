#include "EventLog.h"

#include <cstdio>
#include <ctime>

#include "ExtraStore.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const char *TAG = "events";
static const char *s_namespace = "events";
// Each takes 3 of the partition's about 1900 places; a week or more, in development mode about five days.
static const int s_capacity = 256;

static_assert( sizeof( EventLog::Entry ) == 32, "keep the NVS entries small" );

static void key( char *text, size_t size, int index )
{
    snprintf( text, size, "e%03d", index );
}

void EventLog::add( Entry entry, uint32_t utcTime )
{
    entry.time = utcTime;
    if ( utcTime == 0 ) {
        entry.flags |= TimeInvalid;
    }
    entry.heapMinimumKb = static_cast<uint16_t>( heap_caps_get_minimum_free_size( MALLOC_CAP_INTERNAL ) / 1024 );
    entry.mainStackFree = static_cast<uint16_t>( uxTaskGetStackHighWaterMark( nullptr ) );
    TaskHandle_t lvgl = xTaskGetHandle( "taskLVGL" );
    entry.lvglStackFree = lvgl != nullptr ? static_cast<uint16_t>( uxTaskGetStackHighWaterMark( lvgl ) ) : 0;

    nvs_handle_t handle = 0;
    esp_err_t err = ExtraStore::open( ExtraStore::Logs, s_namespace, NVS_READWRITE, handle );
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Event log open failed: %s", esp_err_to_name( err ) );
        return;
    }
    char name[8];
    uint16_t next = 0;
    nvs_get_u16( handle, "next", &next );
    key( name, sizeof( name ), next % s_capacity );
    err = nvs_set_blob( handle, name, &entry, sizeof( entry ) );
    if ( err == ESP_OK ) {
        err = nvs_set_u16( handle, "next", static_cast<uint16_t>( ( next + 1 ) % ( 2 * s_capacity ) ) );
    }
    if ( err == ESP_OK ) {
        err = nvs_commit( handle );
    }
    ExtraStore::close( ExtraStore::Logs, handle );
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Event log write failed: %s", esp_err_to_name( err ) );
    }
}

static void printLine( const char *line, void * )
{
    fputs( line, stdout );
}

void EventLog::print( int utcOffsetMinutes )
{
    write( utcOffsetMinutes, printLine, nullptr );
    fflush( stdout );
}

// Up to v0.0.14 the logs were in the settings' NVS partition and filled more than half of it: the events move, Raise's windows
// of the last power-off go.
void EventLog::moveOld()
{
    nvs_handle_t old = 0;
    if ( nvs_open( "raise", NVS_READWRITE, &old ) == ESP_OK ) {
        if ( nvs_erase_all( old ) == ESP_OK ) {
            nvs_commit( old );
        }
        nvs_close( old );
    }
    if ( nvs_open( s_namespace, NVS_READWRITE, &old ) != ESP_OK ) {
        return;
    }
    uint16_t oldNext = 0;
    nvs_handle_t handle = 0;
    if ( nvs_get_u16( old, "next", &oldNext ) == ESP_OK && ExtraStore::open( ExtraStore::Logs, s_namespace, NVS_READWRITE, handle ) == ESP_OK ) {
        uint16_t next = 0;
        esp_err_t err = nvs_get_u16( handle, "next", &next );
        // "next" comes last: with it here the move was done, only the old ones stayed.
        if ( err == ESP_ERR_NVS_NOT_FOUND ) {
            char name[8];
            // The ring had 128 entries up to v0.0.12, then 96.
            key( name, sizeof( name ), 96 );
            const int capacity = nvs_find_key( old, name, nullptr ) == ESP_OK ? 128 : 96;
            err = ESP_OK;
            for ( int i = 0; i < capacity && err == ESP_OK; ++i ) {
                Entry entry = {};
                size_t size = sizeof( entry );
                key( name, sizeof( name ), ( oldNext + i ) % capacity );
                if ( nvs_get_blob( old, name, &entry, &size ) == ESP_OK && size == sizeof( entry ) ) {
                    key( name, sizeof( name ), next );
                    err = nvs_set_blob( handle, name, &entry, sizeof( entry ) );
                    ++next;
                }
            }
            if ( err == ESP_OK ) {
                err = nvs_set_u16( handle, "next", next );
            }
            if ( err == ESP_OK ) {
                err = nvs_commit( handle );
            }
        }
        ExtraStore::close( ExtraStore::Logs, handle );
        if ( err == ESP_OK && nvs_erase_all( old ) == ESP_OK ) {
            nvs_commit( old );
        }
        ESP_LOGI( TAG, "Event log moved out of the settings' partition, %u entries: %s", next, esp_err_to_name( err ) );
    }
    nvs_close( old );
}

static void writeEntry( const EventLog::Entry &entry, int utcOffsetMinutes, EventLog::LineWriter writer, void *user )
{
    char line[256];
    char when[24] = "no time";
    if ( !( entry.flags & EventLog::TimeInvalid ) ) {
        const time_t local = static_cast<time_t>( entry.time ) + utcOffsetMinutes * 60;
        tm fields = {};
        gmtime_r( &local, &fields );
        strftime( when, sizeof( when ), "%Y-%m-%d %H:%M:%S", &fields );
    }
    snprintf( line, sizeof( line ),
              "EVENT %s type=%u code=%u flags=0x%02X battery=%u%%/%umV duration=%u touches=%u "
              "touch=0x%02X/0x%02X heapmin=%uK mainstack=%u lvglstack=%u wakes=%u longest=%ums pmu=0x%02X/0x%02X raise=%u/%u\n",
              when, entry.type, entry.code, entry.flags, entry.batteryPercent, entry.batteryMillivolts,
              entry.duration, entry.touches, entry.touchModeStart, entry.touchModeEnd, entry.heapMinimumKb,
              entry.mainStackFree, entry.lvglStackFree, entry.wakes, entry.longestWakeMs, entry.pmuPowerOn,
              entry.pmuPowerOff, entry.raiseWakes, entry.raiseLooks );
    writer( line, user );
}

void EventLog::write( int utcOffsetMinutes, LineWriter writer, void *user )
{
    // A few at a time: the store is closed while they are sent, and the idle task runs (a print takes seconds).
    static const int BatchSize = 16;
    writer( "EVENTS BEGIN\n", user );
    for ( int first = 0; first < s_capacity; first += BatchSize ) {
        Entry entries[BatchSize] = {};
        nvs_handle_t handle = 0;
        if ( ExtraStore::open( ExtraStore::Logs, s_namespace, NVS_READONLY, handle ) != ESP_OK ) {
            break;
        }
        uint16_t next = 0;
        nvs_get_u16( handle, "next", &next );
        // `next` counts to twice the capacity, so that a full ring is told from an empty one:
        // the oldest entry is the one after the last written, when it exists.
        for ( int i = 0; i < BatchSize; ++i ) {
            char name[8];
            size_t size = sizeof( Entry );
            key( name, sizeof( name ), ( next + first + i ) % s_capacity );
            if ( nvs_get_blob( handle, name, &entries[i], &size ) != ESP_OK ) {
                entries[i] = {};
            }
        }
        ExtraStore::close( ExtraStore::Logs, handle );
        for ( int i = 0; i < BatchSize; ++i ) {
            if ( entries[i].type != 0 ) {
                writeEntry( entries[i], utcOffsetMinutes, writer, user );
            }
        }
        vTaskDelay( 1 );
    }
    writer( "EVENTS END\n", user );
}
