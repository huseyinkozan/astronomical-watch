#include "WifiNetworks.h"

#include <cstring>
#include <strings.h>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "wifi";
static const char *s_namespace = "wifi";
static const char *s_key = "networks";
#endif

int WifiNetworks::find( const char *name ) const
{
    for ( int i = 0; i < count; ++i ) {
        if ( strcasecmp( networks[i].name, name ) == 0 ) {
            return i;
        }
    }
    return -1;
}

bool WifiNetworks::add( const char *name, const char *password )
{
    const size_t nameLength = strlen( name );
    const size_t passwordLength = strlen( password );
    if ( count >= MaxNetworks || nameLength == 0 || nameLength >= NameSize || passwordLength >= PasswordSize ||
         ( passwordLength > 0 && passwordLength < 8 ) || find( name ) >= 0 ) {
        return false;
    }
    Network &network = networks[count];
    network = {};
    memcpy( network.name, name, nameLength );
    memcpy( network.password, password, passwordLength );
    ++count;
    return true;
}

#ifdef ESP_PLATFORM
void WifiNetworks::load()
{
    *this = {};
    nvs_handle_t handle = 0;
    if ( nvs_open( s_namespace, NVS_READONLY, &handle ) != ESP_OK ) {
        return;
    }
    // Only the networks in use are stored: the NVS partition is small.
    size_t size = sizeof( networks );
    if ( nvs_get_blob( handle, s_key, networks, &size ) == ESP_OK && size % sizeof( Network ) == 0 ) {
        count = static_cast<int>( size / sizeof( Network ) );
    }
    nvs_close( handle );
    for ( int i = 0; i < count; ++i ) {
        networks[i].name[NameSize - 1] = '\0';
        networks[i].password[PasswordSize - 1] = '\0';
    }
}

void WifiNetworks::save() const
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open( s_namespace, NVS_READWRITE, &handle );
    if ( err == ESP_OK ) {
        if ( count > 0 ) {
            err = nvs_set_blob( handle, s_key, networks, count * sizeof( Network ) );
        } else {
            err = nvs_erase_key( handle, s_key );
            err = err == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : err;
        }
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
