#include "WeatherStore.h"

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "weather";
static const char *s_namespace = "weather";
static const char *s_key = "forecast";

void WeatherStore::load( Weather &weather )
{
    weather = {};
    nvs_handle_t handle = 0;
    if ( nvs_open( s_namespace, NVS_READONLY, &handle ) != ESP_OK ) {
        return;
    }
    size_t size = sizeof( weather );
    if ( nvs_get_blob( handle, s_key, &weather, &size ) != ESP_OK || size != sizeof( weather ) ||
         weather.hourCount > Weather::HourCount || weather.dayCount > Weather::DayCount ) {
        weather = {};
    }
    nvs_close( handle );
}

void WeatherStore::save( const Weather &weather )
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open( s_namespace, NVS_READWRITE, &handle );
    if ( err == ESP_OK ) {
        err = nvs_set_blob( handle, s_key, &weather, sizeof( weather ) );
        if ( err == ESP_OK ) {
            err = nvs_commit( handle );
        }
        nvs_close( handle );
    }
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Save failed: %s", esp_err_to_name( err ) );
    }
}
