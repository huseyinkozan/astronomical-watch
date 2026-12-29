#include "FaceStore.h"

#include <cstddef>
#include <cstring>

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "faces";
static const char *s_namespace = "faces";
static const char *s_key = "list";
// Up to v0.0.14: always eight pages, the gauges after them. Read once, until the next save.
static const char *s_oldKey = "pages";
struct OldPages
{
    uint8_t count;
    FaceConfig::Page pages[8];
    uint8_t gauges[4];
    uint8_t gaugeParameters[4];
};

// The pages in use only: the NVS partition is small.
static size_t usedSize( int count )
{
    return offsetof( FaceConfig::Pages, pages ) + count * sizeof( FaceConfig::Page );
}

static bool readOld( nvs_handle_t handle, FaceConfig::Pages &pages )
{
    OldPages old = {};
    size_t size = sizeof( old );
    if ( nvs_get_blob( handle, s_oldKey, &old, &size ) != ESP_OK || size != sizeof( old ) || old.count > 8 ) {
        return false;
    }
    pages.count = old.count;
    memcpy( pages.gauges, old.gauges, sizeof( pages.gauges ) );
    memcpy( pages.gaugeParameters, old.gaugeParameters, sizeof( pages.gaugeParameters ) );
    memcpy( pages.pages, old.pages, sizeof( old.pages ) );
    return true;
}

void FaceStore::load( FaceConfig::Pages &pages )
{
    pages = {};
    size_t size = sizeof( pages );
    nvs_handle_t handle = 0;
    bool read = false;
    if ( nvs_open( s_namespace, NVS_READONLY, &handle ) == ESP_OK ) {
        read = ( nvs_get_blob( handle, s_key, &pages, &size ) == ESP_OK && size == usedSize( pages.count ) ) || readOld( handle, pages );
        nvs_close( handle );
    }
    if ( read ) {
        FaceConfig::clamp( pages );
    }
    if ( !read || !FaceConfig::valid( pages ) ) {
        FaceConfig::defaults( pages );
    }
}

void FaceStore::save( const FaceConfig::Pages &pages )
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open( s_namespace, NVS_READWRITE, &handle );
    if ( err == ESP_OK ) {
        err = nvs_set_blob( handle, s_key, &pages, usedSize( pages.count ) );
        if ( err == ESP_ERR_NVS_NOT_ENOUGH_SPACE ) {
            // The new list is written beside the old one: without room for both, the old one goes first.
            nvs_erase_key( handle, s_key );
            err = nvs_set_blob( handle, s_key, &pages, usedSize( pages.count ) );
        }
        if ( err == ESP_OK ) {
            nvs_erase_key( handle, s_oldKey );  // not found after the first save
            err = nvs_commit( handle );
        }
        nvs_close( handle );
    }
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Save failed: %s", esp_err_to_name( err ) );
    }
}
