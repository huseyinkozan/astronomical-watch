#include "CrashNote.h"

#include <cstdio>
#include <cstring>
#include <ctime>

#include "ExtraStore.h"
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_core_dump.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"

static const char *TAG = "crash";
static const char *s_namespace = "crashes";
static const int s_capacity = 8;
static const uint32_t s_magic = 0xC4A54E01;

struct Note
{
    uint32_t magic;  // other: noise after a power-on
    uint32_t aliveS;
    int8_t tile;
    int8_t page;
    int8_t part;
    char work[CrashNote::TaskCount][12];
};
RTC_NOINIT_ATTR static Note s_note;

struct Record
{
    uint32_t time;  // UTC, Unix seconds, 0: not read
    char text[460];
};

void CrashNote::shown( int tile, int page, int part )
{
    s_note.tile = static_cast<int8_t>( tile );
    s_note.page = static_cast<int8_t>( page );
    s_note.part = static_cast<int8_t>( part );
}

void CrashNote::work( Task task, const char *what )
{
    snprintf( s_note.work[task], sizeof( s_note.work[task] ), "%s", what );
}

void CrashNote::alive()
{
    s_note.aliveS = static_cast<uint32_t>( esp_timer_get_time() / 1000000 );
}

bool CrashNote::crashed()
{
    switch ( esp_reset_reason() ) {
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
        case ESP_RST_BROWNOUT:
        case ESP_RST_PWR_GLITCH:
        case ESP_RST_CPU_LOCKUP:
            return true;
        default:
            return false;
    }
}

static int addDump( char *text, int size )
{
    // A brownout writes no dump: the one in flash is of an earlier crash.
    esp_core_dump_summary_t summary = {};
    if ( esp_reset_reason() == ESP_RST_BROWNOUT || esp_reset_reason() == ESP_RST_PWR_GLITCH || esp_core_dump_image_check() != ESP_OK ||
         esp_core_dump_get_summary( &summary ) != ESP_OK ) {
        return 0;
    }
    int length = snprintf( text, size, " elf=%.9s task=%.15s at=0x%08x",
                           reinterpret_cast<const char *>( summary.app_elf_sha256 ), summary.exc_task,
                           static_cast<unsigned>( summary.exc_pc ) );
    // A watchdog's reset is no exception: noise there.
    if ( summary.ex_info.exc_cause < 64 ) {
        length += snprintf( text + length, size - length, " cause=%u address=0x%08x", static_cast<unsigned>( summary.ex_info.exc_cause ),
                            static_cast<unsigned>( summary.ex_info.exc_vaddr ) );
    }
    for ( uint32_t i = 0; i < summary.exc_bt_info.depth && i < 12; ++i ) {
        length += snprintf( text + length, size - length, "%s0x%08x", i == 0 ? " from=" : ",",
                            static_cast<unsigned>( summary.exc_bt_info.bt[i] ) );
    }
    char reason[80] = "";
    if ( esp_core_dump_get_panic_reason( reason, sizeof( reason ) ) == ESP_OK ) {
        for ( char *c = reason; *c != '\0'; ++c ) {
            *c = *c < ' ' ? ' ' : *c;
        }
        // Last, as it has spaces.
        length += snprintf( text + length, size - length, " reason=%s", reason );
    }
    return length;
}

void CrashNote::begin( uint32_t utcTime )
{
    if ( crashed() ) {
        // Static: the main task's stack is short.
        static Record s_record;
        s_record.time = utcTime;
        int length = snprintf( s_record.text, sizeof( s_record.text ), "reset=%d version=%s", static_cast<int>( esp_reset_reason() ),
                               esp_app_get_description()->version );
        if ( s_note.magic == s_magic ) {
            length += snprintf( s_record.text + length, sizeof( s_record.text ) - length, " alive=%us tile=%d page=%d part=%d main=%.11s internet=%.11s",
                                static_cast<unsigned>( s_note.aliveS ), s_note.tile, s_note.page, s_note.part, s_note.work[Main],
                                s_note.work[Internet] );
        }
        length += addDump( s_record.text + length, sizeof( s_record.text ) - length );

        nvs_handle_t handle = 0;
        esp_err_t err = ExtraStore::open( ExtraStore::Logs, s_namespace, NVS_READWRITE, handle );
        if ( err == ESP_OK ) {
            uint8_t next = 0;
            nvs_get_u8( handle, "next", &next );
            char key[4] = { 'c', static_cast<char>( '0' + next % s_capacity ), '\0' };
            err = nvs_set_blob( handle, key, &s_record, offsetof( Record, text ) + strlen( s_record.text ) + 1 );
            if ( err == ESP_OK ) {
                err = nvs_set_u8( handle, "next", static_cast<uint8_t>( ( next + 1 ) % s_capacity ) );
            }
            if ( err == ESP_OK ) {
                err = nvs_commit( handle );
            }
            ExtraStore::close( ExtraStore::Logs, handle );
        }
        ESP_LOGW( TAG, "Crash noted (%s): %s", esp_err_to_name( err ), s_record.text );
    }
    s_note = {};
    s_note.magic = s_magic;
}

void CrashNote::clear()
{
    nvs_handle_t handle = 0;
    esp_err_t err = ExtraStore::open( ExtraStore::Logs, s_namespace, NVS_READWRITE, handle );
    if ( err == ESP_OK ) {
        err = nvs_erase_all( handle );
        if ( err == ESP_OK ) {
            err = nvs_commit( handle );
        }
        ExtraStore::close( ExtraStore::Logs, handle );
    }
    const esp_err_t dumpErr = esp_core_dump_image_erase();
    printf( "CRASHES CLEARED %s, core dump %s\n", esp_err_to_name( err ), esp_err_to_name( dumpErr ) );
}

void CrashNote::write( int utcOffsetMinutes, LineWriter writer, void *user )
{
    nvs_handle_t handle = 0;
    if ( ExtraStore::open( ExtraStore::Logs, s_namespace, NVS_READONLY, handle ) != ESP_OK ) {
        return;
    }
    uint8_t next = 0;
    nvs_get_u8( handle, "next", &next );
    for ( int i = 0; i < s_capacity; ++i ) {
        Record record = {};
        size_t size = sizeof( record );
        const char key[4] = { 'c', static_cast<char>( '0' + ( next + i ) % s_capacity ), '\0' };
        if ( nvs_get_blob( handle, key, &record, &size ) != ESP_OK ) {
            continue;
        }
        record.text[sizeof( record.text ) - 1] = '\0';
        char when[24] = "no time";
        if ( record.time != 0 ) {
            const time_t local = static_cast<time_t>( record.time ) + utcOffsetMinutes * 60;
            tm fields = {};
            gmtime_r( &local, &fields );
            strftime( when, sizeof( when ), "%Y-%m-%d %H:%M:%S", &fields );
        }
        writer( "CRASH ", user );
        writer( when, user );
        writer( " ", user );
        writer( record.text, user );
        writer( "\n", user );
    }
    ExtraStore::close( ExtraStore::Logs, handle );
}
