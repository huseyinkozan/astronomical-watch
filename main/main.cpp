#include <cstdio>
#include <cstring>
#include <cmath>
#include <ctime>
#include <cinttypes>
#include <sys/time.h>

#include "AlwaysOn.h"
#include "Astronomy.h"
#include "Hijri.h"
#include "HolyDays.h"
#include "Planets.h"
#include "Sky.h"
#include "Axp2101.h"
#include "BatteryLimit.h"
#include "BatteryLog.h"
#include "ClockPages.h"
#include "CornerView.h"
#include "Corners.h"
#include "CycleLog.h"
#include "CycleStore.h"
#include "Cycle.h"
#if CONFIG_WATCH_DEV_LOGGING
#include "ComputeTimes.h"
#endif
#include "Dates.h"
#include "CrashNote.h"
#include "EventLog.h"
#include "esp_core_dump.h"
#include "esp_ota_ops.h"
#include "DeepSleep.h"
#include "Display.h"
#include "FaceStore.h"
#include "FaceTable.h"
#include "MeteorShowers.h"
#include "Motion.h"
#include "Panel.h"
#include "Peripherals.h"
#include "RaiseWake.h"
#if CONFIG_WATCH_SETUP_PORTAL
#include "EiBi.h"
#include "FMbassy.h"
#include "Internet.h"
#include "Portal.h"
#include "SyncRules.h"
#include "WeatherStore.h"
#include "WifiNetworks.h"
#endif
#include "Rtc.h"
#include "Settings.h"
#include "nvs.h"
#include "Sound.h"
#include "SystemLoad.h"
#include "Fonts.h"
#include "DayCounters.h"
#include "AlarmStore.h"
#include "Ringer.h"
#include "Language.h"
#include "WorldClock.h"
#include "Zones.h"

#include "bsp/esp32_s3_touch_amoled_2_06.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "main";

static const gpio_num_t s_powerKeyGpio = GPIO_NUM_10;
// The BOOT key: low while pressed (pull-up R8), read in active mode only, never a wake source. A
// press held this long counts (the PWR key's 20 ms polls, twice); this long is a long press.
static const gpio_num_t s_bootKeyGpio = GPIO_NUM_0;
static const uint32_t s_bootPressMs = 40;
static const uint32_t s_bootLongMs = 1000;
// PWR held this long shows the power-off window, then powers the watch off: the sound and the
// log must end before the AXP2101 cuts the power at 6 s.
static const int s_powerHoldShowMs = 1000;
static const int s_powerHoldOffMs = 4500;
// The press that woke the watch: it began before the ESP32 started (an estimate), and a somewhat
// long one must not show the window.
static const int s_wakePressLeadMs = 800;
static const int s_wakePressShowMs = 2000;

static Axp2101 s_pmu;
static DeepSleep s_deepSleep;
static Peripherals s_peripherals;
static Rtc s_rtc;
static Display s_display;
static bool s_displayOn = false;
// For the event log of the active session.
static uint8_t s_touchModeStart = 0xFF;
static bool s_touchRecovered = false;
// For the event log: this session switched the PWR key's internal pull-up on (powerKeyMissed).
static bool s_powerKeyPullUpSwitched = false;
static bool s_portalUsed = false;
static AlwaysOn s_alwaysOn;
static BatteryLog s_batteryLog;
static Motion s_motion;
static RaiseWake s_raise;
#if CONFIG_WATCH_WOM_WAKE_TEST
static const gpio_num_t s_imuIntGpio = GPIO_NUM_21;  // QMI8658 INT1
#endif
static Settings s_settings;
static WorldClock s_worldClock;
static DayCounters s_dayCounters;
// The tools page's emergency card, read at each start of active mode (the portal shows it).
static EmergencyCard s_card;
// The cycle page's log (CyclePages), loaded at each active start.
static CycleLog s_cycleLog;
// The alarms' definitions (NVS); s_alarmsChanged: their due times must be computed again.
static AlarmStore::List s_alarms;
static bool s_alarmsChanged = false;
// The ringing alarm (which: 0-3 an alarm, 4 the countdown).
static const int s_countdownAlarm = 4;
static Ringer s_ringer;
static bool s_ringing = false;
static int s_ringWhich = -1;
static int64_t s_ringStartUs = 0;
// The RTC's Unix time at the last display update in active mode; 0 while the clock is not set.
static int64_t s_rtcNow = 0;
static bool s_pmuReady = false;
#if CONFIG_WATCH_DEV_LOGGING
// "R <seconds>": a test alarm in RAM, due that many seconds from now.
static int64_t s_testDue = 0;
#endif
// Alarm pending (docs/superpowers/specs/2026-11-19-alarms-design.md): the due times of the
// alarms (0-3) and the countdown (4), computed in active mode and kept through deep sleep, where
// neither the definitions nor the astronomy are read.
static const int s_dueCount = Alarms::MaxAlarms + 1;
struct AlarmPlan
{
    int64_t due[s_dueCount];
    uint32_t key;        // of the place and the definitions they were computed from
    int64_t computedAt;  // RTC Unix time
    bool anyOn;
};
RTC_DATA_ATTR static AlarmPlan s_plan;
// The due times already rung or skipped, kept through a reset or a crash (RTC_NOINIT; checked
// after a power-on), so that an alarm due in that minute rings once and is not lost.
RTC_NOINIT_ATTR static int64_t s_handled[s_dueCount];
RTC_NOINIT_ATTR static uint32_t s_handledCheck;
static void storeHandled( int which, int64_t due );
// What a timer wake is for when the always-on face is not running.
enum WakePurpose : uint8_t
{
    WakeAlwaysOn,
    WakePanelOff,  // the first wake of the pending sleep: the panel to deep standby
    WakeAlarm      // the pending sleep: an alarm, or the hourly battery check
};
RTC_DATA_ATTR static uint8_t s_wakePurpose;
// Raise to wake (RaiseWake). The dark mode (Settings::AlwaysOnFace off, RaiseWake on) is always-on
// with the face kept off the screen until a look. Times are the system time (systemUs).
RTC_DATA_ATTR static bool s_darkMode;
RTC_DATA_ATTR static bool s_screenOn;       // the panel is on: the face, or active mode's last image
RTC_DATA_ATTR static int64_t s_lookEndUs;   // the face is shown for a look until then, 0: no look
RTC_DATA_ATTR static int64_t s_nextTickUs;  // the face's next minute, or the dark mode's next check
RTC_DATA_ATTR static int s_lookSeconds;     // Settings::DisplayTimeout and Settings::Brightness,
RTC_DATA_ATTR static int s_lookBrightness;  // copied when active mode ends
// The stopwatch or the countdown runs (the hourglass icon), from the clock page each second.
static bool s_timerRunning = false;
#if CONFIG_WATCH_SETUP_PORTAL
static Portal s_portal;
static Internet s_internet;
// The internet updates (SyncRules): copied from the settings when active mode starts and when they
// change, so that the minute wakes read NVS only when an update is due.
RTC_DATA_ATTR static SyncRules::State s_sync;
RTC_DATA_ATTR static bool s_syncKeyPressed;   // PWR pressed during one: the next wake is a PWR wake
static bool s_networkKnown = false;
static bool s_syncByHand = false;
// The last forecast (Weather): the faces and the weather page read it where it is, the always-on face over
// the deep sleep; from NVS after a power-on.
RTC_DATA_ATTR static Weather s_weather;
RTC_DATA_ATTR static Tonight::Data s_tonight;  // likewise
RTC_DATA_ATTR static Sea s_sea;                // likewise, also that there is none
// Likewise, the space station's passes; in the fast RTC memory, which deep sleep keeps as well (a part of the heap): the slow
// one is almost full.
RTC_FAST_ATTR static Passes::Station s_stations[Passes::StationCount];
RTC_FAST_ATTR static Air s_air;
RTC_FAST_ATTR static TideLevels s_tide;
RTC_FAST_ATTR static SyncRules::Channels s_channels;
RTC_FAST_ATTR static SpaceWeather::Sun s_sun;
RTC_FAST_ATTR static SpaceWeather::Magnetic s_magnetic;
RTC_FAST_ATTR static Quakes s_quakes;
RTC_FAST_ATTR static Asteroids s_asteroids;
RTC_FAST_ATTR static Launches s_launches;
RTC_FAST_ATTR static Comet s_comet;
RTC_FAST_ATTR static Tray::Seen s_seen;       // changed by the display's task
RTC_FAST_ATTR static Tray::Seen s_savedSeen;
static FmList *s_fm = nullptr;    // in the PSRAM, from NVS when a page may show it
static ShortList *s_short = nullptr;  // likewise
static const Radar *s_flashesFor = nullptr;  // the pictures whose lightning is still asked for
static Radar *s_radar = nullptr;  // the pictures shown, in the PSRAM; the fixed scene's too
#if CONFIG_WATCH_DEV_LOGGING
static Weather s_sceneWeather;
static Sea s_sceneSea;
static Air s_sceneAir;
static TideLevels s_sceneTide;
static Passes::Station s_sceneStations[Passes::StationCount];
static Tonight::Data s_sceneTonight;
static SpaceWeather::Sun s_sceneSun;
static SpaceWeather::Magnetic s_sceneMagnetic;
static Quakes s_sceneQuakes;
static Asteroids s_sceneAsteroids;
static Launches s_sceneLaunches;
static FmList s_sceneFm;
static ShortList *s_sceneShort = nullptr;
static void makeSceneWeather();
static void showWeather();
static void replaceRadar( Radar *radar, const char *note );
static uint8_t s_forcedSigns = 0;
static const uint8_t s_forcedComet = 0x20;  // with them: a made-up bright comet, as there is seldom a real one
static Comet s_sceneComet;
#endif
static bool s_portalWanted = false;  // the portal's row tapped while an update ran: it starts after it
// Not below this without USB power: the radio takes more current than anything else but the speaker.
static const int s_syncMinPercent = 20;
#endif

// A restart from active mode (a new language, an update, the factory reset): the display stops
// first, as at the end of active mode, so that the accelerometer is powered down and no tool
// sound plays on (both live outside the ESP32 and survive its restart).
[[noreturn]] static void restartWatch()
{
    if ( s_displayOn ) {
        s_display.stop();
    }
    esp_restart();
}

// The own time zone for the always-on face (the UTC offset and its next clock changes), copied
// when active mode ends: the minute wakes do not read NVS.
RTC_DATA_ATTR static Zone s_alwaysOnZone;
// The development mode setting, copied when active mode ends (minute wakes read no NVS).
RTC_DATA_ATTR static bool s_alwaysOnDevMode;
// The Hijri calendar's next religious day and what it was searched for: the local day, the
// location, the UTC offset and the Hijri method (main.cpp searches again when one changes).
RTC_DATA_ATTR static int s_holyKey[6];
RTC_DATA_ATTR static HolyDays::Next s_holyNext;
// Development mode writes an always-on summary to the event log this often.
static const int s_statusEveryMinutes = 30;
// The AXP2101 powers off below this VSYS by itself (REG24): under BatteryLimit's 3.45 V, with room
// for the dip of a small cell under the Wi-Fi's and an alarm's current.
static const int s_pmuPowerOffMillivolts = 3000;
// A touch reported as pressed without a break for this long ends active mode (runActiveMode).
static const uint32_t s_touchStuckMs = 60000;

// Runs from power-on through deep sleep (never set: the clock is the PCF85063's).
static int64_t systemUs()
{
    timeval now = {};
    gettimeofday( &now, nullptr );
    return static_cast<int64_t>( now.tv_sec ) * 1000000 + now.tv_usec;
}

// The raise counts of an event log entry about always-on.
static void addRaiseCounts( EventLog::Entry &entry )
{
    entry.raiseWakes = static_cast<uint16_t>( s_raise.wakes() );
    entry.raiseLooks = static_cast<uint16_t>( s_raise.looks() );
}

static void logPowerKeyIrq()
{
    bool shortPress = false;
    bool longPress = false;
    bool pressStart = false;
    if ( s_pmu.clearPowerKeyIrq( shortPress, longPress, pressStart ) == ESP_OK ) {
        ESP_LOGI( TAG, "PWR key IRQ: short %d, long %d, press start %d", shortPress, longPress, pressStart );
    } else {
        ESP_LOGE( TAG, "PWR key IRQ read failed" );
    }
}

// The face slots' events, day counters and cities; built again with the sky day and when the
// portal changes the counters or the cities.
static FaceTable s_faceTable;
static bool s_faceTableStale = true;
// The face pages (FaceStore), loaded when active mode starts and changed by the portal.
static FaceConfig::Pages s_facePages;
// What the always-on face shows (filled by fillLook; too large for the main task's stack).
static AlwaysOn::Look s_look;
static void fillLook( int page );

// Set by the host commands "P" and "N": the same as a tap on the setup page's rows.
[[maybe_unused]] static int s_hostRequests = 0;
// Set by the host command "O": active mode ends.
[[maybe_unused]] static bool s_hostEndActive = false;
// Set by the host command "Q": active mode ends as with the always-on face disabled.
[[maybe_unused]] static bool s_hostNoFace = false;
// Set by the host command "s <seconds>": active mode ends into the No-Motion sleep validator.
[[maybe_unused]] static int s_hostNomoSleepS = 0;
// Set by the host command "Y": the next active mode starts without the display, as when it fails.
RTC_DATA_ATTR [[maybe_unused]] static bool s_hostSkipDisplay = false;
// Set by the host command "H": the next PWR wake counts as a phantom (phantomPowerKey).
RTC_DATA_ATTR [[maybe_unused]] static bool s_hostPhantomKey = false;
// Set by the host command "I <0|1>": the red night mode on whatever the Sun (1), or as set (0).
[[maybe_unused]] static bool s_hostNightRed = false;
static char s_hostLine[32];
// "a 1": active mode prints the accelerometer's newest sample every 20 ms (the guided test
// "raise", for the raise-to-wake design); "a 0" stops it.
[[maybe_unused]] static bool s_accelLog = false;
// The scene of the published screenshots, so that they stay the same and do not show the
// watch's location: Istanbul on 2026-06-21 at 19:19 local time (UTC+3), the local Hijri method.
// The settings are not changed, so that nothing of it reaches NVS.
[[maybe_unused]] static bool s_scene = false;
// Development: the faces drawn as without a valid time ("Z"), for screenshots of "--:--".
[[maybe_unused]] static bool s_noTime = false;
[[maybe_unused]] static int s_sceneInputs[5] = { 41008200, 28978400, 180, 0, 17 };
[[maybe_unused]] static Rtc::DateTime s_sceneTime = { 2026, 6, 21, 16, 19, 0 };
[[maybe_unused]] static int s_sceneMinute = 19 * 60 + 19;  // of the local day
static int s_hostLineLength = 0;

static void printLine( const char *line, void * )
{
    fputs( line, stdout );
}

// Development commands from the host: the guided test sends the UTC time as
// "T YYYY-MM-DD HH:MM:SS", timed so that the RTC's next second matches the host's;
// tools/screenshot.py sends "S <page>" for a screenshot of that page (Display::capture; "S <page> keep" as
// shown, for a part's other views) and "A <page>" for one of
// the always-on face of that face page (at 19:19); "P" switches the setup
// portal on or off and "N" makes a new portal password (so that a published screenshot does not
// show the one in use). "D" shows a fixed scene until the next reset (s_sceneInputs), "d <minute>
// <second> <latitude>" moves it to that local minute of its day and latitude; "F <page>"
// shows that face page without changing the setting, "G <page> <slot> <item>" puts an item into
// a slot of it, "H <page> <number> <value>" sets one of its numbers (FaceConfig::encode's order), "J <page> <template>"
// sets its template, "C <corner> <item> <parameter>" a corner gauge (none saved); "O" ends active mode as a
// PWR press does; "U <0|1>" sets the PWR key's internal pull-up; "K" shows the brightness
// control; "v <x> <y> <x> <y> <ms> <ms>" drags a finger from the first point to the second in the first time and
// holds it there for the second; "X <hex> <gap>" sets the panel's MADCTL and column gap (guided test "mirror"); "V <altitude>
// <azimuth> <sun altitude>" puts the galactic centre and the Sun there for the face; "Z" draws the
// faces as without a valid time ("--:--"), again "Z" with it. Only
// "E" (the event log, read by tools/read_events.py) and "r" (the last Raise windows, RaiseWake::printWindows)
// also work without CONFIG_WATCH_DEV_LOGGING.
#if CONFIG_WATCH_DEV_LOGGING
static void printMemory()
{
    const bool good = heap_caps_check_integrity( MALLOC_CAP_INTERNAL, true );
    const TaskHandle_t lvgl = xTaskGetHandle( "taskLVGL" );
    printf( "MEMORY internal %u least %u largest %u psram %u stack %u lvgl %u heap %s\n",
            static_cast<unsigned>( heap_caps_get_free_size( MALLOC_CAP_INTERNAL ) ),
            static_cast<unsigned>( heap_caps_get_minimum_free_size( MALLOC_CAP_INTERNAL ) ),
            static_cast<unsigned>( heap_caps_get_largest_free_block( MALLOC_CAP_INTERNAL ) ),
            static_cast<unsigned>( heap_caps_get_free_size( MALLOC_CAP_SPIRAM ) ),
            static_cast<unsigned>( uxTaskGetStackHighWaterMark( nullptr ) ),
            static_cast<unsigned>( lvgl != nullptr ? uxTaskGetStackHighWaterMark( lvgl ) : 0 ), good ? "good" : "BROKEN" );
}

// The scene's cycle (the published pictures, never the owner's): six cycles of 26 to 31 days,
// the current one started 11 days before the scene's day, intercourse on its days 10 and 11; in
// RAM only (a tap that saves on the page would write it, so the scene is for pictures).
static void sceneCycleLog()
{
    static const int s_lengths[6] = { 26, 29, 27, 28, 31, 26 };
    static const uint8_t s_flows[5] = { 2, 3, 3, 2, 1 };
    const int today = Dates::dayNumber( 2026, 6, 21 );
    s_cycleLog.clear();
    s_cycleLog.advance( today );
    s_cycleLog.pinAsked = 1;
    int start = today - 11;
    for ( int i = 5; i >= 0; --i ) {
        start -= s_lengths[i];
    }
    for ( int i = 0; i <= 6; ++i ) {
        for ( int d = 0; d < 5; ++d ) {
            s_cycleLog.set( start + d, s_flows[d] );
        }
        start += i < 6 ? s_lengths[i] : 0;
    }
    s_cycleLog.set( today - 2, CycleLog::Intercourse );
    s_cycleLog.set( today - 1, CycleLog::Intercourse );
    s_display.cycleChanged();
}
#endif

// Returns true when a command arrived: like a touch, it restarts the display timeout, so that
// the watch stays in active mode while tools/screenshot.py works.
static bool pollHostCommands()
{
    bool received = false;
    char c = 0;
    while ( usb_serial_jtag_read_bytes( &c, 1, 0 ) == 1 ) {
        if ( c == '\r' ) {
            continue;
        }
        if ( c != '\n' ) {
            if ( s_hostLineLength < static_cast<int>( sizeof( s_hostLine ) ) - 1 ) {
                s_hostLine[s_hostLineLength++] = c;
            }
            continue;
        }
        s_hostLine[s_hostLineLength] = '\0';
        s_hostLineLength = 0;
        received = true;
        // "M": the saved face pages as FaceConfig::encode writes them (for FaceConfig::defaults).
        if ( s_hostLine[0] == 'M' && s_hostLine[1] == '\0' ) {
            // From the heap: too large for the stack, and needed here only.
            FaceConfig::Pages *saved = static_cast<FaceConfig::Pages *>( malloc( sizeof( FaceConfig::Pages ) ) );
            char *encoded = static_cast<char *>( malloc( FaceConfig::EncodedSize ) );
            if ( saved != nullptr && encoded != nullptr ) {
                FaceStore::load( *saved );
                if ( FaceConfig::encode( *saved, encoded, FaceConfig::EncodedSize ) > 0 ) {
                    printf( "FACES %s\n", encoded );
                }
            }
            free( encoded );
            free( saved );
            continue;
        }
        // Each print takes seconds on the UART console: a pause after it lets the idle task feed
        // the task watchdog, which reset the watch when two requests came in a row.
        if ( s_hostLine[0] == 'E' && s_hostLine[1] == '\0' ) {
            // First, as the reader stops at the events' end.
#if CONFIG_WATCH_SETUP_PORTAL
            WeatherStore::writeLog( s_settings.value( Settings::UtcOffset ), printLine, nullptr );
#endif
            CrashNote::write( s_settings.value( Settings::UtcOffset ), printLine, nullptr );
            EventLog::print( s_settings.value( Settings::UtcOffset ) );
            vTaskDelay( 1 );
            continue;
        }
        if ( strcmp( s_hostLine, "E clear" ) == 0 ) {
            CrashNote::clear();
            continue;
        }
        if ( s_hostLine[0] == 'r' && s_hostLine[1] == '\0' ) {
            RaiseWake::printWindows();
            vTaskDelay( 1 );
            continue;
        }
#if CONFIG_WATCH_DEV_LOGGING
        // "c": how long each computation takes.
        if ( strcmp( s_hostLine, "c" ) == 0 ) {
            ComputeTimes::print();
            continue;
        }
        // "h": the free memory and the heap's state (tools/soak_test.py).
        if ( strcmp( s_hostLine, "h" ) == 0 ) {
            printMemory();
            continue;
        }
        int swipePage = 0;
        int testSeconds = 0;
        if ( sscanf( s_hostLine, "R %d", &testSeconds ) == 1 ) {
            s_testDue = s_rtcNow != 0 ? s_rtcNow + testSeconds : 0;
            ESP_LOGI( TAG, "Test alarm in %d s", testSeconds );
            continue;
        }
        if ( sscanf( s_hostLine, "W %d", &swipePage ) == 1 ) {
            s_display.swipeTo( swipePage );
            continue;
        }
        // "n <mode>": the launcher rows' trial (Display::setLauncherMode); every capital is taken.
        int launcherMode = 0;
        if ( sscanf( s_hostLine, "n %d", &launcherMode ) == 1 ) {
            s_display.setLauncherMode( launcherMode );
            continue;
        }
        int language = 0;
        if ( sscanf( s_hostLine, "L %d", &language ) == 1 ) {
            // As the settings row does: save, then restart in the new language.
            s_settings.setValue( Settings::Language, language );
            s_settings.save();
            restartWatch();
        }
        int settingItem = 0;
        int settingValue = 0;
        if ( sscanf( s_hostLine, "Y %d %d", &settingItem, &settingValue ) == 2 && settingItem >= 0 &&
             settingItem < Settings::ItemCount ) {
            // A setting by its number (Settings::Item), as the portal would set it; saved at once,
            // as a settings row's tap (USB can keep active mode from ever ending).
            const int before = s_settings.value( static_cast<Settings::Item>( settingItem ) );
            const bool set = s_settings.setValue( static_cast<Settings::Item>( settingItem ), settingValue );
            s_settings.save();
            ESP_LOGI( TAG, "Setting %d = %d: %s, was %d", settingItem, settingValue, set ? "set" : "refused", before );
            s_display.refreshSettings();
            continue;
        }
        if ( s_hostLine[0] == 'B' && s_hostLine[1] == ' ' ) {
            ESP_LOGI( TAG, "Button %s: %s", s_hostLine + 2,
                      s_display.pressClockButton( s_hostLine + 2 ) ? "pressed" : "unknown" );
            continue;
        }
        int page = 0;
        if ( sscanf( s_hostLine, "S %d", &page ) == 1 ) {
            s_display.capture( page, strstr( s_hostLine, " keep" ) != nullptr, strstr( s_hostLine, " show" ) == nullptr );
            continue;
        }
        if ( s_hostLine[0] == 'P' && s_hostLine[1] == '\0' ) {
            s_hostRequests |= Display::TogglePortal;
            continue;
        }
        int style = 0;
        if ( sscanf( s_hostLine, "A %d", &style ) == 1 ) {
            fillLook( style );
            AlwaysOn::capture( s_look, style, !s_noTime, s_sceneMinute, strstr( s_hostLine, " show" ) == nullptr );
            continue;
        }
        if ( sscanf( s_hostLine, "F %d", &style ) == 1 ) {
            s_display.showFaceStyle( style );
            continue;
        }
        int drag[6] = {};
        if ( sscanf( s_hostLine, "v %d %d %d %d %d %d", &drag[0], &drag[1], &drag[2], &drag[3], &drag[4], &drag[5] ) == 6 ) {
            s_display.simulateDrag( drag[0], drag[1], drag[2], drag[3], drag[4], drag[5] );
            continue;
        }
        int sceneSecond = 0;
        int sceneLatitude = 0;
        if ( sscanf( s_hostLine, "d %d %d %d", &s_sceneMinute, &sceneSecond, &sceneLatitude ) == 3 ) {
            // The local day starts at 21:00 UTC.
            s_sceneTime = Rtc::addMinutes( { 2026, 6, 20, 21, 0, 0 }, s_sceneMinute );
            s_sceneTime.second = static_cast<uint8_t>( sceneSecond );
            s_sceneInputs[0] = sceneLatitude * 1000000;
            continue;
        }
        float galacticAltitude = 0;
        float galacticAzimuth = 0;
        float sunAltitude = 0;
        if ( sscanf( s_hostLine, "V %f %f %f", &galacticAltitude, &galacticAzimuth, &sunAltitude ) == 3 ) {
            s_display.overrideSky( galacticAltitude, galacticAzimuth, sunAltitude );
            AlwaysOn::overrideSky( galacticAltitude, galacticAzimuth, sunAltitude );
            continue;
        }
        unsigned addressMode = 0;
        int gap = 0;
        if ( sscanf( s_hostLine, "X %x %d", &addressMode, &gap ) == 2 ) {
            s_display.testAddressMode( static_cast<int>( addressMode ), gap );
            continue;
        }
        int pullUp = 0;
        if ( sscanf( s_hostLine, "U %d", &pullUp ) == 1 ) {
            // Settings::PowerKeyPullUp by hand, e.g. after a press taken as missed by mistake.
            s_settings.setValue( Settings::PowerKeyPullUp, pullUp != 0 ? 1 : 0 );
            s_settings.save();
            s_deepSleep.setPowerKeyPullUp( pullUp != 0 );
            ESP_LOGI( TAG, "PWR internal pull-up %s", pullUp != 0 ? "on" : "off" );
            continue;
        }
        if ( s_hostLine[0] == 'K' && s_hostLine[1] == '\0' ) {
            s_display.showLevels();
            continue;
        }
        int slot = 0;
        int item = 0;
        int number = 0;
        if ( sscanf( s_hostLine, "H %d %d %d", &style, &number, &item ) == 3 ) {
            if ( style >= 0 && style < s_facePages.count && number >= 0 && number < FaceConfig::NumbersPerPage && item >= 0 && item < 256 ) {
                reinterpret_cast<uint8_t *>( &s_facePages.pages[style] )[number] = static_cast<uint8_t>( item );
                FaceConfig::clamp( s_facePages );
                s_display.setPages( s_facePages );
            }
            s_display.showFaceStyle( style );
            continue;
        }
        if ( sscanf( s_hostLine, "J %d %d", &style, &item ) == 2 ) {
            if ( style >= 0 && style < s_facePages.count && item >= 0 && item < FaceConfig::TemplateCount ) {
                FaceConfig::Page &page = s_facePages.pages[style];
                page.layout = static_cast<uint8_t>( item );
                const uint8_t sky = FaceConfig::MilkyWayFlag | FaceConfig::PlanetsFlag;
                page.flags = static_cast<uint8_t>( ( item == FaceConfig::FullArcs || item == FaceConfig::HalfArcs ) ? page.flags | sky : page.flags & ~sky );
                s_display.setPages( s_facePages );
            }
            s_display.showFaceStyle( style );
            continue;
        }
        int gaugeParameter = 0;
        if ( sscanf( s_hostLine, "C %d %d %d", &slot, &item, &gaugeParameter ) == 3 ) {
            if ( slot >= 0 && slot < 4 && item >= 0 && item < FaceConfig::GaugeItemCount ) {
                s_facePages.gauges[slot] = static_cast<uint8_t>( item );
                s_facePages.gaugeParameters[slot] = static_cast<uint8_t>( gaugeParameter );
            }
            continue;
        }
        if ( sscanf( s_hostLine, "G %d %d %d", &style, &slot, &item ) == 3 ) {
            // The always-on face ("A") draws from these pages.
            if ( style >= 0 && style < s_facePages.count && slot >= 0 && slot < FaceConfig::SlotCount && item >= 0 &&
                 item < 256 ) {
                s_facePages.pages[style].items[slot] = static_cast<uint8_t>( item );
                s_faceTableStale = true;
            }
            s_display.setFaceSlot( style, slot, item );
            continue;
        }
        // "u": an internet update now, as the setup part's row.
        if ( s_hostLine[0] == 'u' && s_hostLine[1] == '\0' ) {
            s_hostRequests |= Display::UpdateNow;
            continue;
        }
        if ( s_hostLine[0] == 'N' && s_hostLine[1] == '\0' ) {
            s_hostRequests |= Display::NewPassword;
            continue;
        }
        if ( s_hostLine[0] == 'Y' && s_hostLine[1] == '\0' ) {
            s_hostSkipDisplay = true;
            ESP_LOGI( TAG, "The next active mode starts without the display" );
            continue;
        }
        if ( s_hostLine[0] == 'W' && s_hostLine[1] == '\0' ) {
            // Starves the idle task: the task watchdog must reset the watch with a core dump.
            ESP_LOGW( TAG, "Busy without a break: the task watchdog should reset the watch" );
            const int64_t until = esp_timer_get_time() + 10 * 1000000;
            while ( esp_timer_get_time() < until ) {
            }
            ESP_LOGE( TAG, "Still running after 10 s: the task watchdog did not reset" );
            continue;
        }
        int nightRed = 0;
        if ( sscanf( s_hostLine, "I %d", &nightRed ) == 1 ) {
            s_hostNightRed = nightRed != 0;
            ESP_LOGI( TAG, "Night mode %s", s_hostNightRed ? "forced on" : "as set" );
            continue;
        }
#if CONFIG_WATCH_SETUP_PORTAL
        int signs = 0;
        if ( sscanf( s_hostLine, "y %d", &signs ) == 1 ) {
            // Bits of Tray::Sign; 0: those that there are.
            s_forcedSigns = static_cast<uint8_t>( signs );
            showWeather();
            ESP_LOGI( TAG, "Tray signs forced: 0x%02x", signs );
            continue;
        }
#endif
        if ( s_hostLine[0] == 'H' && s_hostLine[1] == '\0' ) {
            s_hostPhantomKey = true;
            ESP_LOGI( TAG, "The next PWR wake counts as a phantom" );
            continue;
        }
#if CONFIG_WATCH_WOM_WAKE_TEST
        // "m <0|1> <mg> <s>": the WoM trace, the CTRL9 handshake on INT1 (0) or STATUSINT (1).
        int traceStatus = 0;
        int traceMg = 0;
        int traceSeconds = 0;
        if ( sscanf( s_hostLine, "m %d %d %d", &traceStatus, &traceMg, &traceSeconds ) == 3 ) {
            gpio_config_t config = {};
            config.pin_bit_mask = 1ULL << s_imuIntGpio;
            config.mode = GPIO_MODE_INPUT;
            gpio_config( &config );
            s_motion.init( bsp_i2c_get_handle() );
            s_motion.traceWakeOnMotion( static_cast<uint8_t>( traceMg ), traceStatus != 0, s_imuIntGpio, traceSeconds );
            continue;
        }

#endif
        // "q <ctrl2 hex> <threshold byte hex> <window> <s>": the No-Motion engine's trace.
        unsigned nomoCtrl2 = 0;
        unsigned nomoThreshold = 0;
        int nomoWindow = 0;
        int nomoSeconds = 0;
        if ( sscanf( s_hostLine, "q %x %x %d %d", &nomoCtrl2, &nomoThreshold, &nomoWindow, &nomoSeconds ) == 4 ) {
            gpio_config_t config = {};
            config.pin_bit_mask = 1ULL << RaiseWake::IntGpio;
            config.mode = GPIO_MODE_INPUT;
            gpio_config( &config );
            s_motion.init( bsp_i2c_get_handle() );
            s_motion.traceNoMotion( static_cast<uint8_t>( nomoCtrl2 ), static_cast<uint8_t>( nomoThreshold ),
                                    static_cast<uint8_t>( nomoWindow ), RaiseWake::IntGpio, nomoSeconds );
            continue;
        }
        // "s <s>": the No-Motion sleep validator (nomoSleepStart) for that long.
        int nomoSleepS = 0;
        if ( sscanf( s_hostLine, "s %d", &nomoSleepS ) == 1 && nomoSleepS > 0 ) {
            s_hostNomoSleepS = nomoSleepS;
            s_hostEndActive = true;
            continue;
        }
        int accelLog = 0;
        if ( sscanf( s_hostLine, "a %d", &accelLog ) == 1 ) {
            s_accelLog = accelLog != 0;
            s_motion.init( bsp_i2c_get_handle() );
            const esp_err_t err = s_motion.setStreaming( s_accelLog );
            ESP_LOGI( TAG, "Accelerometer log %s: %s", s_accelLog ? "on" : "off", esp_err_to_name( err ) );
            continue;
        }
        // "x <permille> <alarm>": the power-off window (1000: its last picture, -1: away).
        int powerOffPermille = 0;
        int powerOffAlarm = 0;
        if ( sscanf( s_hostLine, "x %d %d", &powerOffPermille, &powerOffAlarm ) == 2 ) {
            if ( powerOffPermille < 0 ) {
                s_display.hidePowerOff();
            } else if ( powerOffPermille >= 1000 ) {
                s_display.showPoweredOff();
            } else {
                s_display.showPowerOff( powerOffPermille, powerOffAlarm != 0 );
            }
            continue;
        }
        if ( s_hostLine[0] == 'Q' && s_hostLine[1] == '\0' ) {
            s_hostNoFace = true;
            s_hostEndActive = true;
            continue;
        }
        // "K <alarm> <Alarms::encode text>": defines an alarm as the portal does (saved).
        int alarmIndex = 0;
        char alarmText[24] = {};
        if ( sscanf( s_hostLine, "K %d %23s", &alarmIndex, alarmText ) == 2 && alarmIndex >= 0 &&
             alarmIndex < Alarms::MaxAlarms ) {
            Alarms::Definition alarm = {};
            if ( Alarms::decode( alarmText, alarm ) ) {
                s_alarms.alarms[alarmIndex] = alarm;
                if ( s_alarms.count <= alarmIndex ) {
                    s_alarms.count = alarmIndex + 1;
                }
                AlarmStore::save( s_alarms );
                s_alarmsChanged = true;
                storeHandled( alarmIndex, s_rtcNow );
            }
            ESP_LOGI( TAG, "Alarm %d: %s", alarmIndex, alarmText );
            continue;
        }
        if ( s_hostLine[0] == 'O' && s_hostLine[1] == '\0' ) {
            // As a PWR press: active mode ends (a measurement of the minute wakes on USB).
            s_hostEndActive = true;
            continue;
        }
        if ( s_hostLine[0] == 'Z' && s_hostLine[1] == '\0' ) {
            s_noTime = !s_noTime;
            continue;
        }
        if ( s_hostLine[0] == 'D' && s_hostLine[1] == '\0' ) {
            // Held for all of it: a setter that misses the busy display's lock (100 ms) does nothing,
            // and a picture then showed the owner's own emergency card.
            if ( !bsp_display_lock( 5000 ) ) {
                ESP_LOGE( TAG, "Display busy: no fixed scene" );
                continue;
            }
            s_scene = true;
            CycleStore::holdSaves();
            sceneCycleLog();
            // The published pictures show the default face pages and corner gauges, in RAM only
            // (FaceStore keeps the owner's; only the portal saves them).
            FaceConfig::defaults( s_facePages );
            s_display.setPages( s_facePages );
#if CONFIG_WATCH_SETUP_PORTAL
            makeSceneWeather();
            showWeather();
#endif
            // A sample emergency card, never the owner's (RAM only: s_card stays as loaded).
            EmergencyCard sceneCard = {};
            const bool turkish = Language::current() == 1;
            sceneCard.set( EmergencyCard::Name, turkish ? "Ayşe Yılmaz" : "Jane Doe" );
            sceneCard.set( EmergencyCard::BloodType, "A Rh+" );
            sceneCard.set( EmergencyCard::Allergies, turkish ? "Penisilin" : "Penicillin" );
            sceneCard.set( EmergencyCard::Medication, turkish ? "Yok" : "None" );
            sceneCard.set( EmergencyCard::ContactName, turkish ? "Mehmet Yılmaz" : "John Doe" );
            sceneCard.set( EmergencyCard::ContactPhone, "+90 555 000 00 00" );
            s_display.setCard( sceneCard );
            s_faceTableStale = true;
            s_display.setScene( true );
            // Never the real place in a published picture.
            char sceneDate[24];
            snprintf( sceneDate, sizeof( sceneDate ), "21 %s 2026", Language::shortMonth( 6 ) );
            const char *const sceneSetup[Display::SetupInfoRows] = {
                "Istanbul", "41.01N 28.98E", "Istanbul", "UTC+3", Language::text( Language::None ),
                Language::text( Language::Crescent ), sceneDate };
            s_display.showSetupInfo( sceneSetup );
            bsp_display_unlock();
            // tools/screenshot.py waits for this line: without the scene the pictures would show
            // the real time and location.
            ESP_LOGI( TAG, "Fixed scene on" );
            continue;
        }
        int year = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        int minute = 0;
        int second = 0;
        if ( sscanf( s_hostLine, "T %d-%d-%d %d:%d:%d", &year, &month, &day, &hour, &minute, &second ) != 6 ) {
            continue;
        }
        Rtc::DateTime time = {};
        time.year = static_cast<uint16_t>( year );
        time.month = static_cast<uint8_t>( month );
        time.day = static_cast<uint8_t>( day );
        time.hour = static_cast<uint8_t>( hour );
        time.minute = static_cast<uint8_t>( minute );
        time.second = static_cast<uint8_t>( second );
        const esp_err_t err = s_rtc.set( time );
        ESP_LOGI( TAG, "RTC set to %04d-%02d-%02d %02d:%02d:%02d UTC: %s", year, month, day, hour, minute, second,
                  esp_err_to_name( err ) );
#endif
    }
    return received;
}

// Deep-sleep floor check: a line that a chip holds low in sleep is still low right after the
// wake. Read before the BSP configures the I2C pads. I2C, touch INT and RTC INT have pull-ups to
// VCC3V3, so a low level there means current through the pull-up while sleeping.
[[maybe_unused]] static void logPadLevels()
{
    // GPIO19/20 (USB) are left out: switching them to GPIO would drop the USB console.
    const gpio_num_t pads[11] = { GPIO_NUM_0,  GPIO_NUM_1,  GPIO_NUM_2,  GPIO_NUM_3,  GPIO_NUM_14, GPIO_NUM_15,
                                  GPIO_NUM_17, GPIO_NUM_18, GPIO_NUM_38, GPIO_NUM_39, GPIO_NUM_46 };
    char text[160] = "";
    int length = 0;
    for ( int i = 0; i < 11; ++i ) {
        gpio_config_t config = {};
        config.pin_bit_mask = 1ULL << pads[i];
        config.mode = GPIO_MODE_INPUT;
        gpio_config( &config );
        length += snprintf( text + length, sizeof( text ) - length, " %d=%d", pads[i], gpio_get_level( pads[i] ) );
    }
    ESP_LOGI( TAG, "Pad levels after wake:%s", text );
}

// The astronomy pages' values for the local day, kept in RTC memory across deep sleep: they take
// about 0.5 s on the ESP32-S3, so they are computed once a day, or when a setting they depend on
// changes (s_skyInputs: location, UTC offset, Hijri method, the night prayer's angle).
RTC_DATA_ATTR static Sky::Day s_skyDay;
RTC_DATA_ATTR static int s_skyInputs[5];
RTC_DATA_ATTR static bool s_skyValid;

static int64_t unixTime( const Rtc::DateTime &time )
{
    // The firmware never sets TZ, so mktime() works in UTC.
    tm fields = {};
    fields.tm_year = time.year - 1900;
    fields.tm_mon = time.month - 1;
    fields.tm_mday = time.day;
    fields.tm_hour = time.hour;
    fields.tm_min = time.minute;
    fields.tm_sec = time.second;
    return mktime( &fields );
}

// Writes an event with the battery state and the RTC time (the RTC must be initialised).
// The RTC's time as UTC seconds, 0 when it cannot be read or its oscillator stopped.
static uint32_t utcNow()
{
    Rtc::DateTime time = {};
    bool oscillatorStopped = false;
    const bool timeRead = s_rtc.read( time, oscillatorStopped ) == ESP_OK && !oscillatorStopped;
    return timeRead ? static_cast<uint32_t>( unixTime( time ) ) : 0;
}

static void logEvent( EventLog::Entry entry, bool pmuReady )
{
    if ( pmuReady ) {
        uint16_t millivolts = 0;
        uint8_t percent = 0;
        bool vbusGood = false;
        if ( s_pmu.readBattery( millivolts, percent, vbusGood ) == ESP_OK ) {
            entry.batteryMillivolts = millivolts;
            entry.batteryPercent = percent;
            entry.flags |= vbusGood ? EventLog::Usb : 0;
        }
    }
    EventLog::add( entry, utcNow() );
}


// Whether a corner of any face shows the icon.
static bool iconShown( FaceConfig::CornerItem icon )
{
    for ( int i = 0; i < s_facePages.count; ++i ) {
        for ( int corner = 0; corner < 4; ++corner ) {
            if ( s_facePages.pages[i].items[FaceConfig::TopLeft + corner] == icon ) {
                return true;
            }
        }
    }
    return false;
}

// Null: none.
static const FaceConfig::Page *chosenFace()
{
    const int page = s_settings.value( Settings::FaceStyle );
    return page >= 0 && page < s_facePages.count ? &s_facePages.pages[page] : nullptr;
}

// Whether the chosen face shows the icon: the others ask for no data from the internet.
static bool iconChosen( FaceConfig::CornerItem icon )
{
    const FaceConfig::Page *page = chosenFace();
    bool shown = false;
    for ( int corner = 0; page != nullptr && corner < 4; ++corner ) {
        shown = shown || page->items[FaceConfig::TopLeft + corner] == icon;
    }
    return shown;
}

// The gauges are the same on all faces.
static bool gaugeShown( FaceConfig::GaugeItem gauge )
{
    bool shown = false;
    for ( int corner = 0; corner < 4; ++corner ) {
        shown = shown || s_facePages.gauges[corner] == gauge;
    }
    return shown;
}

static void buildFaceTable( const Astronomy::Observer &observer, int offsetMinutes, int ishaAngle )
{
    s_faceTable = {};
    s_faceTable.build( s_skyDay, offsetMinutes, observer, ishaAngle );
    s_faceTable.hijriFromSunset = s_settings.value( Settings::HijriSunset ) != 0 &&
                                  ( observer.latitude != 0 || observer.longitude != 0 );
    for ( int i = 0; i < s_dayCounters.count() && i < FaceTable::CounterCount; ++i ) {
        s_faceTable.setCounter( i, s_dayCounters.counter( i ).name, s_dayCounters.counter( i ).day,
                                s_dayCounters.savedDay( i ) );
    }
    for ( int i = 0; i < s_worldClock.count() && i < FaceTable::CityCount; ++i ) {
        s_faceTable.setCity( i, s_worldClock.city( i ).name, s_worldClock.city( i ).zone );
    }
    snprintf( s_faceTable.bloodType, sizeof( s_faceTable.bloodType ), "%s", s_card.fields[EmergencyCard::BloodType] );
    s_faceTable.emergencyCard = !s_card.empty();
    // The cycle page writes the log in the LVGL task (an entry, its delete): read a copy taken
    // under the display's lock. Static: 400 bytes off the main task's stack; a lock that timed
    // out keeps the last copy.
    static CycleLog cycleLog;
    if ( !s_displayOn ) {
        cycleLog = s_cycleLog;
    } else if ( bsp_display_lock( 1000 ) ) {
        cycleLog = s_cycleLog;
        bsp_display_unlock();
    }
    // A Ramadan that ended this Hijri year, for the cycle page's make-up fasts: from Shawwal on,
    // a few Hijri months back (each a second or so: here in the main task, once a day).
    const Hijri::Date &hijri = s_skyDay.hijri;
    if ( cycleLog.newestDay != 0 && hijri.day > 0 && hijri.month >= 10 && hijri.year > cycleLog.lastRamadanYear ) {
        const Hijri::Method method = static_cast<Hijri::Method>( s_settings.value( Settings::HijriMethod ) );
        Hijri::Month month = Hijri::month( s_skyDay.day - hijri.day, offsetMinutes, observer, method );
        for ( int step = 0; step < 3 && month.month > 9; ++step ) {
            month = Hijri::month( month.firstDay - 1, offsetMinutes, observer, method );
        }
        if ( month.month == 9 ) {
            s_display.addCycleRamadan( month.year, month.firstDay, month.length );
        }
    }
    // The tide for its gauge and icon, here and on the always-on face; none without a location.
    s_faceTable.setTide( s_skyDay, s_settings.value( Settings::TideInterval ),
                         observer.latitude != 0 || observer.longitude != 0 );
    if ( iconShown( FaceConfig::ShowerIcon ) && ( observer.latitude != 0 || observer.longitude != 0 ) ) {
        // Still last night's until noon; the large showers are more than a week apart, so one is enough for a day.
        MeteorShowers::Night night = {};
        if ( MeteorShowers::comingNights( s_skyDay.localMidnight, offsetMinutes, observer, &night, 1 ) == 1 ) {
            const MeteorShowers::Best best = MeteorShowers::best( night, observer );
            s_faceTable.showerNoon = night.noon;
            s_faceTable.showerBest = best.occurs ? best.time : 0;
        }
    }
    const Cycle::State cycle = Cycle::analyse( cycleLog, s_skyDay.day );
    if ( cycle.cycleDay > 0 ) {
        s_faceTable.cycleStart = cycle.periods[cycle.count - 1].start;
        s_faceTable.cycleLength = static_cast<int16_t>( cycle.meanLength > 0 ? cycle.meanLength : 28 );
        s_faceTable.cyclePeriod = static_cast<int8_t>( cycle.periods[cycle.count - 1].length );
        s_faceTable.fertileFirst = static_cast<int8_t>( cycle.fertileFirst );
        s_faceTable.fertileLast = static_cast<int8_t>( cycle.fertileLast );
    }
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        // The published pictures show the scene's counters and cities, not the owner's.
        for ( int i = 0; i < FaceTable::CounterCount; ++i ) {
            s_faceTable.setCounter( i, ClockPages::SceneCounterNames[Language::current()][i],
                                    Dates::dayNumber( 2026, 6, 21 ) + ClockPages::SceneCounterDays[i] );
        }
        for ( int i = 0; i < FaceTable::CityCount; ++i ) {
            s_faceTable.setCity( i, ClockPages::SceneCityNames[i], { ClockPages::SceneCityOffsets[i], { 0, 0 }, { 0, 0 } } );
        }
        snprintf( s_faceTable.bloodType, sizeof( s_faceTable.bloodType ), "%s", "A Rh+" );
        s_faceTable.emergencyCard = true;
    }
#endif
    s_faceTableStale = false;
}

// `inputs`: latitude and longitude (micro-degrees), UTC offset (minutes), Hijri method, isha
// angle.
static void updateSky( int64_t now, const int inputs[5] )
{
    const int offsetMinutes = inputs[2];
    const Astronomy::Observer observer = { inputs[0] / 1e6, inputs[1] / 1e6 };
    const int day = static_cast<int>( ( now + offsetMinutes * 60 ) / 86400 );
    bool same = true;
    for ( int i = 0; i < 5; ++i ) {
        same = same && s_skyInputs[i] == inputs[i];
    }
    if ( !s_skyValid || s_skyDay.day != day || !same ) {
        for ( int i = 0; i < 5; ++i ) {
            s_skyInputs[i] = inputs[i];
        }
        const int64_t start = esp_timer_get_time();
        s_skyDay = Sky::computeDay( day, offsetMinutes, observer, static_cast<Hijri::Method>( inputs[3] ), inputs[4] );
        s_skyValid = true;
        s_faceTableStale = true;
        // The stack margin left: the computation is the deepest call of the main task.
        ESP_LOGI( TAG, "Sky day computed in %d ms, main stack %u bytes never used",
                  static_cast<int>( ( esp_timer_get_time() - start ) / 1000 ),
                  static_cast<unsigned>( uxTaskGetStackHighWaterMark( nullptr ) ) );
    }
    if ( s_faceTableStale || s_faceTable.localDay != s_skyDay.day ) {
        buildFaceTable( observer, offsetMinutes, inputs[4] );
    }
    s_display.showSky( s_skyDay, Sky::computeNow( now, s_skyDay, observer ), observer, offsetMinutes, s_faceTable,
                       inputs[0] != 0 || inputs[1] != 0 );
    s_display.showPlanets( now, observer, offsetMinutes, inputs[0] != 0 || inputs[1] != 0 );
    // The planets page asks for its day's rise and set when it is built or a new day begins.
    int64_t localMidnight = 0;
    Astronomy::Observer planetsObserver = {};
    if ( s_display.takePlanetsRequest( localMidnight, planetsObserver ) ) {
        const int64_t start = esp_timer_get_time();
        const Planets::Day planets = Planets::day( localMidnight, planetsObserver );
        ESP_LOGI( TAG, "Planets' day computed in %d ms", static_cast<int>( ( esp_timer_get_time() - start ) / 1000 ) );
        s_display.showPlanetsDay( planets, localMidnight, planetsObserver );
    }
    int64_t milkyNoon = 0;
    Astronomy::Observer milkyObserver = {};
    if ( s_display.takeMilkyWayRequest( milkyNoon, milkyObserver ) ) {
        const int64_t start = esp_timer_get_time();
        const Observing::MilkyWayNight night = Observing::milkyWay( milkyNoon, milkyObserver );
        int64_t nextNoon = 0;
        const bool hasNext = Observing::nextMilkyWayNight( milkyNoon, SkyParts::SearchNights, milkyObserver, nextNoon );
        ESP_LOGI( TAG, "Milky Way window computed in %d ms", static_cast<int>( ( esp_timer_get_time() - start ) / 1000 ) );
        s_display.showMilkyWayNight( night, hasNext, nextNoon, milkyNoon, milkyObserver );
    }
}

// The always-on face of face page `page` (Settings::FaceStyle when active mode ends) into s_look.
static Zone homeZone();

// The corner icons' state: each alarm's days (a "once" alarm: the day it rings), on or off,
// any alarm on, a timer running.
static FaceText::AlarmIconState alarmIcons()
{
    FaceText::AlarmIconState state = {};
    for ( int i = 0; i < s_alarms.count && i < Alarms::MaxAlarms; ++i ) {
        const Alarms::Definition &alarm = s_alarms.alarms[i];
        state.on[i] = alarm.on;
        state.days[i] = alarm.days;
        if ( alarm.days == 0 && s_plan.due[i] != 0 ) {
            const int64_t local = s_plan.due[i] + static_cast<int64_t>( Zones::offsetAt( homeZone(), s_plan.due[i] ) ) * 60;
            state.days[i] = static_cast<uint8_t>( 1 << Dates::weekday( static_cast<int>( local / 86400 ) ) );
        }
    }
    state.anyOn = s_plan.anyOn;
    state.timerRunning = s_timerRunning;
    state.next = -1;
    for ( int i = 0; i < s_alarms.count && i < Alarms::MaxAlarms; ++i ) {
        if ( s_alarms.alarms[i].on && s_plan.due[i] != 0 &&
             ( state.next < 0 || s_plan.due[i] < s_plan.due[state.next] ) ) {
            state.next = static_cast<int8_t>( i );
        }
    }
    return state;
}

#if CONFIG_WATCH_SETUP_PORTAL
static const Weather *lookWeather();
static Tonight::Data *lookTonight();
static const Satellite::Elements *lookStation();
static CornerNews::Source lookNews();
static const TideLevels *lookTide();
static const Comet *lookComet();
static Tray::Input lookTray();
#endif

static void fillLook( int page )
{
    // The pages active mode showed (loaded when it started, changed by the portal).
    if ( s_facePages.count == 0 ) {
        FaceStore::load( s_facePages );
    }
    s_look = {};
    s_look.page = s_facePages.pages[page >= 0 && page < s_facePages.count ? page : 0];
    for ( int i = 0; i < 4; ++i ) {
        s_look.gauges[i] = s_facePages.gauges[i];
        s_look.gaugeParameters[i] = s_facePages.gaugeParameters[i];
    }
    s_look.dayBrightness = s_settings.value( Settings::AodDayBrightness );
    s_look.nightBrightness = s_settings.value( Settings::AodNightBrightness );
    s_look.language = s_settings.value( Settings::Language );
    s_look.nightMode = s_hostNightRed ? AlwaysOn::NightForced : s_settings.value( Settings::NightMode );
    s_look.alarms = alarmIcons();
#if CONFIG_WATCH_SETUP_PORTAL
    s_look.weather = lookWeather();
    s_look.tonight = lookTonight();
    s_look.station = lookStation();
    s_look.comet = lookComet();
    s_look.news = lookNews();
    s_look.tide = lookTide();
    s_look.tray = lookTray();
#endif
    if ( s_skyValid ) {
        s_look.moonPercent = static_cast<int>( s_skyDay.phase.illumination * 100 + 0.5 );
        s_look.waxing = s_skyDay.phase.elongation < 180;
        s_look.corners = Corners::fromSky( s_skyDay );
        // The place and the table of the sky day shown (the fixed scene's in a screenshot).
        // Without a location (0, 0 until the portal sets one) the sky slots stay empty.
        s_look.skyValid = !s_faceTableStale && ( s_skyInputs[0] != 0 || s_skyInputs[1] != 0 );
        s_look.table = s_faceTable;
        s_look.observer = { s_skyInputs[0] / 1e6, s_skyInputs[1] / 1e6 };
        s_look.ishaAngle = s_skyInputs[4];
        s_look.equationOfTime = s_skyDay.equationOfTime;
    }
}

// USB power and the battery at the last display update (the "On USB: stay on" setting, the
// portal's update condition).
static bool s_usbPower = false;
static int s_batteryPercent = -1;

// The own time zone from the settings (Settings::UtcOffset and the Home* items).
static Zone homeZone()
{
    return { s_settings.value( Settings::UtcOffset ),
             { s_settings.value( Settings::HomeChange1 ), s_settings.value( Settings::HomeChange2 ) },
             { s_settings.value( Settings::HomeAfter1 ), s_settings.value( Settings::HomeAfter2 ) } };
}

// A clock change that has passed becomes the UTC offset, saved at once (rare: twice a year).
static void advanceZones( int64_t utcSeconds )
{
    Zone zone = homeZone();
    if ( Zones::advance( zone, utcSeconds ) ) {
        s_settings.setValue( Settings::UtcOffset, zone.offset );
        s_settings.setValue( Settings::HomeChange1, zone.changeAt[0] );
        s_settings.setValue( Settings::HomeAfter1, zone.offsetAfter[0] );
        s_settings.setValue( Settings::HomeChange2, zone.changeAt[1] );
        s_settings.setValue( Settings::HomeAfter2, zone.offsetAfter[1] );
        s_settings.save();
        ESP_LOGI( TAG, "Clock change: UTC offset now %d min", zone.offset );
    }
    s_worldClock.advance( utcSeconds );
}

// Whether Settings::UnpluggedMinute holds a time (1) or 0 (0), -1 before the first check; in RTC
// memory, so that the minute wakes read the settings only when USB power came or went.
RTC_DATA_ATTR static int s_unpluggedSaved = -1;

// Keeps the time USB power went away (Settings::UnpluggedMinute): 0 while it is present, the
// minute it was first seen gone otherwise. Writes NVS only when that changes, twice per charge.
// A cable pulled while the watch was off is seen at the next start.
static void trackUnplugged( bool vbusGood, int64_t utcSeconds, bool settingsLoaded )
{
    if ( s_unpluggedSaved == ( vbusGood ? 0 : 1 ) || utcSeconds <= 0 ) {
        return;
    }
    if ( !settingsLoaded ) {
        s_settings.load();
    }
    const int saved = s_settings.value( Settings::UnpluggedMinute );
    if ( vbusGood && saved != 0 ) {
        s_settings.setValue( Settings::UnpluggedMinute, 0 );
        s_settings.save();
    } else if ( !vbusGood && saved == 0 ) {
        s_settings.setValue( Settings::UnpluggedMinute, static_cast<int>( utcSeconds / 60 ) );
        s_settings.save();
    }
    s_unpluggedSaved = vbusGood ? 0 : 1;
}

// When the last active mode ended (the RTC's Unix time; 0: never, or RTC memory lost). A PWR wake
// this soon after it shows the page that was shown then (Display::start); later the face.
RTC_DATA_ATTR static int64_t s_activeEndedAt = 0;
static const int s_resumeSeconds = 60;

// The RTC's Unix time, 0 when it cannot be read or was never set.
static int64_t rtcUnixTime()
{
    Rtc::DateTime time = {};
    bool stopped = false;
    if ( s_rtc.read( time, stopped ) != ESP_OK || stopped || time.month == 0 ) {
        return 0;
    }
    return unixTime( time );
}

// The red night mode at the start of active mode, so that the first frame comes in it (it came in
// colour and turned red at the first second's update): the day's sky kept in RTC memory and the
// RTC's time, the same rule as updateDisplay(). Without the sky (a power-on) it waits for that.
static bool redAtStart( int64_t now )
{
    if ( s_hostNightRed ) {
        return true;
    }
    const bool located = s_settings.value( Settings::Latitude ) != 0 || s_settings.value( Settings::Longitude ) != 0;
    if ( !located || s_settings.value( Settings::NightMode ) == 0 || !s_skyValid || now == 0 ) {
        return false;
    }
    return Corners::dark( Corners::fromSky( s_skyDay ), now );
}

// Whether this active mode goes on where the last one ended.
static bool resumeAtStart( int64_t now )
{
    const bool resume = s_activeEndedAt != 0 && now >= s_activeEndedAt && now - s_activeEndedAt <= s_resumeSeconds;
    ESP_LOGI( TAG, "Resume: ended at %lld, now %lld, %s", static_cast<long long>( s_activeEndedAt ),
              static_cast<long long>( now ), resume ? "resumed" : "face" );
    return resume;
}

// The display timeout's share left in thousandths, for its corner gauge: set in the active loop,
// shown at its next second.
static int s_timeoutLeft = 1000;

static void updateDisplay()
{
    Rtc::DateTime time = {};
    bool oscillatorStopped = false;
    Display::Battery battery = {};
    s_rtc.read( time, oscillatorStopped );
    const bool timeValid = !oscillatorStopped && time.month != 0;
    if ( timeValid ) {
        advanceZones( unixTime( time ) );
    }
    s_rtcNow = timeValid ? unixTime( time ) : 0;
    const bool batteryRead = s_pmu.readBattery( battery.millivolts, battery.percent, battery.vbusGood ) == ESP_OK;
    battery.chargeState = s_pmu.chargeState();
    battery.unpluggedMinutes = -1;
    if ( batteryRead && timeValid ) {
        trackUnplugged( battery.vbusGood, unixTime( time ), true );
        const int unplugged = s_settings.value( Settings::UnpluggedMinute );
        const int64_t minutes = unixTime( time ) / 60 - unplugged;
        if ( !battery.vbusGood && unplugged > 0 && minutes >= 0 ) {
            battery.unpluggedMinutes = static_cast<int>( minutes );
        }
    }
    s_usbPower = batteryRead && battery.vbusGood;
    s_batteryPercent = batteryRead ? battery.percent : -1;
    int inputs[5] = { s_settings.value( Settings::Latitude ), s_settings.value( Settings::Longitude ),
                      s_settings.value( Settings::UtcOffset ), s_settings.value( Settings::HijriMethod ),
                      s_settings.value( Settings::IshaAngle ) };
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        time = s_sceneTime;
        for ( int i = 0; i < 5; ++i ) {
            inputs[i] = s_sceneInputs[i];
        }
    }
#endif
    const Rtc::DateTime local = Rtc::addMinutes( time, inputs[2] );
    s_display.update( local, inputs[2], battery, ( timeValid || s_scene ) && !s_noTime );
    // The clock page's Hijri calendar asks for a month now and then (up to 1 s of computation).
    MonthCalendars::HijriRequest request = {};
    if ( local.month != 0 && s_display.takeHijriRequest( request ) ) {
        const Astronomy::Observer observer = { inputs[0] / 1e6, inputs[1] / 1e6 };
        const Hijri::Method method = static_cast<Hijri::Method>( inputs[3] );
        const int day = request.step > 0 ? request.fromDay + request.length
                                         : ( request.step < 0 ? request.fromDay - 1 : request.fromDay );
        const Hijri::Month month = Hijri::month( day, inputs[2], observer, method );
        const int today = static_cast<int>( unixTime( local ) / 86400 );
        const int hijriToday = today + ( s_faceTable.hijriEvening( today, unixTime( time ) ) ? 1 : 0 );
        // The next religious day, searched once a day (up to HolyDays::MaxMonths months) and again at
        // sunset, when the Ramadan counts move.
        const int key[6] = { today, inputs[0], inputs[1], inputs[2], inputs[3], hijriToday };
        if ( memcmp( key, s_holyKey, sizeof( key ) ) != 0 ) {
            const int64_t start = esp_timer_get_time();
            Hijri::Month months[HolyDays::MaxMonths] = {};
            months[0] = request.step == 0 && request.fromDay == today ? month : Hijri::month( today, inputs[2], observer, method );
            int count = 1;
            s_holyNext = HolyDays::next( today, hijriToday, months, count );
            while ( s_holyNext.day == HolyDays::None && count < HolyDays::MaxMonths ) {
                const Hijri::Month &last = months[count - 1];
                months[count] = Hijri::month( last.firstDay + last.length, inputs[2], observer, method );
                ++count;
                s_holyNext = HolyDays::next( today, hijriToday, months, count );
            }
            memcpy( s_holyKey, key, sizeof( key ) );
            ESP_LOGI( TAG, "Next religious day %d in %d days, %d months in %d ms", s_holyNext.day, s_holyNext.daysLeft, count,
                      static_cast<int>( ( esp_timer_get_time() - start ) / 1000 ) );
        }
        s_display.showHijriMonth( month, today, method, s_holyNext );
    }
    updateSky( unixTime( time ), inputs );
    Corners::Gauge gauges[Corners::CornerCount] = {};
    const Corners::Input corners = s_skyValid ? Corners::fromSky( s_skyDay ) : Corners::Input {};
    Corners::Context context = {};
    context.now = unixTime( time );
    context.utcOffsetMinutes = inputs[2];
    context.batteryPercent = batteryRead ? battery.percent : -1;
    context.charging = s_usbPower && s_pmu.charging();
    Hijri::Date hijri = {};
    if ( s_skyValid && s_faceTable.hijri( s_skyDay.day, context.now, hijri, context.hijriSecond ) ) {
        context.hijriDay = hijri.day;
    }
    context.timeoutLeft = s_timeoutLeft;
    context.tide = s_faceTable.tide( context.now, lookTide() );
    if ( s_faceTable.cycleStart > 0 ) {
        context.cycleDay = s_skyDay.day - s_faceTable.cycleStart + 1;
        context.cycleLength = s_faceTable.cycleLength;
    }
    CornerView::setCycle( s_faceTable.cycleLength, s_faceTable.cyclePeriod, s_faceTable.fertileFirst,
                          s_faceTable.fertileLast, s_display.cycleUnlocked() );
    const bool located = inputs[0] != 0 || inputs[1] != 0;
    for ( int i = 0; i < Corners::CornerCount; ++i ) {
        if ( s_facePages.gauges[i] == FaceConfig::SunAltitudeGauge && located && !context.sunAltitudeValid ) {
            context.sunAltitude = Astronomy::sunPosition( context.now, { inputs[0] / 1e6, inputs[1] / 1e6 } ).altitude;
            context.sunAltitudeValid = true;
        }
        context.counterDays[i] = s_faceTable.counterDays[i];
        context.counterSavedDays[i] = s_faceTable.counterSavedDays[i];
        context.counterValid[i] = s_faceTable.counterNames[i][0] != '\0';
    }
    SystemLoad::read( s_facePages.gauges, context );
#if CONFIG_WATCH_SETUP_PORTAL
    CornerNews::fill( lookNews(), context.now, context );
#endif
    Corners::compute( corners, context, s_facePages.gauges, s_facePages.gaugeParameters, gauges );
    // The red night mode from civil dusk to civil dawn; never without a location.
    const bool red = s_hostNightRed ||
                     ( located && s_settings.value( Settings::NightMode ) != 0 && Corners::dark( corners, context.now ) );
    s_display.showCorners( gauges, Corners::night( corners, context.now ), red );
}

// The settings page's or the portal's factory reset: every saved choice goes but the clock's
// rate correction (Settings::factoryReset), the portal's password and the event log; the time
// stays in the RTC. Then a restart, so that everything starts from its defaults.
[[noreturn]] static void factoryReset()
{
    ESP_LOGW( TAG, "Factory reset" );
    // The namespaces of FaceStore, AlarmStore, DayCounters, EmergencyCard, Timers, WorldClock and
    // CycleStore and WifiNetworks.
    static const char *const s_stores[8] = { "faces", "alarms", "days", "card", "timers", "world", "cycle", "wifi" };
    for ( int i = 0; i < 8; ++i ) {
        nvs_handle_t handle = 0;
        if ( nvs_open( s_stores[i], NVS_READWRITE, &handle ) == ESP_OK ) {
            nvs_erase_all( handle );
            nvs_commit( handle );
            nvs_close( handle );
        }
    }
#if CONFIG_WATCH_SETUP_PORTAL
    WeatherStore::erase();
#endif
    s_settings.factoryReset();
    // The browser's answer on its way before the Wi-Fi goes.
    vTaskDelay( pdMS_TO_TICKS( 500 ) );
#if CONFIG_WATCH_SETUP_PORTAL
    s_portal.stop();
#endif
    restartWatch();
}

#if CONFIG_WATCH_SETUP_PORTAL
// Why an update failed; `result` from Internet::NoNetwork on.
static const char *failureText( int result )
{
    static const Language::Text s_failures[] = { Language::UpdateNoNetwork, Language::UpdateWrongPassword,
                                                 Language::UpdateNotJoined, Language::UpdateNoAnswer, Language::UpdateFailed };
    return Language::text( s_failures[result - Internet::NoNetwork] );
}

// The internet updates in words, for the setup part: a running one's step, else why the last one failed, and under it when the
// last good one was.
static void updateText( char *text, int size, bool on, bool updating )
{
    text[0] = '\0';
    if ( !on ) {
        return;
    }
    if ( updating ) {
        static const Language::Text s_steps[] = {
            Language::UpdateNetwork, Language::UpdateTime, Language::WeatherPageName, Language::PartSky, Language::SeaName,
            Language::AirName, Language::PartTide, Language::IssName, Language::MagneticName, Language::Sun, Language::QuakesName, Language::AsteroidsName,
            Language::LaunchesName, Language::UpdateComet, Language::PartRadio, Language::RadioShortWave, Language::RadarName, Language::IssListName };
        static_assert( sizeof( s_steps ) / sizeof( s_steps[0] ) == Internet::StepCount, "a name per step" );
        const Internet::Progress progress = s_internet.progress();
        snprintf( text, size, Language::text( Language::Updating ), progress.number, progress.count,
                  Language::text( s_steps[progress.step] ) );
        return;
    }
    int length = 0;
    const int result = s_settings.value( Settings::SyncResult );
    if ( result >= Internet::NoNetwork ) {
        length = snprintf( text, size, "%s\n", failureText( result ) );
    }
    const int minute = s_settings.value( Settings::SyncMinute );
    if ( minute == 0 ) {
        snprintf( text + length, size - length, "%s", Language::text( Language::NotUpdated ) );
        return;
    }
    const time_t when = static_cast<time_t>( minute ) * 60 + homeZone().offset * 60;
    tm fields = {};
    gmtime_r( &when, &fields );
    snprintf( text + length, size - length, Language::text( Language::UpdatedAt ), fields.tm_mday,
              Language::shortMonth( fields.tm_mon + 1 ), fields.tm_hour, fields.tm_min );
}

static void showSetup()
{
    Display::Setup setup = {};
    setup.running = s_portal.isRunning();
    setup.ssid = s_portal.ssid();
    setup.password = s_portal.password();
    setup.address = s_portal.address();
    setup.secondsLeft = CONFIG_WATCH_SETUP_PORTAL_TIMEOUT_S - s_portal.idleSeconds();
    setup.networkKnown = s_networkKnown;
    setup.internetOn = s_settings.value( Settings::InternetOn ) != 0;
    setup.updating = s_internet.isRunning();
    // No known network in reach is normal away from home.
    setup.updateProblem = s_settings.value( Settings::SyncResult ) > Internet::NoNetwork;
    updateText( setup.updateText, sizeof( setup.updateText ), setup.internetOn, setup.updating );
    s_display.showSetup( setup );
}

// What the setup page sent: the settings at once (and into NVS), the time at its next second.
// What the setup portal set and the pages do not show: the settings page's Setup part, and the
// place on the location-dependent pages.
static void showSetupInfo()
{
    char texts[Display::SetupInfoRows][40] = {};
    const double latitude = s_settings.value( Settings::Latitude ) / 1e6;
    const double longitude = s_settings.value( Settings::Longitude ) / 1e6;
    snprintf( texts[1], sizeof( texts[1] ), "%.2f%c %.2f%c", fabs( latitude ), latitude < 0 ? 'S' : 'N',
              fabs( longitude ), longitude < 0 ? 'W' : 'E' );
    snprintf( texts[0], sizeof( texts[0] ), "%s", s_worldClock.homePlace()[0] != '\0' ? s_worldClock.homePlace() : texts[1] );
    // The zone's last part ("Europe/Istanbul": "Istanbul"), which fits the row.
    const char *zoneName = s_worldClock.homeZoneName();
    const char *slash = strrchr( zoneName, '/' );
    snprintf( texts[2], sizeof( texts[2] ), "%s", zoneName[0] == '\0' ? Language::text( Language::Fixed ) : ( slash != nullptr ? slash + 1 : zoneName ) );
    for ( char *c = texts[2]; *c != '\0'; ++c ) {
        *c = *c == '_' ? ' ' : *c;
    }
    const Zone zone = homeZone();
    const int offset = zone.offset < 0 ? -zone.offset : zone.offset;
    int length = snprintf( texts[3], sizeof( texts[3] ), "UTC%c%d", zone.offset < 0 ? '-' : '+', offset / 60 );
    if ( offset % 60 != 0 ) {
        length += snprintf( texts[3] + length, sizeof( texts[3] ) - length, ":%02d", offset % 60 );
    }
    if ( zone.changeAt[0] != 0 ) {
        // The date of the change in the time before it.
        const time_t when = static_cast<time_t>( zone.changeAt[0] ) * 60 + zone.offset * 60;
        tm fields = {};
        gmtime_r( &when, &fields );
        snprintf( texts[4], sizeof( texts[4] ), "%d %s %02d:%02d", fields.tm_mday, Language::shortMonth( fields.tm_mon + 1 ),
                  fields.tm_hour, fields.tm_min );
    } else {
        snprintf( texts[4], sizeof( texts[4] ), "%s", Language::text( Language::None ) );
    }
    snprintf( texts[5], sizeof( texts[5] ), "%s",
              s_settings.value( Settings::HijriMethod ) == Hijri::Diyanet ? "Diyanet" : Language::text( Language::Crescent ) );
    const int setMinute = s_settings.value( Settings::RtcSetMinute );
    if ( setMinute != 0 ) {
        const time_t when = static_cast<time_t>( setMinute ) * 60 + zone.offset * 60;
        tm fields = {};
        gmtime_r( &when, &fields );
        snprintf( texts[6], sizeof( texts[6] ), "%d %s %d", fields.tm_mday, Language::shortMonth( fields.tm_mon + 1 ),
                  fields.tm_year + 1900 );
    } else {
        snprintf( texts[6], sizeof( texts[6] ), "%s", Language::text( Language::NeverSet ) );
    }
    const char *values[Display::SetupInfoRows] = {};
    for ( int i = 0; i < Display::SetupInfoRows; ++i ) {
        values[i] = texts[i];
    }
    s_display.showSetupInfo( values );
}

// The clock's rate from its error since it was last set from the portal or the internet: the Offset
// register is corrected by whole steps of 4.34 ppm (docs/hardware.md, PCF85063A).
static void correctRtcRate( int64_t errorMs, int64_t elapsedS )
{
    // Two days at least: the browser's time is good to about 0.1 s, under 1 ppm over two days.
    if ( elapsedS < SyncRules::RateSeconds ) {
        return;
    }
    const double ppm = errorMs * 1000.0 / elapsedS;
    const int steps = static_cast<int>( lround( ppm / 4.34 ) );
    // Far more than a crystal drifts: the time was changed some other way; keep the rate.
    if ( fabs( ppm ) > 100.0 || steps == 0 ) {
        ESP_LOGI( TAG, "RTC error %lld ms over %lld s (%.1f ppm): rate kept", errorMs, elapsedS, ppm );
        return;
    }
    const int offset = s_settings.value( Settings::RtcOffset ) + steps;
    s_settings.setValue( Settings::RtcOffset, offset < -64 ? -64 : ( offset > 63 ? 63 : offset ) );
    s_rtc.applyCalibration( s_settings.value( Settings::RtcOffset ) );
    ESP_LOGI( TAG, "RTC error %lld ms over %lld s (%.1f ppm): offset %d steps", errorMs, elapsedS, ppm,
              s_settings.value( Settings::RtcOffset ) );
}

// Sets the clock to a true time from the portal or the internet, and corrects its rate.
// `onlyIfWrong`: the time stays while SyncRules::setsClock finds nothing to set. True when the time
// moved by half a second or more.
static bool setClock( int64_t unixMs, int64_t atTimerUs, bool onlyIfWrong )
{
    const int lastSetMinute = s_settings.value( Settings::RtcSetMinute );
    const int64_t elapsedS = unixMs / 1000 - static_cast<int64_t>( lastSetMinute ) * 60;
    int64_t errorMs = 0;
    const bool measured = rtcUnixTime() != 0 && s_rtc.measureErrorMs( unixMs, atTimerUs, errorMs ) == ESP_OK;
    if ( measured && onlyIfWrong && !SyncRules::setsClock( errorMs, elapsedS ) ) {
        return false;
    }
    if ( measured && lastSetMinute != 0 ) {
        correctRtcRate( errorMs, elapsedS );
    }
    s_settings.setValue( Settings::RtcSetMinute, static_cast<int>( unixMs / 60000 ) );
    s_settings.save();
    const esp_err_t err = s_rtc.setFromUnixMs( unixMs, atTimerUs );
    ESP_LOGI( TAG, "RTC set, it was %lld ms wrong: %s", static_cast<long long>( errorMs ), esp_err_to_name( err ) );
    return !measured || errorMs <= -500 || errorMs >= 500;
}

// Whether a place is set: 0, 0 until the portal sets one.
static bool located()
{
    return s_settings.value( Settings::Latitude ) != 0 || s_settings.value( Settings::Longitude ) != 0;
}

// Whether data asked for at `latitude`, `longitude` (tenths of a degree) is this place's, and the internet is on.
static bool isHere( int latitude, int longitude )
{
    return s_settings.value( Settings::InternetOn ) != 0 && located() &&
           latitude == Weather::tenths( s_settings.value( Settings::Latitude ) / 1e6 ) &&
           longitude == Weather::tenths( s_settings.value( Settings::Longitude ) / 1e6 );
}

// The forecast while the internet is on and it is this place's; null: none.
static const Weather *weatherHere()
{
    return s_weather.takenAt != 0 && isHere( s_weather.latitude, s_weather.longitude ) ? &s_weather : nullptr;
}

// Whether it is known if this place has a sea.
static bool seaKnown()
{
    return s_sea.takenAt != 0 && isHere( s_sea.latitude, s_sea.longitude );
}

// Whether a part shows the sea, if there is one.
static bool seaWanted()
{
    const int parts = 1 << WeatherPages::SeaPart | 1 << WeatherPages::SeaDaysPart;
    return located() && ( s_settings.value( Settings::WeatherHidden ) & parts ) != parts;
}

static bool airHere()
{
    return s_air.takenAt != 0 && isHere( s_air.latitude, s_air.longitude );
}

static bool airWanted()
{
    return located() && ( ( s_settings.value( Settings::WeatherHidden ) & 1 << WeatherPages::AirPart ) == 0 || iconChosen( FaceConfig::AirIcon ) ||
                          gaugeShown( FaceConfig::AirGauge ) || gaugeShown( FaceConfig::UvGauge ) );
}

static bool tideHere()
{
    return s_tide.takenAt != 0 && isHere( s_tide.latitude, s_tide.longitude );
}

// Whether the tide's part, or the chosen face, shows the internet's tide.
static bool tideWanted()
{
    return located() && s_settings.value( Settings::TideSource ) != 0 &&
           ( ( s_settings.value( Settings::InfoHidden ) & 1 << Display::InfoTide ) == 0 || iconChosen( FaceConfig::TideIcon ) || gaugeShown( FaceConfig::TideGauge ) );
}

// Whether the sky page's night, which a hidden part has too when its icon opens it, is shown.
static bool seeingWanted()
{
    return located() && ( ( s_settings.value( Settings::SkyNewsHidden ) & 1 << SkyNewsPages::TonightPart ) == 0 || iconChosen( FaceConfig::ObservingIcon ) );
}

// Whether the station's passes were searched for this place.
static bool stationHere( int station )
{
    const Passes::Station &s = s_stations[station];
    return s.list.from != 0 && isHere( s.latitude, s.longitude );
}

static const Passes::Station *tiangongShown()
{
    return s_settings.value( Settings::TiangongOn ) != 0 && stationHere( Passes::Tiangong ) ? &s_stations[Passes::Tiangong] : nullptr;
}

// Whether a part of the sky page, the chosen face's icon, a gauge or, the ISS, that face's Earth shows the station.
static bool stationWanted( int station )
{
    const int parts = 1 << SkyNewsPages::IssPart | 1 << SkyNewsPages::IssListPart;
    bool shown = ( s_settings.value( Settings::SkyNewsHidden ) & parts ) != parts || iconChosen( FaceConfig::StationIcon ) || gaugeShown( FaceConfig::PassGauge );
    if ( station == Passes::Tiangong ) {
        return located() && shown && s_settings.value( Settings::TiangongOn ) != 0;
    }
    const FaceConfig::Page *page = chosenFace();
    return located() && ( shown || ( page != nullptr && FaceConfig::earth( *page ) ) );
}

static bool radioWanted()
{
    return located() && ( s_settings.value( Settings::InfoHidden ) & 1 << Display::InfoRadio ) == 0;
}

static bool fmWanted()
{
    return radioWanted() && FMbassy::isArea( s_settings.value( Settings::FmArea ) );
}

static bool shortHere()
{
    return s_short != nullptr && s_short->servesPlace( Weather::tenths( s_settings.value( Settings::Latitude ) / 1e6 ),
                                                     Weather::tenths( s_settings.value( Settings::Longitude ) / 1e6 ) );
}

static bool fmHere()
{
    return s_fm != nullptr && s_fm->area == s_settings.value( Settings::FmArea ) && isHere( s_fm->latitude, s_fm->longitude );
}

static bool stationMissing()
{
    return ( stationWanted( Passes::Iss ) && !stationHere( Passes::Iss ) ) || ( stationWanted( Passes::Tiangong ) && !stationHere( Passes::Tiangong ) );
}

static bool sunWanted()
{
    return ( s_settings.value( Settings::SkyNewsHidden ) & 1 << SkyNewsPages::SunPart ) == 0;
}

static bool quakesHere()
{
    return s_quakes.takenAt != 0 && isHere( s_quakes.latitude, s_quakes.longitude );
}

static Quakes::Limits quakeLimits()
{
    return { static_cast<uint16_t>( s_settings.value( Settings::QuakeNearKm ) ), static_cast<uint16_t>( s_settings.value( Settings::QuakeFarKm ) ),
             static_cast<uint8_t>( s_settings.value( Settings::QuakeNearMagnitude ) ), static_cast<uint8_t>( s_settings.value( Settings::QuakeFarMagnitude ) ) };
}

static bool quakesWanted()
{
    return located() && ( s_settings.value( Settings::SkyNewsHidden ) & 1 << SkyNewsPages::QuakesPart ) == 0;
}

static bool asteroidsWanted()
{
    return ( s_settings.value( Settings::SkyNewsHidden ) & 1 << SkyNewsPages::AsteroidsPart ) == 0;
}

static bool cometHere()
{
    return s_comet.takenAt != 0 && isHere( s_comet.latitude, s_comet.longitude );
}

// Only with the asteroids' part, also for a face's Earth: there is seldom one.
static bool cometWanted()
{
    return located() && asteroidsWanted();
}

static bool launchesWanted()
{
    return ( s_settings.value( Settings::SkyNewsHidden ) & 1 << SkyNewsPages::LaunchesPart ) == 0;
}

// Whether the magnetic field's part, the chosen face's Kp icon or the gauge is shown.
static bool magneticWanted()
{
    return ( s_settings.value( Settings::SkyNewsHidden ) & 1 << SkyNewsPages::MagneticPart ) == 0 || iconChosen( FaceConfig::KpIcon ) || gaugeShown( FaceConfig::KpGauge );
}

#if CONFIG_WATCH_DEV_LOGGING
// The published pictures' forecast, a made-up one for the scene's evening, never the owner's place.
static void makeSceneWeather()
{
    const int64_t now = unixTime( s_sceneTime );
    const int offsetMinutes = s_sceneInputs[2];
    Weather &w = s_sceneWeather;
    w.clear();
    w.takenAt = now - 240;
    w.firstHour = now / 3600 * 3600;
    w.firstDay = static_cast<int32_t>( ( now + offsetMinutes * 60 ) / 86400 );
    w.hourCount = Weather::HourCount;
    w.dayCount = Weather::DayCount;
    static const uint8_t s_clouds[12] = { 45, 60, 72, 50, 20, 8, 5, 12, 30, 64, 80, 70 };
    static const Weather::Kind s_hourKinds[4] = { Weather::PartlyCloudy, Weather::Clear, Weather::Showers, Weather::MostlyClear };
    for ( int i = 0; i < Weather::HourCount; ++i ) {
        const int hour = static_cast<int>( ( w.firstHour + i * 3600LL + offsetMinutes * 60 ) / 3600 % 24 );
        const double degrees = 23 + 5 * cos( ( hour - 15 ) * M_PI / 12 );
        const uint8_t rain = static_cast<uint8_t>( i > 9 && i < 17 ? 70 - 15 * abs( i - 13 ) : 0 );
        w.hours[i] = { Weather::tenths( degrees ), static_cast<int8_t>( lround( degrees + 1 ) ), s_hourKinds[( i + 3 ) / 6 % 4],
                       hour < 6 || hour > 20, false, rain, 14, 1, 62, s_clouds[i % 12], 1014 };
    }
    static const Weather::Day s_days[Weather::DayCount] = {
        { 18, 28, Weather::PartlyCloudy, 5 }, { 19, 27, Weather::Showers, 70 }, { 17, 24, Weather::Rain, 85 }, { 16, 26, Weather::Overcast, 20 },
        { 18, 30, Weather::Clear, 0 },        { 21, 33, Weather::Clear, 0 },    { 22, 34, Weather::Thunderstorm, 40 } };
    for ( int i = 0; i < Weather::DayCount; ++i ) {
        w.days[i] = s_days[i];
    }
    Radar *radar = static_cast<Radar *>( heap_caps_calloc( 1, sizeof( Radar ), MALLOC_CAP_SPIRAM ) );
    if ( radar != nullptr ) {
        radar->latitude = Weather::tenths( s_sceneInputs[0] / 1e6 );
        radar->longitude = Weather::tenths( s_sceneInputs[1] / 1e6 );
        radar->makeScene( now );
        replaceRadar( radar, nullptr );
    }
    Sea &sea = s_sceneSea;
    sea.clear();
    sea.takenAt = w.takenAt;
    sea.firstStep = w.firstDay * 86400LL - offsetMinutes * 60;
    sea.count = Sea::StepCount;
    sea.exists = true;
    for ( int i = 0; i < Sea::StepCount; ++i ) {
        const double wave = 7 + 5 * sin( i * 0.23 ) + 2 * sin( i * 0.9 );
        sea.steps[i] = { static_cast<uint8_t>( lround( wave ) ), static_cast<uint8_t>( 4 + i / 12 ), static_cast<uint8_t>( 32 + i % 9 ),
                         static_cast<uint8_t>( 6 + i % 5 ), static_cast<int8_t>( 23 + i / 24 ) };
    }
    Air &air = s_sceneAir;
    air.clear();
    air.takenAt = w.takenAt;
    air.firstHour = sea.firstStep;
    air.count = Air::HourCount;
    for ( int i = 0; i < Air::HourCount; ++i ) {
        const double sunHeight = cos( ( i % 24 - 13 ) * M_PI / 14 );
        air.hours[i] = { static_cast<uint8_t>( lround( 42 + 28 * sin( ( i - 5 ) * M_PI / 12 ) ) ), static_cast<uint8_t>( sunHeight > 0 ? lround( 78 * sunHeight ) : 0 ),
                         static_cast<uint8_t>( 20 + i % 24 ), Air::Grass, static_cast<uint16_t>( 9 + i % 7 ), static_cast<uint16_t>( 14 + i % 11 ) };
    }
    // Tides as on an ocean's coast, higher every second time.
    s_sceneTide = {};
    s_sceneTide.takenAt = w.takenAt;
    s_sceneTide.latitude = Weather::tenths( s_sceneInputs[0] / 1e6 );
    s_sceneTide.longitude = Weather::tenths( s_sceneInputs[1] / 1e6 );
    s_sceneTide.count = TideLevels::MaxWaters;
    for ( int i = 0; i < TideLevels::MaxWaters; ++i ) {
        const bool high = i % 2 != 0;
        const int height = 150 + ( i / 2 % 2 ) * 30 - i;
        s_sceneTide.waters[i] = { static_cast<int32_t>( sea.firstStep / 60 - 1030 + i * 373 ), static_cast<int16_t>( high ? height : -height ), high };
    }
    Seeing &seeing = s_sceneTonight.seeing;
    seeing.clear();
    seeing.takenAt = w.takenAt;
    seeing.firstStep = w.firstHour;
    seeing.stepHours = 3;
    seeing.count = Seeing::StepCount;
    for ( int i = 0; i < Seeing::StepCount; ++i ) {
        seeing.steps[i] = { Seeing::Fair, Seeing::Good };
    }
    // Made-up orbits, with passes in the scene's week.
    s_sceneStations[Passes::Iss].elements = { w.takenAt, now * 1000, 51.63, 180, 0.0007, 50, 90, 15.5, 0.0002 };
    s_sceneStations[Passes::Tiangong].elements = { w.takenAt, now * 1000, 41.47, 200, 0.0006, 50, 150, 15.6, 0.0002 };
    static Passes s_passes;
    for ( int i = 0; i < Passes::StationCount; ++i ) {
        Passes::Station &station = s_sceneStations[i];
        station.latitude = Weather::tenths( s_sceneInputs[0] / 1e6 );
        station.longitude = Weather::tenths( s_sceneInputs[1] / 1e6 );
        s_passes.start( station.elements, { s_sceneInputs[0] / 1e6, s_sceneInputs[1] / 1e6 }, now );
        while ( !s_passes.step() ) {
            vTaskDelay( 1 );
        }
        station.list = s_passes.list();
    }
    s_sceneSun = { w.takenAt, now - 6 * 3600, 'M', true, 14, 480, 93, 6,
                   { { 14, -38, 22 }, { -9, -12, 9 }, { 8, 21, 31 }, { -17, 44, 12 }, { 21, 60, 5 }, { -12, -64, 14 } } };
    s_sceneMagnetic = {};
    s_sceneMagnetic.takenAt = w.takenAt;
    s_sceneMagnetic.firstStep = now / SpaceWeather::Magnetic::StepSeconds * SpaceWeather::Magnetic::StepSeconds - 86400;
    static const uint8_t s_kp[] = { 13, 20, 17, 23, 30, 27, 33, 40, 43, 53, 47, 37, 30, 33, 23, 20, 17, 20, 27, 23, 17, 13, 10, 13 };
    s_sceneMagnetic.count = sizeof( s_kp );
    memcpy( s_sceneMagnetic.steps, s_kp, sizeof( s_kp ) );
    s_sceneMagnetic.radio = 1;
    s_sceneMagnetic.particles = 0;
    s_sceneMagnetic.flareChance = 30;
    // Hours ago, hundredths of a degree from the scene's place.
    static const int s_from[][4] = { { 5, -120, 60, 34 }, { 27, -118, 62, 42 }, { 30, 45, -210, 31 }, { 95, 80, 150, 33 },
                                     { 168, -330, -296, 54 }, { 221, -28, -94, 38 }, { 290, 190, 20, 30 } };
    const int latitude = s_sceneInputs[0] / 10000;
    const int longitude = s_sceneInputs[1] / 10000;
    s_sceneQuakes = { w.takenAt, static_cast<int16_t>( latitude / 10 ), static_cast<int16_t>( longitude / 10 ), { 300, 600, 3, 5 }, 0, {} };
    for ( int i = 0; i < Quakes::MaxCount; ++i ) {
        s_sceneQuakes.add( { now - s_from[i][0] * 3600, static_cast<int16_t>( latitude + s_from[i][1] ), static_cast<int16_t>( longitude + s_from[i][2] ),
                             static_cast<uint8_t>( s_from[i][3] ) } );
    }
    const int64_t hour = now / 3600 * 3600;
    s_sceneAsteroids = { w.takenAt, 5, { { hour - 8 * 3600 + 540, "2026 LX9", 748, 41 }, { hour - 5 * 3600 + 1620, "2026 MA3", 176, 12 },
                                         { hour + 4 * 3600 + 2880, "2017 YL5", 381, 62 }, { hour + 57 * 3600 + 2340, "2026 LP5", 84, 28 },
                                         { hour + 110 * 3600 + 3480, "2026 MX2", 552, 11 } } };
    s_sceneLaunches = { w.takenAt, 5, { { hour + 7 * 3600 + 660, "Falcon 9 Block 5", "Starlink Group 17-4", "Vandenberg", true },
                                        { hour + 62 * 3600, "H3-24", "QZS-7", "Tanegashima", true },
                                        { hour + 119 * 3600 + 1200, "Ariane 64", "MTG-I2", "Guiana", true },
                                        { hour + 160 * 3600, "Long March 12", "SatNet LEO Group", "Wenchang", false },
                                        { hour + 236 * 3600 + 2100, "Electron", "StriX", "Rocket Lab", true } } };
    if ( s_sceneShort == nullptr ) {
        s_sceneShort = static_cast<ShortList *>( heap_caps_calloc( 1, sizeof( ShortList ), MALLOC_CAP_SPIRAM ) );
    }
    if ( s_sceneShort != nullptr ) {
        *s_sceneShort = { w.takenAt, EiBi::season( now ), 0, 0, 5, 9, { "Voice of Vietnam", "BBC", "Radio Romania Int.", "China Radio Int.", "Radio Exterior" },
                          { { 11620, 0, 1440, 127, 3, "E" }, { 11800, 0, 1440, 127, 2, "F" }, { 11940, 0, 1440, 127, 4, "S" }, { 12095, 0, 1440, 127, 1, "E" },
                            { 13670, 0, 1440, 127, 3, "TU" }, { 15310, 0, 1440, 127, 1, "A" }, { 15450, 0, 1440, 127, 2, "R" }, { 17490, 0, 1440, 127, 3, "D" },
                            { 17840, 0, 1440, 127, 0, "FS" } } };
    }
    s_sceneFm = { w.takenAt, FMbassy::area( "tr" ), static_cast<int16_t>( latitude / 10 ), static_cast<int16_t>( longitude / 10 ), 14,
                  { { 8820, "TRT Radyo 3" }, { 8960, "Kafa Radyo" }, { 9140, "TRT FM" }, { 9180, "İstanbul'un Sesi" }, { 9500, "Açık Radyo" }, { 9560, "TRT Radyo 1" },
                    { 9620, "Radyo Eksen" }, { 9720, "Metro FM" }, { 9840, "Best FM" }, { 9960, "TRT Radyo 4" }, { 10160, "TRT Nağme" }, { 10300, "Meteorolojinin Sesi" },
                    { 10340, "TRT Türkü" }, { 10740, "Radyo Voyage" } } };
}
#endif

static const Weather *lookWeather()
{
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        return &s_sceneWeather;
    }
#endif
    return weatherHere();
}

static Tonight::Data *lookTonight()
{
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        return &s_sceneTonight;
    }
#endif
    return &s_tonight;
}

static const Satellite::Elements *lookStation()
{
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        return &s_sceneStations[Passes::Iss].elements;
    }
#endif
    return stationHere( Passes::Iss ) ? &s_stations[Passes::Iss].elements : nullptr;
}

static const SpaceWeather::Magnetic *lookMagnetic()
{
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        return &s_sceneMagnetic;
    }
#endif
    return s_settings.value( Settings::InternetOn ) != 0 && s_magnetic.takenAt != 0 ? &s_magnetic : nullptr;
}

static CornerNews::Source lookNews()
{
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        return { &s_sceneAir, &s_sceneMagnetic, { &s_sceneStations[Passes::Iss], &s_sceneStations[Passes::Tiangong] } };
    }
#endif
    CornerNews::Source news = {};
    if ( s_settings.value( Settings::InternetOn ) != 0 ) {
        news = { airHere() ? &s_air : nullptr, lookMagnetic(), { stationHere( Passes::Iss ) ? &s_stations[Passes::Iss] : nullptr, tiangongShown() } };
    }
    return news;
}

// Null: none, or the watch's own rule is chosen.
static const TideLevels *lookTide()
{
    const bool chosen = s_settings.value( Settings::TideSource ) != 0;
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        return chosen ? &s_sceneTide : nullptr;
    }
#endif
    return chosen && s_settings.value( Settings::InternetOn ) != 0 && tideHere() && s_tide.tidal() ? &s_tide : nullptr;
}

static const Comet *lookComet()
{
#if CONFIG_WATCH_DEV_LOGGING
    if ( ( s_forcedSigns & s_forcedComet ) != 0 ) {
        s_sceneComet = { s_scene ? unixTime( s_sceneTime ) : rtcUnixTime(), 0, 0, true, 46, 9.3f, 24, "Tsuchinshan-ATLAS" };
        return &s_sceneComet;
    }
    if ( s_scene ) {
        return nullptr;
    }
#endif
    return s_settings.value( Settings::InternetOn ) != 0 && cometWanted() && cometHere() && s_comet.exists ? &s_comet : nullptr;
}

static const Quakes *lookQuakes()
{
    return s_settings.value( Settings::InternetOn ) != 0 && quakesWanted() && quakesHere() ? &s_quakes : nullptr;
}

// The fixed scene has no signs, only those asked for ("y").
static Tray::Input lookTray()
{
    Tray::Input tray = {};
#if CONFIG_WATCH_DEV_LOGGING
    tray.forced = s_forcedSigns;
    if ( s_scene ) {
        return tray;
    }
#endif
    // Not after a day away from the known networks.
    const int64_t late = std::max( 3 * 86400, 4 * s_sync.intervalMinutes * 60 );
    tray.quakes = lookQuakes();
    tray.magnetic = magneticWanted() ? lookMagnetic() : nullptr;
    tray.sun = s_settings.value( Settings::InternetOn ) != 0 && sunWanted() ? &s_sun : nullptr;
    tray.weather = weatherHere();
    tray.seen = &s_seen;
    tray.updateLateAt = s_sync.on && s_sync.okAt != 0 ? s_sync.okAt + late : 0;
    return tray;
}

// Shows `radar` (null: none) in place of the pictures before, which are freed.
static void replaceRadar( Radar *radar, const char *note )
{
    const bool shown = s_display.setRadar( radar, note );
    heap_caps_free( shown ? s_radar : radar );
    s_radar = shown ? radar : s_radar;
}

// From the flash to the PSRAM, once, when a page may show it.
template <typename List> static void loadList( List *&kept, bool &loaded )
{
    if ( loaded || kept != nullptr ) {
        return;
    }
    loaded = true;
    kept = static_cast<List *>( heap_caps_calloc( 1, sizeof( List ), MALLOC_CAP_SPIRAM ) );
    if ( kept != nullptr && !WeatherStore::load( *kept ) ) {
        heap_caps_free( kept );
        kept = nullptr;
    }
}

static void showWeather()
{
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        s_display.setForecast( { &s_sceneWeather, &s_sceneSea, &s_sceneAir, lookTide(), &s_sceneTonight, { &s_sceneStations[Passes::Iss], &s_sceneStations[Passes::Tiangong] }, &s_sceneSun, &s_sceneMagnetic, &s_sceneQuakes, &s_sceneAsteroids, &s_sceneLaunches, lookComet(), true, &s_sceneFm, s_sceneShort, lookTray() }, true,
                               Language::current() == 1 ? "İstanbul" : "Istanbul" );
        return;
    }
#endif
    if ( s_radar != nullptr && !isHere( s_radar->latitude, s_radar->longitude ) ) {
        replaceRadar( nullptr, nullptr );
    }
    InternetData data = {};
    data.weather = weatherHere();
    data.sea = seaKnown() && s_sea.exists ? &s_sea : nullptr;
    data.air = airHere() ? &s_air : nullptr;
    data.tide = lookTide();
    data.tonight = &s_tonight;
    data.stations[Passes::Iss] = stationHere( Passes::Iss ) ? &s_stations[Passes::Iss] : nullptr;
    data.stations[Passes::Tiangong] = tiangongShown();
    data.sun = s_sun.takenAt != 0 ? &s_sun : nullptr;
    data.magnetic = lookMagnetic();
    data.quakes = lookQuakes();
    data.asteroids = s_asteroids.takenAt != 0 ? &s_asteroids : nullptr;
    data.comet = lookComet();
    data.launches = s_launches.takenAt != 0 ? &s_launches : nullptr;
    data.tray = lookTray();
    data.fmOn = s_settings.value( Settings::InternetOn ) != 0 && fmWanted();
    static bool s_fmLoaded = false;
    static bool s_shortLoaded = false;
    const bool shortOn = s_settings.value( Settings::InternetOn ) != 0 && radioWanted();
    if ( data.fmOn ) {
        loadList( s_fm, s_fmLoaded );
    }
    if ( shortOn ) {
        loadList( s_short, s_shortLoaded );
    }
    data.shortWave = shortOn && shortHere() ? s_short : nullptr;
    data.fm = data.fmOn && fmHere() ? s_fm : nullptr;
    s_display.setForecast( data, s_settings.value( Settings::InternetOn ) != 0, s_worldClock.homePlace() );
}

// What the minute wakes need of the updates' settings.
static void refreshSync()
{
    WifiNetworks networks;
    networks.load();
    s_networkKnown = networks.count > 0;
    s_sync.on = s_networkKnown && s_settings.value( Settings::InternetOn ) != 0;
    s_sync.intervalMinutes = s_settings.value( Settings::SyncInterval ) * 60;
    if ( s_sync.okAt == 0 && s_sync.triedAt == 0 ) {
        // After a power-on: what NVS keeps.
        s_sync.okAt = s_settings.value( Settings::SyncMinute ) * 60LL;
        s_sync.triedAt = s_settings.value( Settings::SyncTriedMinute ) * 60LL;
        s_sync.failures = s_sync.triedAt > s_sync.okAt ? 1 : 0;
        WeatherStore::load( s_weather, s_tonight.seeing, s_sea, s_air, s_stations, s_sun, s_magnetic, s_quakes, s_asteroids, s_launches, s_comet, s_tide );
        WeatherStore::load( s_channels );
        WeatherStore::load( s_seen );
        s_savedSeen = s_seen;
    }
    showWeather();
}

// After the wearer changed something: due, a new place, or the last one failed (the wait after it is
// for tries that nothing changed between).
static bool syncWanted()
{
    return s_sync.on && ( s_settings.value( Settings::SyncResult ) > Internet::Ok || ( located() && weatherHere() == nullptr ) ||
                          ( seaWanted() && !seaKnown() ) || ( airWanted() && !airHere() ) || ( tideWanted() && !tideHere() ) || stationMissing() ||
                          ( sunWanted() && s_sun.takenAt == 0 ) || ( magneticWanted() && s_magnetic.takenAt == 0 ) || ( quakesWanted() && ( !quakesHere() || !( s_quakes.limits == quakeLimits() ) ) ) ||
                          ( asteroidsWanted() && s_asteroids.takenAt == 0 ) || ( launchesWanted() && s_launches.takenAt == 0 ) || ( cometWanted() && !cometHere() ) || ( fmWanted() && !fmHere() ) || ( radioWanted() && !shortHere() ) ||
                          SyncRules::due( s_sync, rtcUnixTime() ) );
}

// `thorough`: active mode or USB power: all channels are scanned and a weak signal is good enough.
static void startSync( bool byHand, bool thorough )
{
    if ( !s_internet.isRunning() && !s_portal.isRunning() ) {
        s_syncByHand = byHand;
        Internet::Question question = {};
        question.zoneName = s_worldClock.homeZoneName();
        question.weather = located();
        question.seeing = seeingWanted();
        // A place without a sea is asked about once, by itself; an update by hand asks again.
        question.sea = seaWanted() && ( byHand || !seaKnown() || s_sea.exists );
        question.air = airWanted();
        question.sun = sunWanted();
        question.magnetic = magneticWanted();
        question.quakes = quakesWanted();
        question.quakeLimits = quakeLimits();
        question.latitude = Weather::tenths( s_settings.value( Settings::Latitude ) / 1e6 );
        question.longitude = Weather::tenths( s_settings.value( Settings::Longitude ) / 1e6 );
        // CelesTrak makes new elements a few times a day and refuses the same question within two hours.
        question.now = rtcUnixTime();
        // Known days ahead; a place without a tide is asked about once, as the sea.
        question.tide = tideWanted() && ( byHand || !tideHere() || ( s_tide.tidal() && question.now - s_tide.takenAt > 22 * 3600 ) );
        // These change slowly: once a day is enough.
        question.comet = cometWanted() && ( byHand || !cometHere() || question.now - s_comet.takenAt > 22 * 3600 );
        question.asteroids = asteroidsWanted() && ( byHand || question.now - s_asteroids.takenAt > 22 * 3600 );
        // Twice a day: seldom changed within hours, and the longest answer.
        question.launches = launchesWanted() && ( byHand || question.now - s_launches.takenAt > 11 * 3600 );
        // Some hundred KB of what hardly changes: twice a year, by hand after a month, and not on a wake for an update alone.
        const int fmDays = byHand ? 30 : 180;
        question.fmArea = thorough && fmWanted() && ( !fmHere() || question.now - s_fm->takenAt > fmDays * 86400LL ) ? s_settings.value( Settings::FmArea ) : 0;
        // Likewise: a new list comes with each season.
        const int season = EiBi::season( question.now );
        question.shortBefore = !shortHere();
        question.shortSeason = thorough && radioWanted() && question.now != 0 &&
                               ( !shortHere() || s_short->season != season || ( byHand && question.now - s_short->takenAt > 30 * 86400LL ) ) ? season : 0;
        question.channels = s_channels;
        question.allChannels = thorough;
        question.weakestSignal = thorough ? -127 : SyncRules::weakestSignal( s_sync, question.now );
        for ( int i = 0; i < Passes::StationCount; ++i ) {
            question.elements[i] = s_stations[i].elements;
            question.orbit[i] = stationWanted( i ) && question.now - s_stations[i].elements.takenAt > ( byHand ? 3 : 12 ) * 3600;
            question.passes[i] = question.orbit[i] || ( stationWanted( i ) && !stationHere( i ) );
        }
        question.observer = { s_settings.value( Settings::Latitude ) / 1e6, s_settings.value( Settings::Longitude ) / 1e6 };
        const esp_err_t err = s_internet.start( question );
        ESP_LOGI( TAG, "Internet update %s: %s", byHand ? "by hand" : "due", esp_err_to_name( err ) );
    }
}

static void takeRadar()
{
    Radar *radar = s_internet.takeRadar();
    if ( radar != nullptr ) {
        s_flashesFor = radar;
        replaceRadar( radar, nullptr );
    }
}

// The radar's pictures, asked for by its part (WeatherPages) alone and not with the updates: they are old within minutes.
static void updateRadar()
{
    static int s_shownPercent = -1;
    if ( s_internet.isRunning() ) {
        takeRadar();
    }
    if ( s_internet.isRunning() && s_internet.asksRadar() && s_internet.radarPercent() != s_shownPercent ) {
        s_shownPercent = s_internet.radarPercent();
        ESP_LOGI( TAG, "Radar: %d %%", s_shownPercent );
        char percent[16];
        snprintf( percent, sizeof( percent ), Language::text( Language::PercentFmt ), s_shownPercent );
        char note[40];
        const Language::Text doing = s_internet.progress().step == Internet::JoinStep ? Language::RadarJoining
                                     : s_radar != nullptr && s_radar == s_flashesFor   ? Language::RadarLightning
                                                                                       : Language::RadarAsking;
        snprintf( note, sizeof( note ), "%s %s", Language::text( doing ), percent );
        s_display.setRadar( s_radar, note );
    }
    // The wish waits for a running update's end.
    if ( s_settings.value( Settings::InternetOn ) == 0 || s_internet.isRunning() || s_portal.isRunning() ) {
        return;
    }
    const int frames = s_display.takeRadarWish();
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_scene ) {
        return;
    }
#endif
    if ( frames == 0 ) {
        return;
    }
    Internet::Question question = {};
    question.radarFrames = frames;
    question.latitude = Weather::tenths( s_settings.value( Settings::Latitude ) / 1e6 );
    question.longitude = Weather::tenths( s_settings.value( Settings::Longitude ) / 1e6 );
    question.now = rtcUnixTime();
    // The wearer waits: the last network's channel first, and all of them at once if it is not there.
    question.channels = s_channels;
    question.channels.scannedAt = 0;
    question.weakestSignal = -127;
    const esp_err_t err = s_internet.start( question );
    ESP_LOGI( TAG, "Radar, %d pictures: %s", frames, esp_err_to_name( err ) );
    s_shownPercent = -1;
    s_flashesFor = nullptr;
}

static void applyRadar( const Internet::Outcome &outcome )
{
    const char *note = outcome.result >= Internet::NoNetwork ? failureText( outcome.result ) : nullptr;
    takeRadar();
    // Not when the pictures have been replaced or dropped since, as after a move.
    if ( outcome.flashes != nullptr && s_radar != nullptr && s_radar == s_flashesFor ) {
        s_display.addFlashes( *s_radar, outcome.flashes );
    }
    heap_caps_free( outcome.flashes );
    s_display.setRadar( s_radar, note );
    s_channels = outcome.channels;
    EventLog::Entry entry = {};
    entry.type = EventLog::Internet;
    entry.code = outcome.result;
    entry.duration = static_cast<uint16_t>( outcome.totalMs < 65535 ? outcome.totalMs : 65535 );
    entry.wakes = static_cast<uint16_t>( outcome.joinedMs < 65535 ? outcome.joinedMs : 65535 );
    entry.touches = 3;
    logEvent( entry, s_pmuReady );
}

// The pages point at the list: a new one goes into the same memory, with the display locked.
template <typename List> static void takeList( List *list, List *&kept )
{
    if ( list == nullptr ) {
        return;
    }
    const bool locked = s_displayOn && bsp_display_lock( 1000 );
    if ( locked || !s_displayOn ) {
        if ( kept == nullptr ) {
            kept = list;
            list = nullptr;
        } else {
            *kept = *list;
        }
    }
    if ( locked ) {
        bsp_display_unlock();
    }
    if ( locked || !s_displayOn ) {
        WeatherStore::save( *kept );
    }
    heap_caps_free( list );
    showWeather();
}

// Applies an update's outcome and writes it to the event log; true when the time or the UTC offset
// changed. Needs the settings loaded.
static bool applySync( const Internet::Outcome &outcome )
{
    bool changed = false;
    if ( outcome.timeValid ) {
        changed = setClock( outcome.unixMs, outcome.atTimerUs, true );
    }
    takeList( outcome.fm, s_fm );
    takeList( outcome.shortWave, s_short );
    const int64_t now = rtcUnixTime();
    if ( outcome.offsetValid && now != 0 && SyncRules::changesOffset( homeZone(), now, outcome.offsetMinutes ) ) {
        ESP_LOGI( TAG, "UTC offset from the internet: %d min", outcome.offsetMinutes );
        s_settings.setValue( Settings::UtcOffset, outcome.offsetMinutes );
        changed = true;
    }
    if ( now != 0 && ( outcome.weatherValid || outcome.seaValid || outcome.airValid || outcome.tideValid || outcome.stationValid[Passes::Iss] || outcome.stationValid[Passes::Tiangong] || outcome.sunValid || outcome.magneticValid ||
                       outcome.quakesValid || outcome.asteroidsValid || outcome.launchesValid || outcome.cometValid ) ) {
        // The pages draw from it in the LVGL task.
        const bool locked = s_displayOn && bsp_display_lock( 1000 );
        if ( locked || !s_displayOn ) {
            if ( outcome.weatherValid ) {
                s_weather = outcome.weather;
                s_weather.takenAt = now;
            }
            if ( outcome.seeingValid ) {
                s_tonight.seeing = outcome.seeing;
                s_tonight.seeing.takenAt = now;
            }
            if ( outcome.seaValid ) {
                s_sea = outcome.sea;
                s_sea.takenAt = now;
            }
            if ( outcome.airValid ) {
                s_air = outcome.air;
                s_air.takenAt = now;
            }
            if ( outcome.tideValid ) {
                s_tide = outcome.tide;
                s_tide.takenAt = now;
            }
            for ( int i = 0; i < Passes::StationCount; ++i ) {
                if ( outcome.stationValid[i] ) {
                    s_stations[i] = outcome.stations[i];
                }
            }
            if ( outcome.sunValid ) {
                s_sun = outcome.sun;
            }
            if ( outcome.magneticValid ) {
                s_magnetic = outcome.magnetic;
            }
            if ( outcome.quakesValid ) {
                s_quakes = outcome.quakes;
            }
            if ( outcome.asteroidsValid ) {
                s_asteroids = outcome.asteroids;
            }
            if ( outcome.launchesValid ) {
                s_launches = outcome.launches;
            }
            if ( outcome.cometValid ) {
                s_comet = outcome.comet;
            }
        }
        if ( locked ) {
            bsp_display_unlock();
        }
        if ( outcome.weatherValid ) {
            WeatherStore::save( s_weather );
        }
        if ( outcome.seeingValid ) {
            WeatherStore::save( s_tonight.seeing );
        }
        if ( outcome.seaValid ) {
            WeatherStore::save( s_sea );
        }
        if ( outcome.airValid ) {
            WeatherStore::save( s_air );
        }
        if ( outcome.tideValid ) {
            WeatherStore::save( s_tide );
        }
        for ( int i = 0; i < Passes::StationCount; ++i ) {
            if ( outcome.stationValid[i] ) {
                WeatherStore::save( s_stations[i], i );
            }
        }
        if ( outcome.sunValid ) {
            WeatherStore::save( s_sun );
        }
        if ( outcome.magneticValid ) {
            WeatherStore::save( s_magnetic );
        }
        if ( outcome.quakesValid ) {
            WeatherStore::save( s_quakes );
        }
        if ( outcome.asteroidsValid ) {
            WeatherStore::save( s_asteroids );
        }
        if ( outcome.launchesValid ) {
            WeatherStore::save( s_launches );
        }
        if ( outcome.cometValid ) {
            WeatherStore::save( s_comet );
        }
        showWeather();
    }
    // An update that never ended brings none.
    if ( outcome.totalMs != 0 ) {
        const bool moved = memcmp( s_channels.of, outcome.channels.of, sizeof( s_channels.of ) ) != 0 || s_channels.last != outcome.channels.last;
        s_channels = outcome.channels;
        if ( moved ) {
            WeatherStore::save( s_channels );
        }
    }
    const bool good = outcome.result == Internet::Ok;
    SyncRules::tried( s_sync, now, good, outcome.result == Internet::NoNetwork );
    s_settings.setValue( Settings::SyncResult, outcome.result );
    s_settings.setValue( good ? Settings::SyncMinute : Settings::SyncTriedMinute, static_cast<int>( now / 60 ) );
    s_settings.save();
    EventLog::Entry entry = {};
    entry.type = EventLog::Internet;
    entry.code = outcome.result;
    entry.duration = static_cast<uint16_t>( outcome.totalMs < 65535 ? outcome.totalMs : 65535 );
    entry.wakes = static_cast<uint16_t>( outcome.joinedMs < 65535 ? outcome.joinedMs : 65535 );
    entry.touches = s_syncByHand ? 2 : 1;
    // The tries of a day outside would push all else out of the event log; the development mode's network log has them.
    if ( outcome.result != Internet::NoNetwork || s_syncByHand ) {
        logEvent( entry, s_pmuReady );
    }
    if ( s_settings.value( Settings::DevMode ) == 0 ) {
        return changed;
    }
    NetworkLog::Entry network = outcome.log;
    network.time = static_cast<uint32_t>( now );
    network.lastTime = network.time;
    network.tries = 1;
    network.totalMs = outcome.totalMs;
    network.result = outcome.result;
    network.flags |= s_syncByHand ? NetworkLog::ByHand : 0;
    // Read here: a minute wake has not.
    uint16_t millivolts = 0;
    bool vbusGood = false;
    if ( s_pmuReady ) {
        s_pmu.readBattery( millivolts, network.batteryFirst, vbusGood );
    }
    network.batteryLast = network.batteryFirst;
    WeatherStore::log( network );
    return changed;
}

static void restartOnKey();

// An update while the display is off, if one is due: waits for its end. A press of PWR ends it and
// restarts into active mode. True when the time or the UTC offset changed. `percent` -1: unknown.
static bool syncIfDue( int percent, bool usb, bool settingsLoaded )
{
    // `on` first: it saves the minute wakes a read of the RTC. One still ending is not started again.
    if ( !s_sync.on || s_internet.isRunning() || ( !usb && percent < s_syncMinPercent ) ||
         !SyncRules::due( s_sync, rtcUnixTime() ) ) {
        return false;
    }
    if ( !settingsLoaded ) {
        s_settings.load();
        s_worldClock.load();
    }
    s_deepSleep.leaveOutThisWake();
    startSync( false, usb );
    int pressedMs = 0;
    // The update ends by itself well before this.
    for ( int elapsedMs = 0; s_internet.isRunning() && elapsedMs < 50000; elapsedMs += 20 ) {
        pressedMs = gpio_get_level( s_powerKeyGpio ) == 1 ? pressedMs + 20 : 0;
        if ( pressedMs >= 40 ) {
            s_internet.abandon();
            restartOnKey();
        }
        vTaskDelay( pdMS_TO_TICKS( 20 ) );
    }
    s_internet.abandon();
    if ( const Internet::Outcome *outcome = s_internet.take() ) {
        return applySync( *outcome );
    }
    Internet::Outcome failed = {};
    failed.result = Internet::Failed;
    return applySync( failed );
}

// Set by applyPortalData when the page changed the language: the watch restarts once the portal
// has stopped, so that every page is built in it.
static bool s_languageChanged = false;

// Today's local day (days since 1970-01-01) for a counter's saved day: the browser's time when
// the page sent it, else the RTC's; 0 when neither is known.
static int localDayNow( const Portal::Received &received )
{
    int64_t utc = 0;
    if ( received.timeValid ) {
        utc = received.unixMs / 1000;
    } else {
        Rtc::DateTime time = {};
        bool stopped = false;
        if ( s_rtc.read( time, stopped ) == ESP_OK && !stopped && time.month != 0 ) {
            utc = unixTime( time );
        }
    }
    return utc > 0 ? static_cast<int>( ( utc + s_settings.value( Settings::UtcOffset ) * 60 ) / 86400 ) : 0;
}

static void applyPortalData( const Portal::Received &received )
{
    const int language = s_settings.value( Settings::Language );
    for ( int i = 0; i < Settings::ItemCount; ++i ) {
        const Settings::Item item = static_cast<Settings::Item>( i );
        if ( received.valueValid[i] && !s_settings.setValue( item, received.values[i] ) ) {
            ESP_LOGW( TAG, "Setup page: value %d refused for setting %d", received.values[i], i );
        }
    }
    s_settings.save();
    s_display.refreshSettings();
    s_languageChanged = s_settings.value( Settings::Language ) != language;
    s_faceTableStale = true;  // the start of the Hijri day
    if ( received.alarmsValid ) {
        s_alarms = received.alarms;
        AlarmStore::save( s_alarms );
        s_alarmsChanged = true;
        // New definitions (their places may have moved) wait for their next due time.
        for ( int i = 0; i < Alarms::MaxAlarms; ++i ) {
            storeHandled( i, s_rtcNow );
        }
    }
    if ( received.countersValid ) {
        s_dayCounters.set( received.counters, received.counterCount, localDayNow( received ) );
        s_display.setCounters( s_dayCounters );
        s_faceTableStale = true;
    }
    if ( received.citiesValid ) {
        s_worldClock.set( received.cities, received.cityCount, received.homeZoneName );
        s_display.setCities( s_worldClock );
        s_faceTableStale = true;
    }
    if ( received.facesValid ) {
        s_facePages = received.faces;
        FaceStore::save( s_facePages );
        s_faceTableStale = true;  // the meteor showers' icon
        // "Show on the watch": that page, on the face tile (setPages shows the page set here).
        if ( received.faceShow >= 0 && received.faceShow < s_facePages.count ) {
            s_settings.setValue( Settings::FaceStyle, received.faceShow );
        }
        s_display.setPages( s_facePages );
        if ( received.faceShow >= 0 ) {
            s_display.showFaceTile();
        }
    }
    if ( received.placeValid ) {
        s_worldClock.setHomePlace( received.place );
    }
    showSetupInfo();
    if ( received.timeValid ) {
        setClock( received.unixMs, received.atTimerUs, false );
    }
    refreshSync();
}

// Setup page taps, data from the browser and the portal timeout. Returns true while the portal
// runs, which keeps active mode on.
static bool servicePortal( bool everySecond )
{
    int requests = s_display.takeRequests();
#if CONFIG_WATCH_DEV_LOGGING
    requests |= s_hostRequests;
    s_hostRequests = 0;
#endif
    if ( s_portal.takeCycleDelete() ) {
        s_display.deleteCycleData();
        s_faceTableStale = true;
    }
    if ( requests & Display::CycleChanged ) {
        s_faceTableStale = true;
    }
    if ( ( requests & Display::FactoryReset ) || s_portal.takeReset() ) {
        factoryReset();
    }
    if ( requests & Display::SaveSettings ) {
        s_settings.save();
    }
    if ( requests & Display::Restart ) {
        // A new language: every page is built again in it after the restart.
        ESP_LOGI( TAG, "Language changed: restart" );
        s_settings.save();
        restartWatch();
    }
    if ( requests & Display::TogglePortal ) {
        if ( s_portal.isRunning() ) {
            s_portal.stop();
        } else {
            s_portalWanted = true;
            s_internet.cancel();
        }
    }
    if ( s_portalWanted && !s_internet.isRunning() ) {
        s_portalWanted = false;
        CrashNote::work( CrashNote::Main, "portal" );
        s_portal.start( s_settings, s_worldClock, s_dayCounters, s_facePages, s_alarms, s_card );
        s_portalUsed = true;
    }
    if ( requests & Display::ToggleInternet ) {
        s_settings.next( Settings::InternetOn );
        s_settings.save();
        refreshSync();
        if ( !s_sync.on ) {
            s_internet.cancel();
        } else if ( syncWanted() ) {
            startSync( false, true );
        }
    }
    if ( requests & Display::UpdateNow ) {
        startSync( true, true );
    }
    if ( memcmp( &s_seen, &s_savedSeen, sizeof( s_seen ) ) != 0 ) {
        s_savedSeen = s_seen;
        WeatherStore::save( s_savedSeen );
    }
    // By itself only while USB keeps active mode on; otherwise after it (syncIfDue).
    if ( everySecond && s_usbPower && s_settings.value( Settings::UsbStayOn ) != 0 && SyncRules::due( s_sync, s_rtcNow ) ) {
        startSync( false, true );
    }
    const Internet::Outcome *outcome = s_internet.take();
    if ( outcome != nullptr && outcome->radarAsked ) {
        applyRadar( *outcome );
    } else if ( outcome != nullptr && applySync( *outcome ) ) {
        s_faceTableStale = true;
        s_alarmsChanged = true;  // planned again
        showSetupInfo();
    }
    updateRadar();
    if ( requests & Display::NewPassword ) {
        s_portal.newPassword();
    }
    EmergencyCard card = {};
    if ( s_portal.takeCard( card ) ) {
        if ( memcmp( &card, &s_card, sizeof( card ) ) != 0 ) {
            s_card = card;
            s_card.save();
            s_display.setCard( s_card );
            s_faceTableStale = true;  // the face's emergency text
            ESP_LOGI( TAG, "Setup page: emergency card %s", s_card.empty() ? "cleared" : "saved" );
        }
    }
    static Portal::Received received;  // too large for the stack
    if ( s_portal.takeReceived( received ) ) {
        applyPortalData( received );
        // "Show on the watch" keeps the portal on for the next change.
        if ( !received.keepRunning ) {
            // Let the browser receive its answer before the access point goes.
            vTaskDelay( pdMS_TO_TICKS( 500 ) );
            s_portal.stop();
            // The first update, and one after a failure, at once: a password is seen to be right now.
            if ( !s_languageChanged && syncWanted() ) {
                startSync( false, true );
            }
        }
        if ( s_languageChanged ) {
            ESP_LOGI( TAG, "Language changed: restart" );
            restartWatch();
        }
    }
    s_portal.setBattery( s_batteryPercent, s_usbPower );
    if ( s_portal.takeUpdated() ) {
        // The new image starts after a full restart (deep-sleep wakes skip the bootloader's check).
        ESP_LOGI( TAG, "Update written: restart" );
        vTaskDelay( pdMS_TO_TICKS( 1000 ) );
        s_portal.stop();
        restartWatch();
    }
    if ( s_portal.isRunning() && s_portal.idleSeconds() >= CONFIG_WATCH_SETUP_PORTAL_TIMEOUT_S ) {
        ESP_LOGI( TAG, "Setup portal timeout" );
        s_portal.stop();
    }
    if ( requests != 0 || everySecond ) {
        showSetup();
    }
    return s_portal.isRunning() || s_internet.isRunning();
}
#endif

// A PWR press that reached only the AXP2101: on a board without the key's pull-up resistor (R11,
// docs/hardware.md) GPIO10 stays low. Switches the internal pull-up on for good.
// `gpioSawPress`: GPIO10 rose since the last read; the AXP2101's flag then belongs to that press
// (a PWR press that mirrors the picture keeps active mode, so its flag is read afterwards).
static bool powerKeyMissed( bool &flagsCleared, bool gpioSawPress )
{
    bool shortPress = false;
    bool longPress = false;
    bool pressStart = false;
    if ( s_pmu.clearPowerKeyIrq( shortPress, longPress, pressStart ) != ESP_OK ) {
        return false;
    }
    // The first read only clears the flags left by the press that woke the watch. GPIO10 is read
    // after the AXP2101, so that a press starting between the two reads is not taken as missed.
    const bool missed = flagsCleared && pressStart && !gpioSawPress && gpio_get_level( s_powerKeyGpio ) == 0;
    flagsCleared = true;
    if ( missed && s_settings.value( Settings::PowerKeyPullUp ) == 0 ) {
        ESP_LOGW( TAG, "PWR press seen only by the AXP2101: internal pull-up on" );
        s_settings.setValue( Settings::PowerKeyPullUp, 1 );
        s_settings.save();
        s_deepSleep.setPowerKeyPullUp( true );
        s_powerKeyPullUpSwitched = true;
    }
    return missed;
}

// Active mode: the display shows the pages until the display timeout has passed since the
// start or the last touch, or until a new short PWR press (at its release). PWR held shows the
// power-off window; the press that woke the watch may still be held and counts for that only.
// Returns the EventLog::ActiveEnd code.
// The name shown while an alarm rings: the event and its offset, "Alarm", or the countdown.
static void alarmName( int which, char *text, int size )
{
    if ( which == s_countdownAlarm ) {
        snprintf( text, size, "%s", Language::text( Language::Timer ) );
        return;
    }
    const bool event = which >= 0 && which < s_alarms.count && s_alarms.alarms[which].kind == Alarms::SkyEvent;
    if ( !event ) {
        snprintf( text, size, "%s", Language::text( Language::AlarmTitle ) );
        return;
    }
    const Alarms::Definition &alarm = s_alarms.alarms[which];
    if ( alarm.offsetMinutes == 0 ) {
        snprintf( text, size, "%s", Language::alarmEvent( alarm.event ) );
    } else {
        snprintf( text, size, "%s %+d", Language::alarmEvent( alarm.event ), alarm.offsetMinutes );
    }
}

static void startRinging( int which )
{
    char name[40];
    alarmName( which, name, sizeof( name ) );
    const int64_t local = s_rtcNow + static_cast<int64_t>( Zones::offsetAt( homeZone(), s_rtcNow ) ) * 60;
    char time[8];
    snprintf( time, sizeof( time ), "%02d:%02d", static_cast<int>( local / 3600 % 24 ), static_cast<int>( local / 60 % 60 ) );
    s_display.showAlarm( name, time );
    s_ringing = s_ringer.start();
    s_ringWhich = which;
    s_ringStartUs = esp_timer_get_time();
    ESP_LOGI( TAG, "Alarm %d rings: %s, at %lld (due %lld)", which, name, static_cast<long long>( s_rtcNow ),
              static_cast<long long>( which >= 0 && which < s_dueCount ? s_handled[which] : 0 ) );
}

static void stopRinging( EventLog::AlarmEnd end )
{
    s_ringer.stop();
    s_display.hideAlarm();
    EventLog::Entry entry = {};
    entry.type = EventLog::Alarm;
    entry.code = static_cast<uint8_t>( s_ringWhich < 0 ? 0 : s_ringWhich );
    entry.touches = end;
    entry.duration = static_cast<uint16_t>( ( esp_timer_get_time() - s_ringStartUs ) / 1000000 );
    logEvent( entry, s_pmuReady );
    ESP_LOGI( TAG, "Alarm %d ended (%d) after %u s, heap min %u", s_ringWhich, end, entry.duration,
              static_cast<unsigned>( heap_caps_get_minimum_free_size( MALLOC_CAP_INTERNAL ) ) );
    s_ringing = false;
    s_ringWhich = -1;
}

// FNV-1a.
static uint32_t fnv( uint32_t hash, const void *data, int size )
{
    const uint8_t *bytes = static_cast<const uint8_t *>( data );
    for ( int i = 0; i < size; ++i ) {
        hash = ( hash ^ bytes[i] ) * 16777619u;
    }
    return hash;
}

static uint32_t handledCheck()
{
    return fnv( 2166136261u, s_handled, sizeof( s_handled ) ) ^ 0x51A4A1A5u;
}

// After a power-on RTC_NOINIT memory holds noise.
static void checkHandled()
{
    if ( s_handledCheck != handledCheck() ) {
        memset( s_handled, 0, sizeof( s_handled ) );
        s_handledCheck = handledCheck();
    }
}

static void storeHandled( int which, int64_t due )
{
    s_handled[which] = due;
    s_handledCheck = handledCheck();
}

static Alarms::Place alarmPlace()
{
    Alarms::Place place = {};
    place.observer = { s_settings.value( Settings::Latitude ) / 1e6, s_settings.value( Settings::Longitude ) / 1e6 };
    place.zone = homeZone();
    place.ishaAngle = s_settings.value( Settings::IshaAngle );
    return place;
}

// The due times, computed again when the place or the definitions changed, the clock went back,
// or a day passed (an event not found within the days searched); the countdown every second.
static void planAlarms( bool force )
{
    if ( s_rtcNow == 0 ) {
        return;
    }
    const Alarms::Place place = alarmPlace();
    const uint32_t key = fnv( Alarms::placeKey( place ), &s_alarms, sizeof( s_alarms ) );
    if ( force || key != s_plan.key || s_rtcNow < s_plan.computedAt || s_rtcNow - s_plan.computedAt >= 86400 ) {
        const int64_t start = esp_timer_get_time();
        const bool located = place.observer.latitude != 0 || place.observer.longitude != 0;
        s_plan.anyOn = false;
        for ( int i = 0; i < Alarms::MaxAlarms; ++i ) {
            s_plan.due[i] = 0;
            if ( i >= s_alarms.count || !s_alarms.alarms[i].on ) {
                continue;
            }
            s_plan.anyOn = true;
            if ( s_alarms.alarms[i].kind == Alarms::SkyEvent && !located ) {
                continue;
            }
            s_plan.due[i] = Alarms::next( s_alarms.alarms[i], Alarms::planFrom( s_rtcNow, s_handled[i] ), place );
        }
        s_plan.key = key;
        s_plan.computedAt = s_rtcNow;
        ESP_LOGI( TAG, "Alarms planned in %d ms: %lld %lld %lld %lld", static_cast<int>( ( esp_timer_get_time() - start ) / 1000 ),
                  static_cast<long long>( s_plan.due[0] ), static_cast<long long>( s_plan.due[1] ),
                  static_cast<long long>( s_plan.due[2] ), static_cast<long long>( s_plan.due[3] ) );
    }
    int64_t endMs = 0;
    bool stopwatch = false;
    if ( s_display.timers( endMs, stopwatch ) ) {
        s_timerRunning = stopwatch || endMs > 0;
        const int64_t end = endMs > 0 ? ( endMs + 999 ) / 1000 : 0;
        s_plan.due[s_countdownAlarm] = end == s_handled[s_countdownAlarm] ? 0 : end;
    }
}

static void logSkipped( int which )
{
    EventLog::Entry entry = {};
    entry.type = EventLog::Alarm;
    entry.code = static_cast<uint8_t>( which );
    entry.touches = EventLog::AlarmSkipped;
    logEvent( entry, s_pmuReady );
    ESP_LOGI( TAG, "Alarm %d skipped: more than %d s late", which, Alarms::LateSeconds );
}

// Once a second in active mode: an alarm due now starts ringing (two in the same minute ring
// once), one found too late is skipped; a ringing one ends by itself.
static void serviceAlarms()
{
    if ( s_ringing ) {
        if ( s_display.alarmTapped() ) {
            stopRinging( EventLog::AlarmTapped );
        } else if ( !s_ringer.ringing() ) {
            stopRinging( EventLog::AlarmTimedOut );
        }
        return;
    }
    // A row of the clock page's alarms part switches its alarm on or off.
    int toggled = -1;
    if ( s_display.takeAlarmToggle( toggled ) && toggled < s_alarms.count ) {
        s_alarms.alarms[toggled].on = !s_alarms.alarms[toggled].on;
        // Switched on after its time today: it waits for the next one (Alarms::planFrom).
        storeHandled( toggled, s_rtcNow );
        AlarmStore::save( s_alarms );
        s_alarmsChanged = true;
        ESP_LOGI( TAG, "Alarm %d switched %s", toggled, s_alarms.alarms[toggled].on ? "on" : "off" );
    }
    planAlarms( s_alarmsChanged );
    s_alarmsChanged = false;
    s_display.setAlarms( s_alarms, s_plan.due );
    s_display.setAlarmIcons( alarmIcons() );
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_testDue != 0 && Alarms::check( s_testDue, s_rtcNow ) == Alarms::Ring ) {
        s_testDue = 0;
        startRinging( 0 );
        return;
    }
#endif
    int ring = -1;
    bool handled = false;
    for ( int i = 0; i < s_dueCount; ++i ) {
        const Alarms::Due due = Alarms::check( s_plan.due[i], s_rtcNow, s_handled[i] );
        if ( due == Alarms::Wait ) {
            continue;
        }
        storeHandled( i, s_plan.due[i] );
        handled = true;
        if ( due == Alarms::Ring && ring < 0 ) {
            ring = i;
        } else if ( due == Alarms::Skip ) {
            logSkipped( i );
        }
        if ( i == s_countdownAlarm ) {
            s_display.finishCountdown();
        } else if ( s_alarms.alarms[i].days == 0 ) {
            // A "once" alarm switches itself off.
            s_alarms.alarms[i].on = false;
            AlarmStore::save( s_alarms );
        }
    }
    // The sound first: planning the sky events again can take a few tenths of a second.
    if ( ring >= 0 ) {
        startRinging( ring );
    }
    if ( handled ) {
        planAlarms( true );
    }
}

// Active mode without the display: the RTC's time for the alarms, as updateDisplay() reads it.
static void readRtcNow()
{
    Rtc::DateTime time = {};
    bool oscillatorStopped = false;
    const bool read = s_rtc.read( time, oscillatorStopped ) == ESP_OK && !oscillatorStopped && time.month != 0;
    s_rtcNow = read ? unixTime( time ) : 0;
}

// An alarm on or the countdown running, as set now (s_plan is of the last planning).
static bool alarmOn()
{
    for ( int i = 0; i < s_alarms.count; ++i ) {
        if ( s_alarms.alarms[i].on ) {
            return true;
        }
    }
    int64_t endMs = 0;
    bool stopwatch = false;
    return s_display.timers( endMs, stopwatch ) && endMs > 0;
}

// runActiveMode's code for PWR held (EventLog::ActiveEnd).
static const int s_endPowerHold = 4;

static int runActiveMode()
{
    int lastLevel = gpio_get_level( s_powerKeyGpio );
    bool wakePress = lastLevel == 1;
    bool keyHeld = wakePress;
    int64_t keyDownUs = -s_wakePressLeadMs * 1000;
    bool powerOffShown = false;
    bool alarmLost = false;
    // An input, its pull left as it is: R8 holds the line high.
    gpio_set_direction( s_bootKeyGpio, GPIO_MODE_INPUT );
    uint32_t bootHeldMs = 0;
    bool bootUsed = false;  // the press stopped an alarm or was long: no step back at its release
    ESP_LOGI( TAG, "Active mode, display timeout %d s", s_settings.value( Settings::DisplayTimeout ) );
    s_timeoutLeft = 1000;
    CornerView::setTimeoutLeft( s_timeoutLeft );
    uint32_t activeMs = 0;
    int sinceUpdateMs = 1000;
    // The AXP2101's key flags are read after the first second (the waking press is over by then
    // or no longer starts) and then every 200 ms.
    uint32_t elapsedMs = 0;
    int sinceKeyFlagsMs = 0;
    bool keyFlagsCleared = false;
    bool gpioSawPress = false;
    uint32_t touchHeldMs = 0;
    while ( true ) {
        const bool secondTick = sinceUpdateMs >= 1000;
        [[maybe_unused]] const bool everySecond = s_displayOn && secondTick;
        if ( secondTick ) {
            if ( s_displayOn ) {
                updateDisplay();
            } else {
                // The display did not start: the alarms still ring (the sound needs no display).
                readRtcNow();
            }
            sinceUpdateMs = 0;
            CrashNote::alive();
#if CONFIG_WATCH_SETUP_PORTAL
            CrashNote::work( CrashNote::Main, s_portal.isRunning() ? "portal" : "active" );
#else
            CrashNote::work( CrashNote::Main, "active" );
#endif
        }
        // A tap ends a ringing at once; the start waits for the second's update.
        if ( secondTick || s_ringing ) {
            serviceAlarms();
        }
        if ( s_ringing ) {
            // No display timeout while an alarm rings.
            activeMs = 0;
        }
#if CONFIG_WATCH_SETUP_PORTAL
        if ( s_displayOn && servicePortal( everySecond ) ) {
            // The display stays on while the portal runs; the timeout counts again after it.
            activeMs = 0;
        }
#else
        const int requests = s_displayOn ? s_display.takeRequests() : 0;
        if ( requests & Display::FactoryReset ) {
            factoryReset();
        }
        if ( requests & Display::CycleChanged ) {
            s_faceTableStale = true;
        }
#endif
        const int level = gpio_get_level( s_powerKeyGpio );
        if ( level != lastLevel ) {
            lastLevel = level;
            gpioSawPress = gpioSawPress || level == 1;
            // During a held brightness drag the press mirrors the picture instead.
            const int axis = level == 1 && s_displayOn ? s_display.adjustAxis() : -1;
            if ( level == 1 && s_ringing ) {
                // PWR stops a ringing alarm; active mode goes on.
                stopRinging( EventLog::AlarmPowerKey );
                activeMs = 0;
            } else if ( axis >= 0 ) {
                s_display.toggleMirror( axis );
            } else if ( level == 1 ) {
                keyHeld = true;
                wakePress = false;
                keyDownUs = esp_timer_get_time();
            }
        }
        if ( keyHeld ) {
            const int heldMs = static_cast<int>( ( esp_timer_get_time() - keyDownUs ) / 1000 );
            const int showMs = wakePress ? s_wakePressShowMs : s_powerHoldShowMs;
            activeMs = 0;
            if ( level == 0 || s_ringing ) {
                // Released, or an alarm began to ring: it needs the screen.
                keyHeld = false;
                if ( powerOffShown ) {
                    powerOffShown = false;
                    s_display.hidePowerOff();
                    ESP_LOGI( TAG, "PWR released after %d ms: no power-off", heldMs );
                } else if ( !wakePress && !s_ringing ) {
                    s_deepSleep.addEvent( DeepSleep::Event::PowerKeyPressed );
                    ESP_LOGI( TAG, "PWR press: active mode ends" );
                    return 2;
                }
            } else if ( heldMs >= s_powerHoldOffMs ) {
                ESP_LOGI( TAG, "PWR held: power-off" );
                return s_endPowerHold;
            } else if ( heldMs >= showMs ) {
                if ( !powerOffShown ) {
                    powerOffShown = true;
                    alarmLost = alarmOn();
                }
                s_display.showPowerOff( ( heldMs - showMs ) * 1000 / ( s_powerHoldOffMs - showMs ), alarmLost );
            }
        }
        // BOOT: a short press steps back (Display::back), at the release so that a long press is
        // none; while an alarm rings, the press stops it at once like PWR.
        if ( gpio_get_level( s_bootKeyGpio ) == 0 ) {
            bootHeldMs += 20;
            if ( bootHeldMs == s_bootPressMs && s_ringing ) {
                stopRinging( EventLog::AlarmBootKey );
                activeMs = 0;
                bootUsed = true;
            } else if ( bootHeldMs == s_bootLongMs && !bootUsed ) {
                // Reserved (freeing background pages, later).
                ESP_LOGI( TAG, "BOOT long press" );
                activeMs = 0;
                bootUsed = true;
            }
        } else {
            if ( bootHeldMs >= s_bootPressMs && !bootUsed && s_displayOn ) {
                ESP_LOGI( TAG, "BOOT press" );
                s_display.back();
                activeMs = 0;
            }
            bootHeldMs = 0;
            bootUsed = false;
        }
        if ( elapsedMs >= 1000 && sinceKeyFlagsMs >= 200 ) {
            sinceKeyFlagsMs = 0;
            const bool missed = powerKeyMissed( keyFlagsCleared, gpioSawPress );
            gpioSawPress = gpio_get_level( s_powerKeyGpio ) == 1;
            if ( missed ) {
                const int axis = s_displayOn ? s_display.adjustAxis() : -1;
                if ( s_ringing ) {
                    stopRinging( EventLog::AlarmPowerKey );
                    activeMs = 0;
                } else if ( axis >= 0 ) {
                    s_display.toggleMirror( axis );
                } else {
                    s_deepSleep.addEvent( DeepSleep::Event::PowerKeyPressed );
                    ESP_LOGI( TAG, "PWR press (AXP2101): active mode ends" );
                    return 2;
                }
            }
        }
        uint32_t idleMs = activeMs;
        if ( s_displayOn ) {
            const uint32_t touchIdleMs = s_display.inactiveMs();
            if ( touchIdleMs < idleMs ) {
                idleMs = touchIdleMs;
            }
            // A press held this long is a stuck touch controller, not a finger: it would keep
            // active mode on until the battery runs flat.
            touchHeldMs = s_display.touchPressed() ? touchHeldMs + 20 : 0;
            if ( touchHeldMs >= s_touchStuckMs && !s_ringing ) {
                ESP_LOGW( TAG, "Touch held %u s: active mode ends", static_cast<unsigned>( touchHeldMs / 1000 ) );
                return 3;
            }
        }
        // The torch keeps active mode on until its own auto-off, the metronome up to 10 min after
        // the last tap on it; then active mode ends as at a timeout.
        const int toolLeft = s_displayOn ? s_display.toolSecondsLeft() : -1;
        if ( toolLeft == 0 ) {
            ESP_LOGI( TAG, "Torch or metronome auto-off: active mode ends" );
            return 1;
        }
        // So does the countdown's regatta sequence until its start, for its signals.
        if ( toolLeft > 0 || ( s_displayOn && s_display.regattaRunning() ) ) {
            activeMs = 0;
            idleMs = 0;
        }
        // Read every time: the settings page can change it.
        const uint32_t timeoutMs = s_settings.value( Settings::DisplayTimeout ) * 1000;
        if ( idleMs >= timeoutMs ) {
            ESP_LOGI( TAG, "Display timeout: active mode ends" );
            return 1;
        }
        // Full while an alarm, a tool or USB keep the display on (no idle time); while the setup
        // portal runs, its own timeout after the last browser request.
        s_timeoutLeft = static_cast<int>( ( timeoutMs - idleMs ) * 1000 / timeoutMs );
#if CONFIG_WATCH_SETUP_PORTAL
        if ( s_portal.isRunning() ) {
            const int portalLeft = CONFIG_WATCH_SETUP_PORTAL_TIMEOUT_S - s_portal.idleSeconds();
            s_timeoutLeft = portalLeft <= 0 ? 0 : portalLeft * 1000 / CONFIG_WATCH_SETUP_PORTAL_TIMEOUT_S;
        }
#endif
        CornerView::setTimeoutLeft( s_timeoutLeft );
#if CONFIG_WATCH_DEV_LOGGING
        if ( s_hostEndActive ) {
            s_hostEndActive = false;
            ESP_LOGI( TAG, "Host command: active mode ends" );
            return 1;
        }
#endif
        const bool stayOn = s_usbPower && s_settings.value( Settings::UsbStayOn ) != 0;
        if ( pollHostCommands() || stayOn ) {
            activeMs = 0;
        }
        // USB keeps active mode on: dimmed after the display timeout without a touch (less burn-in).
        if ( s_displayOn ) {
            s_display.setIdleDim( stayOn && s_display.inactiveMs() >= timeoutMs );
        }
#if CONFIG_WATCH_DEV_LOGGING
        int16_t mg[3] = {};
        if ( s_accelLog && s_motion.readLatest( mg ) == ESP_OK ) {
            printf( "ACC %lld %d %d %d\n", esp_timer_get_time() / 1000, mg[0], mg[1], mg[2] );
        }
#endif
        vTaskDelay( pdMS_TO_TICKS( 20 ) );
        activeMs += 20;
        sinceUpdateMs += 20;
        elapsedMs += 20;
        sinceKeyFlagsMs += 20;
    }
}

#if CONFIG_WATCH_SLEEP_SD_LINES_LOW
// Battery run R: the SD lines have 10k pull-ups to VCC3V3 and no card is fitted.
static const gpio_num_t s_sdLines[4] = { GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_3, GPIO_NUM_17 };

static void setSdLinesLow( bool low )
{
    for ( int i = 0; i < 4; ++i ) {
        if ( low ) {
            gpio_set_level( s_sdLines[i], 0 );
            gpio_set_direction( s_sdLines[i], GPIO_MODE_OUTPUT );
            gpio_hold_en( s_sdLines[i] );
        } else {
            gpio_hold_dis( s_sdLines[i] );
            gpio_reset_pin( s_sdLines[i] );
        }
    }
}
#endif

#if CONFIG_WATCH_SLEEP_ISOLATE_USB_PADS
// Battery run S: USB D- and D+ have no pull on the board and float while USB is unplugged.
static const gpio_num_t s_usbPads[2] = { GPIO_NUM_19, GPIO_NUM_20 };

static void isolateUsbPads( bool isolate )
{
    for ( int i = 0; i < 2; ++i ) {
        if ( isolate ) {
            rtc_gpio_isolate( s_usbPads[i] );
        } else {
            // Back to the digital pad, where the USB-Serial-JTAG PHY drives it again.
            rtc_gpio_hold_dis( s_usbPads[i] );
            rtc_gpio_deinit( s_usbPads[i] );
        }
    }
}
#endif

static void sleepNow()
{
#if CONFIG_WATCH_SLEEP_ISOLATE_USB_PADS
    ESP_LOGI( TAG, "USB pads isolated for deep sleep" );
    fflush( stdout );
    isolateUsbPads( true );
#endif
#if CONFIG_WATCH_SLEEP_SD_LINES_LOW
    setSdLinesLow( true );
    ESP_LOGI( TAG, "SD lines held low for deep sleep (calibration load)" );
#endif
#if CONFIG_WATCH_AXP_MEASURE_OFF_IN_SLEEP
    s_pmu.setMeasurement( false );
#endif
#if CONFIG_WATCH_SLEEP_AXP_SLEEP_MODE
    s_pmu.setSleepMode( true );
#endif
#if CONFIG_WATCH_SLEEP_DCDC1_MV > 0
    const esp_err_t dcdc1Err = s_pmu.setDcdc1Voltage( CONFIG_WATCH_SLEEP_DCDC1_MV );
    ESP_LOGI( TAG, "DCDC1 %d mV for deep sleep: %s", CONFIG_WATCH_SLEEP_DCDC1_MV, esp_err_to_name( dcdc1Err ) );
#endif
    s_peripherals.holdSleepLines();
    s_deepSleep.enter();
}

// Display-off state (docs/power.md, off mode): the AXP2101 cuts every rail except RTCLDO and the PWR
// key powers the watch on again. Battery-log builds keep deep sleep for their timer wake, and a
// failed power-off also ends in deep sleep.
static void powerOff( [[maybe_unused]] bool pmuReady, [[maybe_unused]] EventLog::PowerOffReason reason )
{
    s_raise.disarm( s_motion );
#if !CONFIG_WATCH_BATTERY_LOG
    EventLog::Entry entry = {};
    entry.type = EventLog::PowerOff;
    entry.code = reason;
    if ( s_alwaysOn.isActive() ) {
        entry.duration = static_cast<uint16_t>( s_alwaysOn.minutes() );
        entry.longestWakeMs = static_cast<uint16_t>( s_deepSleep.longestTimerWakeMs() );
        addRaiseCounts( entry );
    }
    logEvent( entry, pmuReady );
    RaiseWake::save( utcNow() );
    if ( pmuReady ) {
        uint16_t millivolts = 0;
        uint8_t percent = 0;
        bool vbusGood = false;
        s_pmu.readBattery( millivolts, percent, vbusGood );
        ESP_LOGI( TAG, "Powering off: battery %u mV, %u %%, VBUS %d", millivolts, percent, vbusGood );
        // The USB console loses its last lines unless they are flushed before the rails fall.
        fflush( stdout );
        vTaskDelay( pdMS_TO_TICKS( 100 ) );
        // A key still held would switch the AXP2101 on again (seen in the event log, docs/hardware.md);
        // held to the end, its own cut-off at 6 s comes first.
        for ( int i = 0; i < 500 && gpio_get_level( s_powerKeyGpio ) == 1; ++i ) {
            vTaskDelay( pdMS_TO_TICKS( 20 ) );
        }
        s_pmu.powerOff();
        ESP_LOGE( TAG, "Power-off failed; entering deep sleep" );
    }
#endif
    sleepNow();
}

// The power-off limit of the battery, for a reading taken without USB power. Battery-log runs
// may discharge the cell fully and never stop at the limit.
static bool batteryEmpty( uint16_t millivolts, uint8_t percent )
{
#if CONFIG_WATCH_BATTERY_LOG
    return false;
#else
    const bool empty = BatteryLimit::empty( millivolts, percent );
    if ( empty ) {
        ESP_LOGI( TAG, "Battery at the power-off limit: %u mV, %u %%", millivolts, percent );
    }
    return empty;
#endif
}

// Alarm pending: an alarm on or the countdown running keeps the watch from powering off.
static bool alarmPending()
{
    const int64_t countdown = s_plan.due[s_countdownAlarm];
    return s_plan.anyOn || ( countdown != 0 && countdown != s_handled[s_countdownAlarm] );
}

// The earliest due time, 0 when none.
static int64_t nextDue()
{
    int64_t next = 0;
    for ( int i = 0; i < s_dueCount; ++i ) {
        // A due time handled but not planned again (active mode without the display) is past.
        if ( s_plan.due[i] != 0 && s_plan.due[i] != s_handled[i] && ( next == 0 || s_plan.due[i] < next ) ) {
            next = s_plan.due[i];
        }
    }
    return next;
}

// To the pending sleep without a face, from active mode or always-on: a wake half a second later
// puts the panel to deep standby from a fresh start, as always-on's first drawing does.
static void enterPendingSleep( i2c_master_bus_handle_t bus )
{
    s_alwaysOn.end();
    s_raise.disarm( s_motion );
    s_peripherals.sleepTouch( bus );
    s_wakePurpose = WakePanelOff;
    ESP_LOGI( TAG, "Alarm pending: sleeping without the face" );
    Panel::holdPins();
    s_peripherals.holdSleepLines();
    s_deepSleep.enter( 500 * 1000 );
}

// A timer wake of the pending sleep: the panel to deep standby (the first one), the battery,
// then sleep again, or return so that active mode starts for the due alarm.
static void pendingTick( i2c_master_bus_handle_t bus, bool pmuReady )
{
    if ( s_wakePurpose == WakePanelOff ) {
        Panel panel;
        if ( panel.open() ) {
            panel.sleep();
        }
        if ( pmuReady ) {
            s_pmu.setPanelPower( false );
        }
        s_wakePurpose = WakeAlarm;
    }
    if ( pmuReady ) {
        uint16_t millivolts = 0;
        uint8_t percent = 0;
        bool vbusGood = false;
        if ( s_pmu.readBattery( millivolts, percent, vbusGood ) == ESP_OK && !vbusGood &&
             BatteryLimit::atFloor( millivolts, percent ) ) {
            powerOff( pmuReady, EventLog::BatteryLimit );
        }
    }
    Rtc::DateTime time = {};
    bool oscillatorStopped = false;
    const bool timeRead = s_rtc.init( bus ) == ESP_OK && s_rtc.read( time, oscillatorStopped ) == ESP_OK &&
                          !oscillatorStopped;
    // Without the time nothing can be scheduled: check again in an hour.
    const int64_t seconds = timeRead ? Alarms::sleepBefore( nextDue(), unixTime( time ) ) : 3600;
    if ( seconds == 0 ) {
        ESP_LOGI( TAG, "Alarm due: active mode" );
        return;
    }
    Panel::holdPins();
    s_peripherals.holdSleepLines();
    s_deepSleep.enter( static_cast<uint64_t>( seconds ) * 1000000 );
}

#if CONFIG_WATCH_SETUP_PORTAL
// PWR pressed while the watch worked with the display off: a restart into active mode through the
// shortest deep sleep, which app_main takes for a PWR wake. It ends the radio with everything it
// holds, and active mode starts as always. The sleep waits for the key's release.
static void restartOnKey()
{
    ESP_LOGI( TAG, "PWR press during an internet update: active mode" );
    s_syncKeyPressed = true;
    Panel::holdPins();
    s_peripherals.holdSleepLines();
    s_deepSleep.enter( 1000 );
}
#endif

// Always-on: sleeps until the next tick or the end of a look, or until Raise's INT1 wake. Motion
// does not wake while the face shows for a look.
[[noreturn]] static void sleepAlwaysOn()
{
    const int64_t nowUs = systemUs();
    const int64_t untilUs = s_lookEndUs != 0 && s_lookEndUs < s_nextTickUs ? s_lookEndUs : s_nextTickUs;
    const uint64_t sleepUs = untilUs - nowUs > 1000 ? static_cast<uint64_t>( untilUs - nowUs ) : 1000;
    const int level = s_lookEndUs == 0 ? s_raise.prepareSleep( s_motion ) : -1;
    Panel::holdPins();
    s_peripherals.holdSleepLines( level >= 0 );
    s_deepSleep.enter( sleepUs, level >= 0 ? RaiseWake::IntGpio : -1, level );
}

// Dark mode: the panel to deep standby, as the pending sleep does.
static void darkenScreen( bool pmuReady )
{
    if ( !s_screenOn ) {
        return;
    }
    Panel panel;
    if ( panel.open() ) {
        panel.sleep();
    }
    if ( pmuReady ) {
        s_pmu.setPanelPower( false );
    }
    s_alwaysOn.panelSlept();
    s_screenOn = false;
}

// Dark mode: the panel's power and its reset line, held through the sleep, for a look's face.
static void lightScreen( bool pmuReady )
{
    if ( s_screenOn ) {
        return;
    }
    if ( pmuReady ) {
        s_pmu.setPanelPower( true );
    }
    s_peripherals.releaseSleepLines();
    s_screenOn = true;
}

// Always-on timer or motion wake: redraw the face and sleep until the next minute; nothing else
// starts. In the dark mode the face shows only for a look. Returns when active mode must start.
// A battery-log build with the face also records the battery here when a sample is due.
static void alwaysOnTick( i2c_master_bus_handle_t bus, bool pmuReady, bool motionWake )
{
    // Without the device the readings fail, which the motion check counts as no motion.
    s_motion.init( bus );
    bool look = false;
    if ( motionWake ) {
        look = s_raise.wake( s_motion ) == RaiseWake::Look;
        if ( !look ) {
            sleepAlwaysOn();
        }
        s_lookEndUs = systemUs() + s_lookSeconds * 1000000LL;
    } else {
        // A wake a little early counts, so that no sleep of a few ms follows.
        const int64_t nowUs = systemUs() + 50 * 1000;
        if ( s_lookEndUs != 0 && nowUs >= s_lookEndUs ) {
            s_lookEndUs = 0;
        } else if ( nowUs < s_nextTickUs ) {
            // Woken early (the timer's drift): nothing to draw yet.
            sleepAlwaysOn();
        }
    }
    const bool dark = s_darkMode && s_lookEndUs == 0;

    Rtc::DateTime time = {};
    bool oscillatorStopped = false;
    const bool timeRead = s_rtc.init( bus ) == ESP_OK && s_rtc.read( time, oscillatorStopped ) == ESP_OK;
    // For the battery gauge; at the power-off limit (and not charging) the watch switches off.
    int batteryPercent = -1;
    bool charging = false;
    [[maybe_unused]] bool usb = false;
    if ( pmuReady ) {
        uint16_t millivolts = 0;
        uint8_t percent = 0;
        bool vbusGood = false;
        if ( s_pmu.readBattery( millivolts, percent, vbusGood ) == ESP_OK ) {
            batteryPercent = percent;
            usb = vbusGood;
            if ( !vbusGood && batteryEmpty( millivolts, percent ) ) {
                // Below 10 % the face goes; with an alarm pending the watch sleeps on to the floor.
                if ( alarmPending() && !BatteryLimit::atFloor( millivolts, percent ) ) {
                    enterPendingSleep( bus );
                }
                powerOff( pmuReady, EventLog::BatteryLimit );
            }
            charging = vbusGood && s_pmu.charging();
            if ( timeRead ) {
                trackUnplugged( vbusGood, unixTime( time ), false );
            }
        }
    }
    // An alarm due within seconds: active mode rings it (app_main goes on from here).
    const int64_t due = nextDue();
    if ( timeRead && !oscillatorStopped && due != 0 && Alarms::sleepBefore( due, unixTime( time ) ) == 0 ) {
        ESP_LOGI( TAG, "Alarm due: always-on ends" );
        return;
    }
    const int offsetMinutes = Zones::offsetAt( s_alwaysOnZone, unixTime( time ) );
    // Before the face, so that its timeout gauge shows the time left after this check.
#if CONFIG_WATCH_MOTION_LOG
    s_motion.recordLog();
#endif
    if ( s_motion.checkDue() ) {
        s_raise.disarm( s_motion );
    }
    // A look is a motion, whatever the check's two readings say.
    const bool stillLong = s_motion.stillTooLong() && !look;
    uint64_t sleepUs = CONFIG_WATCH_MOTION_CHECK_MIN * 60ULL * 1000000;
    if ( dark ) {
        darkenScreen( pmuReady );
    } else {
        lightScreen( pmuReady );
        if ( s_alwaysOn.minutes() == 0 ) {
            s_deepSleep.leaveOutThisWake();
        }
        sleepUs = s_alwaysOn.update( Rtc::addMinutes( time, offsetMinutes ), unixTime( time ), timeRead,
                                     !oscillatorStopped, batteryPercent, charging, s_motion.offShareLeft(),
                                     s_lookEndUs != 0 ? s_lookBrightness : 0 );
    }
    const bool still = sleepUs != 0 && stillLong;
    if ( pmuReady ) {
        s_batteryLog.recordIfDue( s_pmu );
    }
    if ( sleepUs == 0 || still ) {
        // No motion for the set time (or the panel or the RTC failed).
        if ( alarmPending() ) {
            enterPendingSleep( bus );
        }
        powerOff( pmuReady, still ? EventLog::NoMotion : EventLog::FaceFailed );
    }
    // Not past the next due time (a stopped oscillator's time cannot shorten it: a sleep of 0
    // would arm no timer at all).
    if ( due != 0 && timeRead && !oscillatorStopped ) {
        const uint64_t dueUs = static_cast<uint64_t>( Alarms::sleepBefore( due, unixTime( time ) ) ) * 1000000;
        if ( dueUs > 0 && dueUs < sleepUs ) {
            sleepUs = dueUs;
        }
    }
    if ( s_alwaysOnDevMode && !s_darkMode && s_lookEndUs == 0 && s_alwaysOn.minutes() % s_statusEveryMinutes == 0 ) {
        EventLog::Entry entry = {};
        entry.type = EventLog::AlwaysOnStatus;
        entry.duration = static_cast<uint16_t>( s_alwaysOn.minutes() );
        entry.longestWakeMs = static_cast<uint16_t>( s_deepSleep.longestTimerWakeMs() );
        addRaiseCounts( entry );
        logEvent( entry, pmuReady );
    }
    s_nextTickUs = systemUs() + static_cast<int64_t>( sleepUs );
#if CONFIG_WATCH_SETUP_PORTAL
    // The face is drawn: the rest of its minute is free, unless an alarm needs it. A look goes first.
    const bool alarmSoon = due != 0 && sleepUs < 60 * 1000000ULL;
    if ( s_lookEndUs == 0 && !alarmSoon && syncIfDue( batteryPercent, usb, false ) ) {
        s_alwaysOnZone = homeZone();
        s_rtcNow = rtcUnixTime();
        AlarmStore::load( s_alarms );
        planAlarms( true );
        s_nextTickUs = 0;  // the face again, in the new time
    }
#endif
    sleepAlwaysOn();
}

// End of active mode: the always-on face follows. Its first drawing is done by a timer wake
// half a second later, the same path as every minute.
[[maybe_unused]] static void enterAlwaysOn( i2c_master_bus_handle_t bus, bool pmuReady )
{
    const int raise = s_settings.value( Settings::RaiseWake );
    const bool faceOff = s_settings.value( Settings::AlwaysOnFace ) == 0;
    if ( !s_displayOn || ( faceOff && raise == 0 ) || s_hostNoFace ) {
#if CONFIG_WATCH_SETUP_PORTAL
        // Off, the watch never wakes by itself: a due update goes before it, the screen dark.
        if ( s_sync.on ) {
            s_display.darken();
            if ( syncIfDue( s_batteryPercent, s_usbPower, true ) ) {
                s_rtcNow = rtcUnixTime();
                planAlarms( true );
            }
        }
#endif
        if ( alarmPending() ) {
            enterPendingSleep( bus );
        }
        powerOff( pmuReady, EventLog::AlwaysOnDisabled );
    }
    if ( pmuReady ) {
        uint16_t millivolts = 0;
        uint8_t percent = 0;
        bool vbusGood = false;
        if ( s_pmu.readBattery( millivolts, percent, vbusGood ) == ESP_OK && !vbusGood &&
             batteryEmpty( millivolts, percent ) ) {
            if ( alarmPending() && !BatteryLimit::atFloor( millivolts, percent ) ) {
                enterPendingSleep( bus );
            }
            powerOff( pmuReady, EventLog::BatteryLimit );
        }
    }
    s_wakePurpose = WakeAlwaysOn;
    s_peripherals.sleepTouch( bus );
    fillLook( s_settings.value( Settings::FaceStyle ) );
    s_alwaysOn.begin( s_look );
    s_deepSleep.clearLongestTimerWake();
    s_alwaysOnDevMode = s_settings.value( Settings::DevMode ) != 0;
    s_motion.restart( s_settings.value( Settings::AutoOff ) );
    s_alwaysOnZone = homeZone();
    s_raise.begin( raise, s_settings.value( Settings::Mirror ) == 3 );
    s_darkMode = faceOff;
    s_screenOn = true;
    s_lookEndUs = 0;
    s_nextTickUs = 0;
    s_lookSeconds = s_settings.value( Settings::DisplayTimeout );
    s_lookBrightness = s_settings.value( Settings::Brightness );
    Panel::holdPins();
    s_peripherals.holdSleepLines();
    s_deepSleep.enter( 500 * 1000 );
}

#if CONFIG_WATCH_SOUND_TEST
// The speaker validator (docs/hardware.md, "Speaker and alarm sound"): steady states of 15 s
// each, their number on the screen, for battery current readings with the meter and loudness
// readings with a phone's dB meter. Battery only: USB would power the board.
static lv_obj_t *s_testLabel = nullptr;
static const int s_stepMs = 15000;

static void showTestStep( const char *text )
{
    ESP_LOGI( TAG, "Sound test: %s", text );
    if ( !bsp_display_lock( 1000 ) ) {
        return;
    }
    if ( s_testLabel == nullptr ) {
        s_testLabel = lv_label_create( lv_layer_top() );
        lv_obj_set_style_text_font( s_testLabel, &jetbrains_mono_48, 0 );
        lv_obj_set_style_text_color( s_testLabel, lv_color_white(), 0 );
        lv_obj_set_style_bg_color( s_testLabel, lv_color_black(), 0 );
        lv_obj_set_style_bg_opa( s_testLabel, LV_OPA_COVER, 0 );
        lv_obj_set_style_pad_all( s_testLabel, 12, 0 );
    }
    lv_label_set_text( s_testLabel, text );
    lv_obj_center( s_testLabel );
    bsp_display_unlock();
}

static void testTone( Sound &sound, const char *text, int frequency, int volume, bool square )
{
    showTestStep( text );
    sound.setVolume( volume );
    sound.tone( frequency, s_stepMs, square );
}

#if CONFIG_WATCH_SOUND_TEST_SWEEP
// The speaker's response: tones from 500 to 4000 Hz in 100 Hz steps of 3 s at -12 dB, twice,
// the watch turned by 90 degrees between the passes (one position can favour a frequency by
// room reflections). A 1 kHz mark of 2 s first, to find the start in the recording.
static void soundSweep( Sound &sound )
{
    if ( sound.start() != ESP_OK ) {
        showTestStep( "no codec" );
        vTaskDelay( pdMS_TO_TICKS( 5000 ) );
        return;
    }
    sound.setAmplifier( true );
    sound.silence( 200 );
    sound.setVolume( 0xA7 );
    showTestStep( "mark" );
    sound.tone( 1000, 2000, false );
    sound.silence( 2000 );
    for ( int pass = 0; pass < 2; ++pass ) {
        for ( int frequency = 500; frequency <= 4000; frequency += 100 ) {
            char text[16];
            snprintf( text, sizeof( text ), "%d Hz", frequency );
            showTestStep( text );
            sound.tone( frequency, 3000, false );
        }
        if ( pass == 0 ) {
            showTestStep( "turn 90" );
            sound.silence( 10000 );
        }
    }
    showTestStep( "end" );
    sound.stop();
    vTaskDelay( pdMS_TO_TICKS( 3000 ) );
    if ( bsp_display_lock( 1000 ) ) {
        lv_obj_delete( s_testLabel );
        s_testLabel = nullptr;
        bsp_display_unlock();
    }
}
#endif

static void soundTest()
{
    // The owner prepares the meter, its bridge and the phone first; a tap starts the sequence.
    showTestStep( "tap to start" );
    const int touches = s_display.touches();
    while ( s_display.touches() == touches ) {
        vTaskDelay( pdMS_TO_TICKS( 50 ) );
    }
    Sound sound;
#if CONFIG_WATCH_SOUND_TEST_SWEEP
    soundSweep( sound );
    return;
#endif
    // Second meter run (10 A input; 2026-11-19 the 200 mA range's burden voltage browned the
    // board out at -6 dB): the loud steps, with two steps of the first run to compare.
    showTestStep( "1 base" );
    vTaskDelay( pdMS_TO_TICKS( s_stepMs ) );
    if ( sound.start() != ESP_OK ) {
        showTestStep( "no codec" );
        vTaskDelay( pdMS_TO_TICKS( 5000 ) );
        return;
    }
    sound.setAmplifier( true );
    sound.silence( 200 );
    testTone( sound, "2 2700 -12", 2700, 0xA7, false );
    testTone( sound, "3 2700 -6", 2700, 0xB3, false );
    testTone( sound, "4 2700 0dB", 2700, 0xBF, false );
    // The alarm's own sound at its loudest (Ringer: 1000/1500 Hz beeps, -6 dB).
    showTestStep( "5 alarm -6" );
    sound.setVolume( 0xB3 );
    for ( int beep = 0; beep < s_stepMs / 250; ++beep ) {
        sound.tone( beep % 2 == 0 ? 1000 : 1500, 100, false );
        sound.silence( 150 );
    }
    testTone( sound, "6 1000 -6", 1000, 0xB3, false );
    testTone( sound, "7 1500 -6", 1500, 0xB3, false );
    testTone( sound, "8 1000 -12", 1000, 0xA7, false );
    testTone( sound, "9 1500 -12", 1500, 0xA7, false );
    showTestStep( "10 off" );
    sound.stop();
    vTaskDelay( pdMS_TO_TICKS( s_stepMs ) );
    showTestStep( "end" );
    vTaskDelay( pdMS_TO_TICKS( 3000 ) );
    if ( bsp_display_lock( 1000 ) ) {
        lv_obj_delete( s_testLabel );
        s_testLabel = nullptr;
        bsp_display_unlock();
    }
}
#endif

// A PWR wake that the AXP2101 did not count as a press: a pulse on GPIO10 alone (another
// project saw 1-2 ms pulses on one board waking it, research notes 2026-11-20; the AXP2101
// debounces the key and latches REG49 bit1 at a press start, docs/hardware.md). The key must also
// be up now, so that a real press is never taken for one.
static bool phantomPowerKey()
{
    uint8_t status = 0;
    if ( s_pmu.readRegister( 0x49, status ) != ESP_OK ) {
        return false;
    }
    bool pressStart = ( status & 0x02 ) != 0;
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_hostPhantomKey ) {
        s_hostPhantomKey = false;
        pressStart = false;
    }
#endif
    return !pressStart && gpio_get_level( s_powerKeyGpio ) == 0;
}

#if CONFIG_WATCH_DEV_LOGGING
// No-Motion sleep validator (docs/hardware.md, "QMI8658", No-Motion engine; guided test
// "nomosleep"): the engine armed as in the guided test "nomotion", the ESP32 in deep sleep with
// EXT0 on INT1 HIGH beside the PWR key, while INT1 pulses about 14 ms at each still sample. Each
// wake keeps its time and one reading in RTC memory and sleeps again; at the end (the timer or
// PWR) the engine is switched off, and the next PWR wake prints the table. It runs without USB:
// a wake every 0.3 s made the host's port give up enumerating. The panel keeps its image.
struct NomoWake
{
    uint32_t ms;     // from the start to the app's reading
    int16_t mg[3];
    uint8_t status1;
    uint8_t int1;    // INT1's level at the reading
};
static const int s_nomoMaxWakes = 120;
RTC_DATA_ATTR static int64_t s_nomoStartUs;
RTC_DATA_ATTR static int64_t s_nomoEndUs;  // 0: not running
RTC_DATA_ATTR static bool s_nomoTablePending;
RTC_DATA_ATTR static int s_nomoWakeCount;  // all wakes; the table keeps the first ones
RTC_DATA_ATTR static NomoWake s_nomoWakes[s_nomoMaxWakes];

[[noreturn]] static void nomoSleep()
{
    const int64_t leftUs = s_nomoEndUs - systemUs();
    Panel::holdPins();
    s_peripherals.holdSleepLines( true );
    s_deepSleep.enter( static_cast<uint64_t>( leftUs > 1000 ? leftUs : 1000 ), RaiseWake::IntGpio, 1 );
}

// After active mode; returns only when the engine could not be armed.
static void nomoSleepStart( i2c_master_bus_handle_t bus )
{
    s_motion.init( bus );
    // The guided test "nomotion"'s values: low power 21 Hz, 62.5 mg, 6 samples.
    const esp_err_t err = s_motion.armNoMotion( 0x0D, 0x02, 6 );
    printf( "NOSLEEP start: %d s: %s\n", s_hostNomoSleepS, esp_err_to_name( err ) );
    fflush( stdout );
    if ( err != ESP_OK ) {
        s_motion.endNoMotion();
        s_hostNomoSleepS = 0;
        return;
    }
    s_nomoStartUs = systemUs();
    s_nomoEndUs = s_nomoStartUs + s_hostNomoSleepS * 1000000LL;
    s_hostNomoSleepS = 0;
    s_nomoWakeCount = 0;
    s_nomoTablePending = false;
    vTaskDelay( pdMS_TO_TICKS( 100 ) );
    nomoSleep();
}

// A wake while the validator runs or its table waits; returns after a PWR wake (active mode follows).
static void nomoSleepTick( i2c_master_bus_handle_t bus, DeepSleep::Event wake )
{
    s_motion.init( bus );
    const bool motionWake = wake == DeepSleep::Event::WakeMotion;
    if ( motionWake && s_nomoWakeCount < s_nomoMaxWakes ) {
        NomoWake &entry = s_nomoWakes[s_nomoWakeCount];
        entry.int1 = static_cast<uint8_t>( rtc_gpio_get_level( static_cast<gpio_num_t>( RaiseWake::IntGpio ) ) );
        s_motion.readNoMotion( entry.status1, entry.mg );
        entry.ms = static_cast<uint32_t>( ( systemUs() - s_nomoStartUs ) / 1000 );
    }
    s_nomoWakeCount += motionWake ? 1 : 0;
    if ( s_nomoEndUs != 0 && motionWake && systemUs() < s_nomoEndUs ) {
        nomoSleep();
    }
    if ( s_nomoEndUs != 0 ) {
        s_motion.endNoMotion();
        s_nomoEndUs = 0;
        s_nomoTablePending = true;
    }
    if ( wake != DeepSleep::Event::WakePowerKey ) {
        Panel::holdPins();
        s_peripherals.holdSleepLines();
        s_deepSleep.enter();
    }
    // A PWR wake waits for the USB host (DeepSleep::onBoot).
    printf( "NOSLEEP wakes %d\n", s_nomoWakeCount );
    for ( int i = 0; i < s_nomoWakeCount && i < s_nomoMaxWakes; ++i ) {
        const NomoWake &entry = s_nomoWakes[i];
        printf( "NOSLEEP %3d %7" PRIu32 " ms INT1 %u STATUS1 0x%02X mg %d %d %d\n", i, entry.ms, entry.int1,
                entry.status1, entry.mg[0], entry.mg[1], entry.mg[2] );
    }
    printf( "NOSLEEP done\n" );
    fflush( stdout );
    s_nomoTablePending = false;
}
#endif

#if CONFIG_WATCH_WOM_WAKE_TEST
// Wake-on-motion validator (docs/hardware.md, "QMI8658", the open EXT1 wake through GPIO21):
// after active mode the QMI8658 watches for motion at low power and INT1 (GPIO21) wakes the ESP32
// from deep sleep beside the PWR key. The threshold steps through stages of
// CONFIG_WATCH_WOM_WAKE_TEST_STAGE_MIN minutes, the low ones inside the sensor's noise at rest;
// each wake is counted and acknowledged, then the watch sleeps again. A PWR wake prints the table.
static const uint8_t s_womThresholds[6] = { 2, 4, 8, 16, 32, 64 };
static const int s_womStageCount = 6;
// A threshold inside the noise would wake without a pause: the stage ends after this many.
static const int s_womMaxWakes = 100;

struct WomStage
{
    uint16_t wakes;        // EXT0 wakes by a change of INT1 (GPIO21)
    uint16_t events;       // of those, STATUS1 showing a WoM event
    uint16_t highAtSleep;  // sleep entries with INT1 HIGH (waking on LOW)
    uint16_t armErrors;
    uint32_t firstWakeS;   // seconds from the stage's start to its first wake, 0 none
};

RTC_DATA_ATTR static int s_womStage = -1;  // -1 not running, s_womStageCount: done
RTC_DATA_ATTR static int64_t s_womStageStartUs;
RTC_DATA_ATTR static bool s_womPanelOff;
RTC_DATA_ATTR static WomStage s_womResults[6];

static void womPrint()
{
    printf( "WOM threshold_mg wakes events sleeps_int1_high arm_errors first_wake_s\n" );
    for ( int i = 0; i < s_womStageCount; ++i ) {
        const WomStage &r = s_womResults[i];
        printf( "WOM %u %u %u %u %u %" PRIu32 "\n", s_womThresholds[i], r.wakes, r.events, r.highAtSleep, r.armErrors,
                r.firstWakeS );
    }
    fflush( stdout );
}

// Timer wakes do not wait for the USB host (DeepSleep::onBoot): the stage ends would be lost.
static void womWaitForHost()
{
    for ( int elapsedMs = 0; elapsedMs < 1500 && !usb_serial_jtag_is_connected(); elapsedMs += 10 ) {
        vTaskDelay( pdMS_TO_TICKS( 10 ) );
    }
    vTaskDelay( pdMS_TO_TICKS( 500 ) );
}

// INT1 toggles at each WoM event and a STATUS1 read does not reset it (docs/hardware.md): the
// wake waits for the level opposite to the present one, so that the next event wakes either way.
[[noreturn]] static void womSleep( bool arm )
{
    WomStage &stage = s_womResults[s_womStage];
    if ( arm && s_motion.armWakeOnMotion( s_womThresholds[s_womStage] ) != ESP_OK ) {
        ++stage.armErrors;
    }
    const int level = gpio_get_level( s_imuIntGpio );
    stage.highAtSleep += level;
    // The first sleep is short: its wake puts the panel to deep standby, as the pending sleep does.
    const int64_t left = s_womStageStartUs + CONFIG_WATCH_WOM_WAKE_TEST_STAGE_MIN * 60000000LL - systemUs();
    const int64_t sleepUs = !s_womPanelOff ? 500000 : ( left > 1000 ? left : 1000 );
    Panel::holdPins();
    s_peripherals.holdSleepLines( true );
    s_deepSleep.enter( static_cast<uint64_t>( sleepUs ), s_imuIntGpio, level == 0 ? 1 : 0 );
}

// GPIO21 as a digital input again: the EXT1 wake leaves it an RTC pin.
static void womReadablePin()
{
    rtc_gpio_deinit( s_imuIntGpio );
    gpio_config_t config = {};
    config.pin_bit_mask = 1ULL << s_imuIntGpio;
    config.mode = GPIO_MODE_INPUT;
    gpio_config( &config );
}

[[noreturn]] static void womStart( i2c_master_bus_handle_t bus )
{
    womReadablePin();
    s_peripherals.sleepTouch( bus );
    memset( s_womResults, 0, sizeof( s_womResults ) );
    s_womStage = 0;
    s_womStageStartUs = systemUs();
    s_womPanelOff = false;
    s_motion.init( bus );
    ESP_LOGI( TAG, "Wake-on-motion test: %d stages of %d min", s_womStageCount, CONFIG_WATCH_WOM_WAKE_TEST_STAGE_MIN );
    womSleep( true );
}

// A GPIO21 or timer wake while the test runs: count, acknowledge, next stage when due, sleep.
static void womTick( i2c_master_bus_handle_t bus, DeepSleep::Event wake, bool pmuReady )
{
    womReadablePin();
    s_motion.init( bus );
    if ( !s_womPanelOff ) {
        Panel panel;
        if ( panel.open() ) {
            panel.sleep();
        }
        if ( pmuReady ) {
            s_pmu.setPanelPower( false );
        }
        s_womPanelOff = true;
    }
    WomStage &stage = s_womResults[s_womStage];
    const int64_t now = systemUs();
    if ( wake == DeepSleep::Event::WakeMotion ) {
        bool wom = false;
        const int high = gpio_get_level( s_imuIntGpio );
        s_motion.readWakeStatus( wom );
        ++stage.wakes;
        stage.events += wom ? 1 : 0;
        if ( stage.firstWakeS == 0 ) {
            stage.firstWakeS = static_cast<uint32_t>( ( now - s_womStageStartUs ) / 1000000 ) + 1;
        }
        ESP_LOGI( TAG, "WoM wake, stage %d (%u mg): INT1 %d, STATUS1 WoM %d, wakes %u", s_womStage,
                  s_womThresholds[s_womStage], high, wom, stage.wakes );
    }
    const bool stageOver = now - s_womStageStartUs >= CONFIG_WATCH_WOM_WAKE_TEST_STAGE_MIN * 60000000LL ||
                           stage.wakes >= s_womMaxWakes;
    if ( !stageOver ) {
        womSleep( false );
    }
    womWaitForHost();
    ESP_LOGI( TAG, "WoM stage %d (%u mg) over: wakes %u, events %u, sleeps with INT1 high %u, arm errors %u", s_womStage,
              s_womThresholds[s_womStage], stage.wakes, stage.events, stage.highAtSleep, stage.armErrors );
    ++s_womStage;
    if ( s_womStage < s_womStageCount ) {
        s_womStageStartUs = now;
        womSleep( true );
    }
    // Done: the sensor out of WoM and powered down, the PWR key wakes alone.
    s_motion.endWakeOnMotion();
    ESP_LOGI( TAG, "Wake-on-motion test done" );
    womPrint();
    vTaskDelay( pdMS_TO_TICKS( 100 ) );
    Panel::holdPins();
    s_peripherals.holdSleepLines();
    s_deepSleep.enter();
}
#endif

extern "C" void app_main( void )
{
#if CONFIG_WATCH_SLEEP_ISOLATE_USB_PADS
    // Before onBoot, which waits for the USB host.
    isolateUsbPads( false );
#endif
    [[maybe_unused]] DeepSleep::Event wake = s_deepSleep.onBoot();
#if CONFIG_WATCH_SETUP_PORTAL
    if ( s_syncKeyPressed ) {
        s_syncKeyPressed = false;
        wake = DeepSleep::Event::WakePowerKey;
    }
#endif
#if CONFIG_WATCH_DEV_LOGGING
    if ( wake != DeepSleep::Event::WakeTimer && wake != DeepSleep::Event::WakeMotion ) {
        logPadLevels();
    }
#endif

    gpio_config_t keyConfig = {};
    keyConfig.pin_bit_mask = 1ULL << s_powerKeyGpio;
    keyConfig.mode = GPIO_MODE_INPUT;
    gpio_config( &keyConfig );

    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    const bool pmuReady = s_pmu.init( bus ) == ESP_OK;
    s_pmuReady = pmuReady;
    if ( !pmuReady ) {
        ESP_LOGE( TAG, "AXP2101 init failed" );
    }
#if CONFIG_WATCH_SLEEP_AXP_SLEEP_MODE
    if ( pmuReady ) {
        s_pmu.setSleepMode( false );
    }
#endif
#if CONFIG_WATCH_SLEEP_DCDC1_MV > 0
    // 3300 mV is the power-on value of DCDC1 on this board (docs/hardware.md).
    if ( pmuReady ) {
        s_pmu.setDcdc1Voltage( 3300 );
    }
#endif
#if CONFIG_WATCH_AXP_MEASURE_OFF_IN_SLEEP
    // The ADC needs time for a fresh VBAT result; its conversion time is not in the datasheet.
    if ( pmuReady ) {
        uint16_t staleMv = 0;
        uint16_t freshMv = 0;
        uint8_t percent = 0;
        bool vbus = false;
        s_pmu.readBattery( staleMv, percent, vbus );
        s_pmu.setMeasurement( true );
        vTaskDelay( pdMS_TO_TICKS( 100 ) );
        s_pmu.readBattery( freshMv, percent, vbus );
        ESP_LOGI( TAG, "VBAT with the ADC off: %u mV, 100 ms after switching it on: %u mV", staleMv, freshMv );
    }
#endif

#if CONFIG_WATCH_WOM_WAKE_TEST
    if ( s_womStage >= 0 && s_womStage < s_womStageCount &&
         ( wake == DeepSleep::Event::WakeMotion || wake == DeepSleep::Event::WakeTimer ) ) {
        womTick( bus, wake, pmuReady );
    }
    if ( s_womStage >= 0 && wake == DeepSleep::Event::WakePowerKey ) {
        womPrint();
        s_motion.init( bus );
        s_motion.endWakeOnMotion();
        s_womStage = -1;
    }
#endif
#if CONFIG_WATCH_DEV_LOGGING
    if ( s_nomoEndUs != 0 || s_nomoTablePending ) {
        nomoSleepTick( bus, wake );
    }
#endif
    checkHandled();
    if ( wake == DeepSleep::Event::WakePowerKey && pmuReady && ( s_alwaysOn.isActive() || s_wakePurpose == WakePanelOff ||
                                                                 s_wakePurpose == WakeAlarm ) && phantomPowerKey() ) {
        // Back to the sleep it came from, as after a timer wake (they return only when an alarm
        // is due, and active mode then rings it).
        ESP_LOGW( TAG, "PWR wake without a press: back to sleep" );
        if ( s_alwaysOn.isActive() ) {
            alwaysOnTick( bus, pmuReady, false );
        } else {
            pendingTick( bus, pmuReady );
        }
    }
    if ( wake == DeepSleep::Event::WakePowerKey && s_alwaysOn.isActive() && s_raise.isOn() ) {
        RaiseWake::markPowerKey( s_lookEndUs != 0 );
    }
    // After a reset the note is still the last run's: begin() reads it below.
    if ( esp_reset_reason() == ESP_RST_DEEPSLEEP ) {
        CrashNote::work( CrashNote::Main, s_alwaysOn.isActive() ? "always-on" : "asleep" );
    }
    if ( wake == DeepSleep::Event::WakeMotion && s_alwaysOn.isActive() ) {
        alwaysOnTick( bus, pmuReady, true );
    }
    if ( wake == DeepSleep::Event::WakeTimer ) {
        if ( s_alwaysOn.isActive() ) {
            alwaysOnTick( bus, pmuReady, false );
        } else if ( s_wakePurpose == WakePanelOff || s_wakePurpose == WakeAlarm ) {
            pendingTick( bus, pmuReady );
        }
#if CONFIG_WATCH_BATTERY_LOG
        if ( pmuReady ) {
            s_batteryLog.record( s_pmu );
        }
        sleepNow();
#endif
    }
#if CONFIG_WATCH_SLEEP_SD_LINES_LOW
    setSdLinesLow( false );
#endif
    // Active mode: the BSP takes over the panel pins and resets the panel and touch.
    const bool alwaysOnEnded = s_alwaysOn.isActive();
    const int alwaysOnMinutes = s_alwaysOn.minutes();
    s_alwaysOn.end();
    Panel::releasePins();
    s_peripherals.releaseSleepLines();

    // Reading USB input (host commands) needs the driver. Its writes never block: without a host
    // they return at once, and a stalled host costs at most 50 ms before output is dropped.
    usb_serial_jtag_driver_config_t usbConfig = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    if ( usb_serial_jtag_driver_install( &usbConfig ) == ESP_OK ) {
        usb_serial_jtag_vfs_use_driver();
    }

    s_peripherals.quiesceOnce( bus, s_pmu );
    // The QMI8658 keeps a wake-on-motion through ESP32 resets and then gives
    // no data: ended once after each reset (docs/hardware.md).
    if ( esp_reset_reason() != ESP_RST_DEEPSLEEP && s_motion.init( bus ) == ESP_OK ) {
        const esp_err_t womErr = s_motion.endWakeOnMotion();
        ESP_LOGI( TAG, "IMU wake-on-motion ended: %s", esp_err_to_name( womErr ) );
    } else if ( s_motion.init( bus ) == ESP_OK ) {
        s_raise.disarm( s_motion );
    }
    s_settings.load();
    s_deepSleep.setPowerKeyPullUp( s_settings.value( Settings::PowerKeyPullUp ) != 0 );
    Language::set( s_settings.value( Settings::Language ) );
#if CONFIG_WATCH_SETUP_PORTAL
    s_portal.init();
#endif
    if ( s_rtc.init( bus ) == ESP_OK ) {
        s_rtc.applyCalibration( s_settings.value( Settings::RtcOffset ) );
        s_rtc.logAtTick();
    } else {
        ESP_LOGE( TAG, "RTC init failed" );
    }
    // The event log (NVS, after Settings::load): a boot other than a deep-sleep wake, and the end
    // of the always-on face by this PWR press.
    if ( esp_reset_reason() != ESP_RST_DEEPSLEEP ) {
        EventLog::moveOld();
        CrashNote::begin( utcNow() );
        EventLog::Entry entry = {};
        entry.type = EventLog::Boot;
        entry.code = static_cast<uint8_t>( esp_reset_reason() );
        entry.wakes = static_cast<uint16_t>( s_deepSleep.bootCount() );
        entry.flags = CrashNote::crashed() && esp_core_dump_image_check() == ESP_OK ? EventLog::CoreDump : 0;
        // What powered the AXP2101 on and why it last went off: tells a PWR press from a USB plug.
        if ( pmuReady ) {
            s_pmu.readRegister( 0x20, entry.pmuPowerOn );
            s_pmu.readRegister( 0x21, entry.pmuPowerOff );
        }
        logEvent( entry, pmuReady );
    }
    if ( alwaysOnEnded ) {
        EventLog::Entry entry = {};
        entry.type = EventLog::AlwaysOnEnd;
        entry.code = wake == DeepSleep::Event::WakeTimer ? 2 : 1;
        entry.duration = static_cast<uint16_t>( alwaysOnMinutes );
        addRaiseCounts( entry );
        entry.longestWakeMs = static_cast<uint16_t>( s_deepSleep.longestTimerWakeMs() );
        logEvent( entry, pmuReady );
    }
#if CONFIG_WATCH_MOTION_LOG
    s_motion.printLog();
#endif
    if ( pmuReady ) {
        s_pmu.setPowerOnPress();
        s_pmu.setPowerOffVoltage( s_pmuPowerOffMillivolts );
        if ( s_pmu.setChargeCurrents() != ESP_OK ) {
            ESP_LOGE( TAG, "Charger setup failed" );
        }
        s_pmu.logStatus();
        logPowerKeyIrq();
#if CONFIG_WATCH_BATTERY_LOG && !CONFIG_WATCH_BATTERY_LOG_AOD
        // Battery runs without the face keep the panel in the deep standby of the sleep
        // preparation, as in runs A to D: nothing switches the panel off before deep sleep.
#else
        s_pmu.setPanelPower( true );
        FaceStore::load( s_facePages );
        s_display.setPages( s_facePages );
        // The spirit level and the alidade read the accelerometer while they show (powered down
        // otherwise, as between the always-on motion checks).
        s_motion.init( bus );
        s_display.setMotion( &s_motion );
        s_card.load();
        s_display.setCard( s_card );
        CycleStore::load( s_cycleLog );
        s_display.setCycleLog( &s_cycleLog );
        s_faceTableStale = true;  // the face's emergency text
#if CONFIG_WATCH_DEV_LOGGING
        if ( s_hostSkipDisplay ) {
            s_hostSkipDisplay = false;
            s_displayOn = false;
            ESP_LOGW( TAG, "Display not started (host command Y)" );
        } else {
            const int64_t now = rtcUnixTime();
            s_displayOn = s_display.start( s_settings, redAtStart( now ), resumeAtStart( now ) );
        }
#else
        const int64_t now = rtcUnixTime();
        s_displayOn = s_display.start( s_settings, redAtStart( now ), resumeAtStart( now ) );
#endif
        // A new image from the portal is kept once it has drawn its pages; a reset before this
        // returns to the previous one. The call stays out of the log macro: the release build
        // compiles ESP_LOGI out with its arguments, which had left every update unconfirmed.
        esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
        if ( s_displayOn && esp_ota_get_state_partition( esp_ota_get_running_partition(), &state ) == ESP_OK &&
             state == ESP_OTA_IMG_PENDING_VERIFY ) {
            const esp_err_t confirmed = esp_ota_mark_app_valid_cancel_rollback();
            if ( confirmed == ESP_OK ) {
                ESP_LOGI( TAG, "New software confirmed: %s", esp_app_get_description()->version );
            } else {
                ESP_LOGW( TAG, "New software not confirmed: %s", esp_err_to_name( confirmed ) );
            }
        }
        s_worldClock.load();
        s_display.setCities( s_worldClock );
        s_dayCounters.load();
        AlarmStore::load( s_alarms );
        s_display.setCounters( s_dayCounters );
#if CONFIG_WATCH_SETUP_PORTAL
        showSetupInfo();
        refreshSync();
#endif
#endif
        s_touchModeStart = s_peripherals.touchPowerMode( bus );
        // After a wake from always-on the BSP's reset does not always wake the touch controller
        // (silent on I2C, no touch interrupts; 2026-11-14, docs/hardware.md); a reset of our own
        // with the datasheet's start-up time does.
        if ( s_touchModeStart == 0xFF && s_peripherals.wakeTouch( bus ) ) {
            s_touchRecovered = true;
        }
#if CONFIG_WATCH_BATTERY_LOG
        s_batteryLog.record( s_pmu );
        s_batteryLog.print();
#endif
    }

#if CONFIG_WATCH_SOUND_TEST
    if ( s_displayOn ) {
        soundTest();
    }
#endif
    s_deepSleep.activeModeStarted();
    const bool powerSound = s_settings.value( Settings::PowerSound ) != 0;
    if ( powerSound && esp_reset_reason() == ESP_RST_POWERON ) {
        s_ringer.chime( true );
    }
    const int64_t activeStartUs = esp_timer_get_time();
    const int endCode = runActiveMode();
    if ( endCode == s_endPowerHold ) {
        s_display.showPoweredOff();
        if ( powerSound ) {
            s_ringer.chime( false );
        }
    }
    // Before any sleep: a ringing alarm stopped properly (the codec to its power-down state),
    // and a change of the definitions made while it rang planned.
    if ( s_ringing ) {
        stopRinging( EventLog::AlarmActiveEnded );
    }
    planAlarms( s_alarmsChanged );
    s_alarmsChanged = false;
    logPowerKeyIrq();
    EventLog::Entry active = {};
    active.type = EventLog::ActiveEnd;
    active.code = static_cast<uint8_t>( endCode );
    active.duration = static_cast<uint16_t>( ( esp_timer_get_time() - activeStartUs ) / 1000000 );
    active.touches = static_cast<uint16_t>( s_display.touches() );
    active.touchModeStart = s_touchModeStart;
    active.touchModeEnd = s_peripherals.touchPowerMode( bus );
    active.flags = ( s_displayOn ? EventLog::DisplayStarted : 0 ) | ( s_display.touchStarted() ? EventLog::TouchStarted : 0 ) |
                   ( s_portalUsed ? EventLog::PortalUsed : 0 ) | ( s_touchRecovered ? EventLog::TouchRecovered : 0 ) |
                   ( s_powerKeyPullUpSwitched ? EventLog::PowerKeyPullUp : 0 );
#if CONFIG_WATCH_SETUP_PORTAL
    s_portal.stop();
    s_internet.abandon();
#endif
    if ( endCode == s_endPowerHold ) {
        // The last picture needs a moment to be drawn; stopping the display would end the sound.
        vTaskDelay( pdMS_TO_TICKS( 150 ) );
        for ( int i = 0; i < 100 && s_ringer.ringing(); ++i ) {
            vTaskDelay( pdMS_TO_TICKS( 10 ) );
        }
    }
    // No setting can change once LVGL has stopped.
    s_display.stop();
    s_activeEndedAt = rtcUnixTime();
    s_settings.save();
    logEvent( active, pmuReady );
    if ( endCode == s_endPowerHold ) {
        powerOff( pmuReady, EventLog::PowerKeyHold );
    }

#if CONFIG_WATCH_DEV_LOGGING
    if ( s_hostNomoSleepS > 0 ) {
        nomoSleepStart( bus );
    }
#endif
#if CONFIG_WATCH_WOM_WAKE_TEST
    womStart( bus );
#elif CONFIG_WATCH_BATTERY_LOG && !CONFIG_WATCH_BATTERY_LOG_AOD
    // Battery-log runs without the face sleep with their logging timer instead.
    powerOff( pmuReady, EventLog::AlwaysOnDisabled );
#else
    enterAlwaysOn( bus, pmuReady );
#endif
}
