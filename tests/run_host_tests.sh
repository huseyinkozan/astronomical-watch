#!/bin/sh
# Builds and runs the host tests of the astronomy code (no ESP-IDF needed, only g++).
#     sh tests/run_host_tests.sh
set -e
cd "$(dirname "$0")/.."
mkdir -p build-host
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/AstronomyTest.cpp main/Astronomy.cpp main/Hijri.cpp -o build-host/astronomy_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/HijriTest.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/hijri_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/CalendarsTest.cpp main/Calendars.cpp -x c++ main/ChineseMonths.c -x none main/Dates.cpp main/Astronomy.cpp main/Language.cpp -o build-host/calendars_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/HolyDaysTest.cpp main/HolyDays.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/holy_days_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/MelodyTest.cpp main/Melody.cpp -o build-host/melody_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/RegattaTest.cpp main/Regatta.cpp -o build-host/regatta_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/CornersTest.cpp main/Corners.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/corners_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/ZonesTest.cpp main/Zones.cpp -o build-host/zones_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/SyncRulesTest.cpp main/SyncRules.cpp main/WifiNetworks.cpp main/Zones.cpp -o build-host/sync_rules_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/WeatherTest.cpp main/Weather.cpp main/Sea.cpp main/JsonReader.cpp main/Dates.cpp main/OpenMeteo.cpp main/WeatherSymbol.cpp -o build-host/weather_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/TonightTest.cpp main/Tonight.cpp main/Seeing.cpp main/JsonReader.cpp main/SevenTimer.cpp main/StarSymbol.cpp main/Weather.cpp main/Observing.cpp main/Messier.cpp main/Dates.cpp main/Astronomy.cpp -o build-host/tonight_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/SpaceWeatherTest.cpp main/SpaceWeather.cpp main/NoaaSwpc.cpp main/KpSymbol.cpp main/JsonReader.cpp main/Dates.cpp -o build-host/space_weather_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/TrayTest.cpp main/Tray.cpp main/TableText.cpp main/Quakes.cpp main/SpaceWeather.cpp main/Weather.cpp -o build-host/tray_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/QuakesTest.cpp main/Quakes.cpp main/Emsc.cpp main/JsonReader.cpp main/Dates.cpp -o build-host/quakes_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/AsteroidsTest.cpp main/Asteroids.cpp main/JplCad.cpp main/Launches.cpp main/LaunchLibrary.cpp main/Comet.cpp main/Cobs.cpp main/Astronomy.cpp main/JsonReader.cpp main/Dates.cpp -o build-host/asteroids_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/RadarTest.cpp main/Radar.cpp main/RadarPicture.cpp main/RainViewer.cpp main/JsonReader.cpp main/Dates.cpp -x c++ main/Coasts.c -o build-host/radar_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/NetworkLogTest.cpp main/NetworkLog.cpp -o build-host/network_log_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/PassesTest.cpp main/Passes.cpp main/Satellite.cpp main/CelesTrak.cpp main/JsonReader.cpp main/Dates.cpp main/Astronomy.cpp -o build-host/passes_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/SkyTest.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/sky_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/PrayerTest.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/prayer_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/PartOrderTest.cpp main/PartOrder.cpp -o build-host/part_order_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/TallyTest.cpp main/Tally.cpp main/Morse.cpp -o build-host/tally_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/CalculatorTest.cpp main/Calculator.cpp main/Units.cpp -o build-host/calculator_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/TiltTest.cpp main/Tilt.cpp -o build-host/tilt_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/BatteryLimitTest.cpp main/BatteryLimit.cpp -o build-host/battery_limit_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/NightRedTest.cpp main/NightRed.cpp -o build-host/night_red_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/FaceConfigTest.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp -o build-host/face_config_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/FaceFitTest.cpp main/FaceFit.cpp main/FaceConfig.cpp main/SevenSegment.cpp -o build-host/face_fit_test
g++ -std=c++17 -O2 -Wall -Wextra -DCONFIG_WATCH_LANDSCAPE=1 -I main tests/LandscapeTest.cpp main/FaceFit.cpp main/FaceConfig.cpp main/SevenSegment.cpp -o build-host/landscape_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/FaceTapTest.cpp main/FaceTap.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp -o build-host/face_tap_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/FaceTextTest.cpp main/FaceName.cpp main/FaceText.cpp main/Corners.cpp main/FaceTable.cpp main/Tide.cpp main/Almanac.cpp main/Planets.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp main/Language.cpp main/Zones.cpp main/Sky.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/face_text_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/AodSmallTest.cpp main/FaceText.cpp main/Corners.cpp main/FaceTable.cpp main/Tide.cpp main/Almanac.cpp main/Planets.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp main/Language.cpp main/Zones.cpp main/Sky.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/aod_small_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/AnalogClockTest.cpp main/AnalogClock.cpp -x c++ main/Constellations.c main/AodGlyphs.c main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp -o build-host/analog_clock_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/TimeFacesTest.cpp main/TimeFaces.cpp main/KpSymbol.cpp main/Satellite.cpp main/FaceTable.cpp main/Tide.cpp main/Zones.cpp main/Earth.cpp -x c++ main/EarthMap.c -x none main/Astrolabe.cpp main/Corners.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp main/Language.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp -o build-host/time_faces_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/MilkyWayTest.cpp main/MilkyWay.cpp main/Astronomy.cpp -o build-host/milky_way_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/SevenSegmentTest.cpp main/SevenSegment.cpp -o build-host/seven_segment_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/TableTextTest.cpp main/TableText.cpp -o build-host/table_text_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/AlarmsTest.cpp main/Alarms.cpp main/AlarmIcons.cpp main/Zones.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/alarms_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/AstrolabeTest.cpp main/Astrolabe.cpp main/Astronomy.cpp -o build-host/astrolabe_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/ObservingTest.cpp main/Observing.cpp main/Messier.cpp main/Optics.cpp main/Astronomy.cpp -o build-host/observing_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/NavigationTest.cpp main/Almanac.cpp main/Aiming.cpp main/Magnetic.cpp main/Planets.cpp main/Astronomy.cpp -o build-host/navigation_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/CycleLogTest.cpp main/CycleLog.cpp -o build-host/cycle_log_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/CycleTest.cpp main/Cycle.cpp main/CycleLog.cpp -o build-host/cycle_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/HayizTest.cpp main/Hayiz.cpp main/CycleLog.cpp -o build-host/hayiz_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/TideTest.cpp main/Tide.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/tide_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/PlanetsTest.cpp main/Planets.cpp main/Astronomy.cpp -o build-host/planets_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/SkyNamesTest.cpp main/SkyNames.cpp main/Planets.cpp main/Astronomy.cpp main/Dates.cpp -o build-host/sky_names_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/ListPickerTest.cpp main/ListPickerRules.cpp -o build-host/list_picker_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tests/RaiseDetectTest.cpp main/RaiseDetect.cpp -o build-host/raise_detect_test
g++ -std=c++17 -O2 -Wall -Wextra -I main tools/make_corner_table.cpp main/Corners.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp -o build-host/make_corner_table
build-host/list_picker_test
build-host/raise_detect_test tests/raise_left.csv tests/raise_right.csv
build-host/cycle_log_test
build-host/cycle_test
build-host/hayiz_test
build-host/holy_days_test
build-host/calendars_test
build-host/regatta_test
build-host/melody_test
build-host/tide_test
build-host/astronomy_test tests/astronomy_reference.csv
build-host/hijri_test
build-host/corners_test
build-host/zones_test
build-host/sync_rules_test
build-host/weather_test tests/open_meteo_answer.json tests/open_meteo_sea_answer.json tests/open_meteo_no_sea_answer.json
build-host/tonight_test tests/seven_timer_answer.json
build-host/space_weather_test tests/swpc_kp_answer.json tests/swpc_scales_answer.json tests/swpc_flares_answer.json tests/swpc_wind_answer.json tests/swpc_regions_answer.json
build-host/tray_test
build-host/quakes_test tests/emsc_answer.json
build-host/asteroids_test tests/jpl_cad_answer.json tests/launch_library_answer.json tests/cobs_answer.json tests/cobs_none_answer.json
build-host/radar_test tests/rainviewer_answer.json
build-host/network_log_test
build-host/passes_test tests/celestrak_answer.json tests/pass_reference.csv
build-host/sky_test
build-host/prayer_test
build-host/part_order_test
build-host/tally_test
build-host/calculator_test
build-host/tilt_test
build-host/battery_limit_test
build-host/night_red_test
build-host/face_fit_test
build-host/landscape_test
build-host/face_config_test tools/portal_preview.py
build-host/face_tap_test
build-host/face_text_test
build-host/seven_segment_test
build-host/aod_small_test main/AodGlyphs.c
build-host/analog_clock_test
build-host/time_faces_test
build-host/milky_way_test
build-host/table_text_test
build-host/alarms_test
build-host/astrolabe_test tests/astrolabe_reference.csv
build-host/observing_test tests/observing_reference.csv
build-host/navigation_test tests/navigation_reference.csv tests/wmm2025_test_values.txt
build-host/sky_names_test
build-host/planets_test tests/planet_reference.csv tests/planet_risings.csv tests/planet_arcs.csv
# main/CornerTable.c must be what the corner geometry gives today.
build-host/make_corner_table > build-host/CornerTable.c
if cmp -s build-host/CornerTable.c main/CornerTable.c; then
    echo "Corner table: up to date"
else
    echo "Corner table: stale, run build-host/make_corner_table > main/CornerTable.c"
    exit 1
fi
