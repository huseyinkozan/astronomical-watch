set(srcs "BatteryLimit.cpp" "NightRed.cpp" "BatteryLog.cpp" "EventLog.cpp" "ExtraStore.cpp" "CrashNote.cpp" "Peripherals.cpp" "DeepSleep.cpp" "Axp2101.cpp" "Rtc.cpp" "Display.cpp" "CornerView.cpp" "PageMarks.cpp" "FaceName.cpp" "QuickChoice.cpp" "StackPage.cpp" "ClockPages.cpp" "ToolPages.cpp" "ToolParts.cpp" "EmergencyCard.cpp" "CycleLog.cpp" "CycleStore.cpp" "Cycle.cpp" "Hayiz.cpp" "Tide.cpp" "TideLevels.cpp" "CycleDraw.cpp" "CyclePages.cpp" "CycleParts.cpp" "Tally.cpp" "Morse.cpp" "Calculator.cpp" "Units.cpp" "Keypad.cpp" "Tilt.cpp" "ObservingPages.cpp" "Astrolabe.cpp" "SkyParts.cpp" "OpticsParts.cpp" "NavParts.cpp" "Almanac.cpp" "Aiming.cpp" "Magnetic.cpp" "Observing.cpp" "Messier.cpp" "Optics.cpp" "Timers.cpp" "WorldClock.cpp" "DayCounters.cpp" "Zones.cpp" "Dates.cpp" "PartOrder.cpp" "Language.cpp" "Corners.cpp" "CornerNews.cpp" "Panel.cpp"
         "AlwaysOn.cpp" "AodGlyphs.c" "CornerTable.c" "Motion.cpp" "Settings.cpp" "Astronomy.cpp" "Hijri.cpp" "Calendars.cpp" "ChineseMonths.c" "CalendarPages.cpp" "MonthCalendars.cpp" "HolyDays.cpp" "Regatta.cpp" "Sky.cpp" "Planets.cpp" "PlanetPages.cpp" "Radio.cpp" "RadioPart.cpp" "MeteorShowers.cpp" "SkyNames.cpp" "Weather.cpp" "Sea.cpp" "WeatherSymbol.cpp" "WeatherPages.cpp" "PageDraw.cpp" "SkyNewsPages.cpp" "SpaceWeather.cpp" "Quakes.cpp" "Asteroids.cpp" "Comet.cpp" "Launches.cpp" "Tray.cpp" "KpSymbol.cpp" "Tonight.cpp" "Passes.cpp" "Satellite.cpp" "Seeing.cpp" "Radar.cpp" "Coasts.c" "StarSymbol.cpp" "SkyPages.cpp" "TablePart.cpp" "Styles.cpp" "Selection.cpp" "ListPicker.cpp" "ListPickerRules.cpp" "RaiseDetect.cpp" "RaiseWake.cpp" "RaiseTestPart.cpp" "PowerOffWindow.cpp" "TableText.cpp" "FaceConfig.cpp" "FaceFit.cpp" "FaceTap.cpp" "FaceStore.cpp" "FacePage.cpp" "FaceText.cpp" "FaceTable.cpp" "SevenSegment.cpp" "AnalogClock.cpp" "TimeFaces.cpp" "SystemLoad.cpp" "Earth.cpp" "EarthMap.c" "Constellations.c" "MilkyWay.cpp" "Sound.cpp" "Alarms.cpp" "AlarmStore.cpp" "Ringer.cpp" "Melody.cpp" "AlarmIcons.cpp" "main.cpp"
         "fonts/jetbrains_mono_14.c" "fonts/jetbrains_mono_16.c" "fonts/jetbrains_mono_18.c"
         "fonts/jetbrains_mono_26.c" "fonts/jetbrains_mono_48.c"
         "fonts/jetbrains_mono_light_110.c" "fonts/jetbrains_mono_light_90.c" "fonts/jetbrains_mono_light_64.c" "fonts/jetbrains_mono_light_80.c" "fonts/jetbrains_mono_light_189.c"
         "fonts/dial_26.c" "fonts/dial_22.c" "fonts/dial_36.c")
if(CONFIG_WATCH_DEV_LOGGING)
    list(APPEND srcs "ComputeTimes.cpp")
endif()
# The setup portal's components are always listed: ESP-IDF collects the requirements before it
# reads the configuration. Without WATCH_SETUP_PORTAL no source uses them.
set(requires esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_usb_serial_jtag
             esp_lcd esp_timer nvs_flash espressif__esp_lcd_touch esp_driver_i2s espressif__esp_codec_dev esp_app_format
             esp_wifi esp_netif esp_event esp_http_server esp_http_client mbedtls lwip espcoredump esp_driver_tsens app_update spi_flash)

# Setup portal (Kconfig WATCH_SETUP_PORTAL).
if(CONFIG_WATCH_SETUP_PORTAL)
    list(APPEND srcs "Portal.cpp" "PortalForm.cpp" "dns_server.c" "Internet.cpp" "SyncRules.cpp" "WifiNetworks.cpp" "JsonReader.cpp" "RadarPicture.cpp" "RainViewer.cpp" "EumetView.cpp" "OpenMeteo.cpp" "Air.cpp" "CelesTrak.cpp" "NoaaSwpc.cpp" "Emsc.cpp" "CsvReader.cpp" "FMbassy.cpp" "EiBi.cpp" "JplCad.cpp" "Cobs.cpp" "LaunchLibrary.cpp" "NetworkLog.cpp" "SevenTimer.cpp" "WeatherStore.cpp")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS ""
                       PRIV_REQUIRES ${requires})

# The portal's pages go into the image gzipped (Portal.cpp sends them with Content-Encoding:
# gzip): a third of the bytes over Wi-Fi and in flash. A custom command makes each .gz in the
# build directory whenever its source changes; -n leaves out the name and time, so the same
# source always gives the same bytes. The custom target makes the component wait for them.
if(CONFIG_WATCH_SETUP_PORTAL)
    set(portal_gz "")
    foreach(name "index.html" "cities.js" "help.html" "tools.html" "update.html")
        set(gz "${CMAKE_CURRENT_BINARY_DIR}/${name}.gz")
        add_custom_command(OUTPUT "${gz}"
                           COMMAND gzip -9 -n -c "${COMPONENT_DIR}/portal/${name}" > "${gz}"
                           DEPENDS "${COMPONENT_DIR}/portal/${name}"
                           VERBATIM)
        list(APPEND portal_gz "${gz}")
    endforeach()
    add_custom_target(portal_gz DEPENDS ${portal_gz})
    add_dependencies(${COMPONENT_LIB} portal_gz)
    foreach(gz ${portal_gz})
        target_add_binary_data(${COMPONENT_LIB} "${gz}" BINARY)
    endforeach()
endif()

# ESP-IDF defaults to the newest C++ standard; this project is written in C++17.
# (dns_server.c is C.)
target_compile_options(${COMPONENT_LIB} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++17>)
# The tasks' stacks are 8 to 12 KB: a large structure on one is a build error, not a crash on the wrist.
target_compile_options(${COMPONENT_LIB} PRIVATE -Werror=frame-larger-than=2048)
