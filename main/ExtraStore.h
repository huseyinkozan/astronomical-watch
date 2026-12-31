#pragma once

#include "esp_err.h"
#include "nvs.h"

// Saved data outside the settings' NVS partition, which is small (24 KB) and cannot grow: an update through the portal does
// not change the partition table. These parts of the free flash are partitions only the program knows (partitions.csv names
// their places).
class ExtraStore
{
public:
    enum Partition
    {
        InternetData = 0,  // can be asked for again (WeatherStore)
        Logs = 1,          // the event log, crashes, Raise's windows
        RadioLists = 2     // can be asked for again (WeatherStore)
    };

    // Open only while it is used, so that NVS keeps no table of it in the internal heap; another task waits meanwhile.
    // After ESP_OK call close(). Reading fails until the first save: the namespace is not there yet.
    static esp_err_t open( Partition partition, const char *name, nvs_open_mode_t mode, nvs_handle_t &handle );
    static void close( Partition partition, nvs_handle_t handle );
    static esp_err_t erase( Partition partition );
};
