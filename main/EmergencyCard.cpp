#include "EmergencyCard.h"

#include <cstring>

#include "TableText.h"

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "card";
static const char *s_namespace = "card";
static const char *s_key = "card";
#endif

bool EmergencyCard::empty() const
{
    for ( int i = 0; i < FieldCount; ++i ) {
        if ( fields[i][0] != '\0' ) {
            return false;
        }
    }
    return true;
}

void EmergencyCard::set( Field field, const char *text )
{
    TableText::copyPlain( text, fields[field], FieldSize );
}

#ifdef ESP_PLATFORM
void EmergencyCard::load()
{
    memset( fields, 0, sizeof( fields ) );
    nvs_handle_t handle = 0;
    if ( nvs_open( s_namespace, NVS_READONLY, &handle ) != ESP_OK ) {
        return;
    }
    size_t size = sizeof( fields );
    if ( nvs_get_blob( handle, s_key, fields, &size ) != ESP_OK || size != sizeof( fields ) ) {
        memset( fields, 0, sizeof( fields ) );
    }
    nvs_close( handle );
    for ( int i = 0; i < FieldCount; ++i ) {
        fields[i][FieldSize - 1] = '\0';
    }
}

void EmergencyCard::save() const
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open( s_namespace, NVS_READWRITE, &handle );
    if ( err == ESP_OK ) {
        err = nvs_set_blob( handle, s_key, fields, sizeof( fields ) );
        if ( err == ESP_OK ) {
            err = nvs_commit( handle );
        }
        nvs_close( handle );
    }
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Save failed: %s", esp_err_to_name( err ) );
    }
}
#endif
