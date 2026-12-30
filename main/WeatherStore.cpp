#include "WeatherStore.h"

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
