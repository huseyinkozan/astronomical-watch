#include "WeatherStore.h"

#include <new>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "weather";
static const char *s_namespace = "weather";
static const char *s_forecastKey = "forecast";
static const char *s_seeingKey = "seeing";
static const char *s_seaKey = "sea";
static const char *s_stationKey = "station";
// The network log's newest entry since the power-on, tries 0: none.
RTC_FAST_ATTR static NetworkLog::Entry s_last;

static const char *s_networkKey = "network";
static const char *s_channelsKey = "channels";
static const char *s_sunKey = "sun";
static const char *s_magneticKey = "magnetic";

// The settings' NVS partition is almost full, and an update through the portal cannot change the partition table. So this
// part of the flash, after the last entry of partitions.csv (the core dump), is a partition only the program knows.
static const char *s_partition = "internet";
static const size_t s_partitionOffset = 0x830000;
static const size_t s_partitionSize = 0x8000;

static esp_err_t registerPartition()
{
    if ( esp_partition_find_first( ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, s_partition ) != nullptr ) {
        return ESP_OK;
    }
    return esp_partition_register_external( nullptr, s_partitionOffset, s_partitionSize, s_partition, ESP_PARTITION_TYPE_DATA,
                                            ESP_PARTITION_SUBTYPE_DATA_NVS, nullptr );
}

// Open only while it is used, so that NVS keeps no table of it in the internal heap.
static esp_err_t openStore( nvs_open_mode_t mode, nvs_handle_t &handle )
{
    esp_err_t err = registerPartition();
    if ( err == ESP_OK ) {
        err = nvs_flash_init_partition( s_partition );
    }
    if ( err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND ) {
        // Something else was here: all of this can be asked for again.
        err = nvs_flash_erase_partition( s_partition );
        if ( err == ESP_OK ) {
            err = nvs_flash_init_partition( s_partition );
        }
    }
    if ( err == ESP_OK ) {
        err = nvs_open_from_partition( s_partition, s_namespace, mode, &handle );
        if ( err != ESP_OK ) {
            nvs_flash_deinit_partition( s_partition );
        }
    }
    return err;
}

static void closeStore( nvs_handle_t handle )
{
    nvs_close( handle );
    nvs_flash_deinit_partition( s_partition );
}

static bool loadBlob( nvs_handle_t handle, const char *key, void *data, size_t size )
{
    size_t read = size;
    return nvs_get_blob( handle, key, data, &read ) == ESP_OK && read == size;
}

static void saveBlob( const char *key, const void *data, size_t size )
{
    nvs_handle_t handle = 0;
    esp_err_t err = openStore( NVS_READWRITE, handle );
    if ( err == ESP_OK ) {
        err = nvs_set_blob( handle, key, data, size );
        if ( err == ESP_OK ) {
            err = nvs_commit( handle );
        }
        closeStore( handle );
    }
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Save of %s failed: %s", key, esp_err_to_name( err ) );
    }
}

void WeatherStore::load( Weather &weather, Seeing &seeing, Sea &sea, Passes::Station &station, SpaceWeather::Sun &sun,
                         SpaceWeather::Magnetic &magnetic )
{
    nvs_handle_t handle = 0;
    // Fails until the first save: the namespace is not there yet.
    const bool open = openStore( NVS_READONLY, handle ) == ESP_OK;
    if ( !open || !loadBlob( handle, s_forecastKey, &weather, sizeof( weather ) ) || weather.hourCount > Weather::HourCount ||
         weather.dayCount > Weather::DayCount ) {
        weather = {};
    }
    if ( !open || !loadBlob( handle, s_seeingKey, &seeing, sizeof( seeing ) ) || seeing.count > Seeing::StepCount ) {
        seeing = {};
    }
    if ( !open || !loadBlob( handle, s_seaKey, &sea, sizeof( sea ) ) || sea.count > Sea::StepCount ) {
        sea = {};
    }
    if ( !open || !loadBlob( handle, s_stationKey, &station, sizeof( station ) ) || station.list.count < 0 ||
         station.list.count > Passes::MaxCount ) {
        station = {};
    }
    if ( !open || !loadBlob( handle, s_sunKey, &sun, sizeof( sun ) ) || sun.spotCount > SpaceWeather::Sun::MaxSpots ) {
        sun = {};
    }
    if ( !open || !loadBlob( handle, s_magneticKey, &magnetic, sizeof( magnetic ) ) || magnetic.count > SpaceWeather::Magnetic::StepCount ) {
        magnetic = {};
    }
    if ( open ) {
        closeStore( handle );
    }
}

void WeatherStore::save( const Weather &weather )
{
    saveBlob( s_forecastKey, &weather, sizeof( weather ) );
}

void WeatherStore::save( const Seeing &seeing )
{
    saveBlob( s_seeingKey, &seeing, sizeof( seeing ) );
}

void WeatherStore::save( const Sea &sea )
{
    saveBlob( s_seaKey, &sea, sizeof( sea ) );
}

void WeatherStore::save( const Passes::Station &station )
{
    saveBlob( s_stationKey, &station, sizeof( station ) );
}

void WeatherStore::save( const SpaceWeather::Sun &sun )
{
    saveBlob( s_sunKey, &sun, sizeof( sun ) );
}

void WeatherStore::save( const SpaceWeather::Magnetic &magnetic )
{
    saveBlob( s_magneticKey, &magnetic, sizeof( magnetic ) );
}

void WeatherStore::load( SyncRules::Channels &channels )
{
    nvs_handle_t handle = 0;
    channels = {};
    if ( openStore( NVS_READONLY, handle ) == ESP_OK ) {
        if ( !loadBlob( handle, s_channelsKey, &channels, sizeof( channels ) ) ) {
            channels = {};
        }
        closeStore( handle );
    }
}

void WeatherStore::save( const SyncRules::Channels &channels )
{
    saveBlob( s_channelsKey, &channels, sizeof( channels ) );
}

// Null without memory; the caller deletes it.
static NetworkLog::Ring *loadRing()
{
    NetworkLog::Ring *ring = new ( std::nothrow ) NetworkLog::Ring();
    nvs_handle_t handle = 0;
    if ( ring != nullptr && openStore( NVS_READONLY, handle ) == ESP_OK ) {
        if ( !loadBlob( handle, s_networkKey, ring, sizeof( *ring ) ) || ring->count > NetworkLog::Capacity || ring->next >= NetworkLog::Capacity ) {
            *ring = {};
        }
        closeStore( handle );
    }
    return ring;
}

void WeatherStore::log( const NetworkLog::Entry &entry )
{
    const NetworkLog::Entry before = s_last;
    const bool merged = NetworkLog::merge( s_last, entry );
    if ( merged && entry.scansOfAll == 0 ) {
        return;
    }
    NetworkLog::Ring *ring = loadRing();
    if ( ring == nullptr ) {
        return;
    }
    if ( merged ) {
        ring->replaceLast( s_last );
    } else {
        // With the tries since it was written.
        if ( before.tries != 0 ) {
            ring->replaceLast( before );
        }
        ring->add( entry );
        s_last = entry;
    }
    saveBlob( s_networkKey, ring, sizeof( *ring ) );
    delete ring;
}

void WeatherStore::writeLog( int utcOffsetMinutes, void ( *write )( const char *line, void *user ), void *user )
{
    NetworkLog::Ring *ring = loadRing();
    if ( ring == nullptr ) {
        return;
    }
    if ( s_last.tries != 0 ) {
        ring->replaceLast( s_last );
    }
    char line[256];
    for ( int i = 0; i < ring->count; ++i ) {
        NetworkLog::line( ring->at( i ), utcOffsetMinutes, line, sizeof( line ) );
        write( line, user );
    }
    delete ring;
}

void WeatherStore::erase()
{
    esp_err_t err = registerPartition();
    if ( err == ESP_OK ) {
        err = nvs_flash_erase_partition( s_partition );
    }
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Erase failed: %s", esp_err_to_name( err ) );
    }
}
