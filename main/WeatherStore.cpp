#include "WeatherStore.h"

#include <new>

#include "ExtraStore.h"
#include "esp_attr.h"
#include "esp_log.h"

static const char *TAG = "weather";
static const char *s_namespace = "weather";
static const char *s_forecastKey = "forecast";
static const char *s_seeingKey = "seeing";
static const char *s_seaKey = "sea";
static const char *s_airKey = "air";
static const char *s_tideKey = "tide";
static const char *s_stationKeys[Passes::StationCount] = { "station", "tiangong" };
// The network log's newest entry since the power-on, tries 0: none.
RTC_FAST_ATTR static NetworkLog::Entry s_last;

static const char *s_networkKey = "network";
static const char *s_channelsKey = "channels";
static const char *s_sunKey = "sun";
static const char *s_magneticKey = "magnetic";
static const char *s_quakesKey = "quakes";
static const char *s_asteroidsKey = "asteroids";
static const char *s_launchesKey = "launches";
static const char *s_cometKey = "comet";
static const char *s_seenKey = "seen";
static const char *s_fmKey = "fm";
static const char *s_shortKey = "short";

static esp_err_t openStore( nvs_open_mode_t mode, nvs_handle_t &handle )
{
    return ExtraStore::open( ExtraStore::InternetData, s_namespace, mode, handle );
}

static void closeStore( nvs_handle_t handle )
{
    ExtraStore::close( ExtraStore::InternetData, handle );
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

void WeatherStore::load( Weather &weather, Seeing &seeing, Sea &sea, Air &air, Passes::Station *stations, SpaceWeather::Sun &sun,
                         SpaceWeather::Magnetic &magnetic, Quakes &quakes, Asteroids &asteroids, Launches &launches,
                         Comet &comet, TideLevels &tide )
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
    if ( !open || !loadBlob( handle, s_airKey, &air, sizeof( air ) ) || air.count > Air::HourCount ) {
        air = {};
    }
    for ( int i = 0; i < Passes::StationCount; ++i ) {
        Passes::Station &station = stations[i];
        if ( !open || !loadBlob( handle, s_stationKeys[i], &station, sizeof( station ) ) || station.list.count < 0 ||
             station.list.count > Passes::MaxCount ) {
            station = {};
        }
    }
    if ( !open || !loadBlob( handle, s_sunKey, &sun, sizeof( sun ) ) || sun.spotCount > SpaceWeather::Sun::MaxSpots ) {
        sun = {};
    }
    if ( !open || !loadBlob( handle, s_magneticKey, &magnetic, sizeof( magnetic ) ) || magnetic.count > SpaceWeather::Magnetic::StepCount ) {
        magnetic = {};
    }
    if ( !open || !loadBlob( handle, s_quakesKey, &quakes, sizeof( quakes ) ) || quakes.count > Quakes::MaxCount ) {
        quakes = {};
    }
    if ( !open || !loadBlob( handle, s_asteroidsKey, &asteroids, sizeof( asteroids ) ) || asteroids.count > Asteroids::MaxCount ) {
        asteroids = {};
    }
    if ( !open || !loadBlob( handle, s_launchesKey, &launches, sizeof( launches ) ) || launches.count > Launches::MaxCount ) {
        launches = {};
    }
    if ( !open || !loadBlob( handle, s_cometKey, &comet, sizeof( comet ) ) ) {
        comet = {};
    }
    if ( !open || !loadBlob( handle, s_tideKey, &tide, sizeof( tide ) ) || tide.count > TideLevels::MaxWaters ) {
        tide = {};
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

void WeatherStore::save( const Air &air )
{
    saveBlob( s_airKey, &air, sizeof( air ) );
}

void WeatherStore::save( const TideLevels &tide )
{
    saveBlob( s_tideKey, &tide, sizeof( tide ) );
}

void WeatherStore::save( const Passes::Station &station, int id )
{
    saveBlob( s_stationKeys[id], &station, sizeof( station ) );
}

void WeatherStore::save( const SpaceWeather::Sun &sun )
{
    saveBlob( s_sunKey, &sun, sizeof( sun ) );
}

void WeatherStore::save( const SpaceWeather::Magnetic &magnetic )
{
    saveBlob( s_magneticKey, &magnetic, sizeof( magnetic ) );
}

void WeatherStore::save( const Quakes &quakes )
{
    saveBlob( s_quakesKey, &quakes, sizeof( quakes ) );
}

void WeatherStore::save( const Asteroids &asteroids )
{
    saveBlob( s_asteroidsKey, &asteroids, sizeof( asteroids ) );
}

void WeatherStore::save( const Launches &launches )
{
    saveBlob( s_launchesKey, &launches, sizeof( launches ) );
}

void WeatherStore::save( const Comet &comet )
{
    saveBlob( s_cometKey, &comet, sizeof( comet ) );
}

bool WeatherStore::load( FmList &fm )
{
    nvs_handle_t handle = 0;
    bool good = false;
    if ( openStore( NVS_READONLY, handle ) == ESP_OK ) {
        good = loadBlob( handle, s_fmKey, &fm, sizeof( fm ) ) && fm.count >= 0 && fm.count <= FmList::MaxCount;
        closeStore( handle );
    }
    for ( int i = 0; i < FmList::MaxCount; ++i ) {
        fm.stations[i].name[FmList::NameSize - 1] = '\0';
    }
    return good;
}

void WeatherStore::save( const FmList &fm )
{
    saveBlob( s_fmKey, &fm, sizeof( fm ) );
}

bool WeatherStore::load( ShortList &list )
{
    nvs_handle_t handle = 0;
    if ( ExtraStore::open( ExtraStore::RadioLists, s_namespace, NVS_READONLY, handle ) != ESP_OK ) {
        return false;
    }
    size_t size = sizeof( list );
    const esp_err_t err = nvs_get_blob( handle, s_shortKey, &list, &size );
    ExtraStore::close( ExtraStore::RadioLists, handle );
    bool good = err == ESP_OK && size >= offsetof( ShortList, rows ) && list.rowCount >= 0 && list.rowCount <= ShortList::MaxRows &&
                list.nameCount >= 0 && list.nameCount <= ShortList::MaxNames && size == list.usedSize();
    for ( int i = 0; good && i < ShortList::MaxNames; ++i ) {
        list.names[i][ShortList::NameSize - 1] = '\0';
    }
    for ( int i = 0; good && i < list.rowCount; ++i ) {
        good = list.rows[i].name < list.nameCount && list.rows[i].language[ShortList::LanguageSize - 1] == '\0';
    }
    return good;
}

void WeatherStore::save( const ShortList &list )
{
    nvs_handle_t handle = 0;
    esp_err_t err = ExtraStore::open( ExtraStore::RadioLists, s_namespace, NVS_READWRITE, handle );
    if ( err == ESP_OK ) {
        err = nvs_set_blob( handle, s_shortKey, &list, list.usedSize() );
        if ( err == ESP_OK ) {
            err = nvs_commit( handle );
        }
        ExtraStore::close( ExtraStore::RadioLists, handle );
    }
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Short wave list not saved: %s", esp_err_to_name( err ) );
    }
}

void WeatherStore::load( Tray::Seen &seen )
{
    nvs_handle_t handle = 0;
    seen = {};
    if ( openStore( NVS_READONLY, handle ) == ESP_OK ) {
        if ( !loadBlob( handle, s_seenKey, &seen, sizeof( seen ) ) ) {
            seen = {};
        }
        closeStore( handle );
    }
}

void WeatherStore::save( const Tray::Seen &seen )
{
    saveBlob( s_seenKey, &seen, sizeof( seen ) );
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
    esp_err_t err = ExtraStore::erase( ExtraStore::InternetData );
    if ( err == ESP_OK ) {
        err = ExtraStore::erase( ExtraStore::RadioLists );
    }
    if ( err != ESP_OK ) {
        ESP_LOGE( TAG, "Erase failed: %s", esp_err_to_name( err ) );
    }
}
