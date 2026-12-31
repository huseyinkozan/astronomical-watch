#include "ExtraStore.h"

#include "esp_partition.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"

struct Place
{
    const char *name;
    size_t offset;
    size_t size;
};

// After the last entry of partitions.csv (the core dump).
static const Place s_places[] = {
    { "internet", 0x830000, 0x8000 },
    { "logs", 0x838000, 0x10000 },
    { "radio", 0x848000, 0x10000 },
};

static SemaphoreHandle_t mutex()
{
    static StaticSemaphore_t s_storage;
    static SemaphoreHandle_t s_mutex = xSemaphoreCreateMutexStatic( &s_storage );
    return s_mutex;
}

static esp_err_t registerPartition( const Place &place )
{
    if ( esp_partition_find_first( ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, place.name ) != nullptr ) {
        return ESP_OK;
    }
    return esp_partition_register_external( nullptr, place.offset, place.size, place.name, ESP_PARTITION_TYPE_DATA,
                                            ESP_PARTITION_SUBTYPE_DATA_NVS, nullptr );
}

esp_err_t ExtraStore::open( Partition partition, const char *name, nvs_open_mode_t mode, nvs_handle_t &handle )
{
    const Place &place = s_places[partition];
    xSemaphoreTake( mutex(), portMAX_DELAY );
    esp_err_t err = registerPartition( place );
    if ( err == ESP_OK ) {
        err = nvs_flash_init_partition( place.name );
    }
    if ( err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND ) {
        // Something else was here; nothing in these partitions is a choice of the user.
        err = nvs_flash_erase_partition( place.name );
        if ( err == ESP_OK ) {
            err = nvs_flash_init_partition( place.name );
        }
    }
    if ( err == ESP_OK ) {
        err = nvs_open_from_partition( place.name, name, mode, &handle );
        if ( err != ESP_OK ) {
            nvs_flash_deinit_partition( place.name );
        }
    }
    if ( err != ESP_OK ) {
        xSemaphoreGive( mutex() );
    }
    return err;
}

void ExtraStore::close( Partition partition, nvs_handle_t handle )
{
    nvs_close( handle );
    nvs_flash_deinit_partition( s_places[partition].name );
    xSemaphoreGive( mutex() );
}

esp_err_t ExtraStore::erase( Partition partition )
{
    xSemaphoreTake( mutex(), portMAX_DELAY );
    esp_err_t err = registerPartition( s_places[partition] );
    if ( err == ESP_OK ) {
        err = nvs_flash_erase_partition( s_places[partition].name );
    }
    xSemaphoreGive( mutex() );
    return err;
}
