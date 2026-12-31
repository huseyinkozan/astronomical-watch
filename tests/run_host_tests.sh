#!/bin/sh
# Builds and runs the host tests of the astronomy code (no ESP-IDF needed, only g++).
#     sh tests/run_host_tests.sh
# The same with every memory access and calculation checked, then damaged data for the readers (needs zlib):
#     SANITIZE=1 sh tests/run_host_tests.sh
# How much of main/ they run, file by file (needs gcovr):
#     COVERAGE=1 sh tests/run_host_tests.sh
set -e
cd "$(dirname "$0")/.."
out=build-host
flags="-O2"
if [ -n "$SANITIZE" ]; then
    out=build-san
    flags="-O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all"
fi
if [ -n "$COVERAGE" ]; then
    out=build-coverage
    flags="-O0 --coverage"
    rm -rf $out
fi
mkdir -p $out
# A line for each program: its name, then its sources. They are compiled side by side.
xargs -P "$(nproc)" -I{} sh -c "g++ -std=c++17 $flags -Wall -Wextra -I main -o $out/{}" <<END
astronomy_test tests/AstronomyTest.cpp main/Astronomy.cpp main/Hijri.cpp
hijri_test tests/HijriTest.cpp main/Hijri.cpp main/Astronomy.cpp
calendars_test tests/CalendarsTest.cpp main/Calendars.cpp -x c++ main/ChineseMonths.c -x none main/Dates.cpp main/Astronomy.cpp main/Language.cpp
holy_days_test tests/HolyDaysTest.cpp main/HolyDays.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
melody_test tests/MelodyTest.cpp main/Melody.cpp
regatta_test tests/RegattaTest.cpp main/Regatta.cpp
corners_test tests/CornersTest.cpp main/Corners.cpp main/Air.cpp main/SpaceWeather.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
zones_test tests/ZonesTest.cpp main/Zones.cpp
sync_rules_test tests/SyncRulesTest.cpp main/SyncRules.cpp main/WifiNetworks.cpp main/Zones.cpp
weather_test tests/WeatherTest.cpp main/Weather.cpp main/Sea.cpp main/Air.cpp main/JsonReader.cpp main/Dates.cpp main/OpenMeteo.cpp main/TideLevels.cpp main/WeatherSymbol.cpp
tonight_test tests/TonightTest.cpp main/Tonight.cpp main/Seeing.cpp main/JsonReader.cpp main/SevenTimer.cpp main/StarSymbol.cpp main/Weather.cpp main/Observing.cpp main/Messier.cpp main/Dates.cpp main/Astronomy.cpp
space_weather_test tests/SpaceWeatherTest.cpp main/SpaceWeather.cpp main/NoaaSwpc.cpp main/KpSymbol.cpp main/JsonReader.cpp main/Dates.cpp
tray_test tests/TrayTest.cpp main/Tray.cpp main/TableText.cpp main/Quakes.cpp main/SpaceWeather.cpp main/Weather.cpp
quakes_test tests/QuakesTest.cpp main/Quakes.cpp main/Emsc.cpp main/JsonReader.cpp main/Dates.cpp
asteroids_test tests/AsteroidsTest.cpp main/Asteroids.cpp main/JplCad.cpp main/Launches.cpp main/LaunchLibrary.cpp main/Comet.cpp main/Cobs.cpp main/Astronomy.cpp main/JsonReader.cpp main/Dates.cpp
radar_test tests/RadarTest.cpp main/Radar.cpp main/RadarPicture.cpp main/RainViewer.cpp main/EumetView.cpp main/JsonReader.cpp main/Dates.cpp -x c++ main/Coasts.c
network_log_test tests/NetworkLogTest.cpp main/NetworkLog.cpp
passes_test tests/PassesTest.cpp main/Passes.cpp main/Satellite.cpp main/CelesTrak.cpp main/JsonReader.cpp main/Dates.cpp main/Astronomy.cpp
sky_test tests/SkyTest.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
prayer_test tests/PrayerTest.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
part_order_test tests/PartOrderTest.cpp main/PartOrder.cpp
tally_test tests/TallyTest.cpp main/Tally.cpp main/Morse.cpp
calculator_test tests/CalculatorTest.cpp main/Calculator.cpp main/Units.cpp
tilt_test tests/TiltTest.cpp main/Tilt.cpp
battery_limit_test tests/BatteryLimitTest.cpp main/BatteryLimit.cpp
night_red_test tests/NightRedTest.cpp main/NightRed.cpp
face_config_test tests/FaceConfigTest.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp
face_fit_test tests/FaceFitTest.cpp main/FaceFit.cpp main/FaceConfig.cpp main/SevenSegment.cpp
landscape_test -DCONFIG_WATCH_LANDSCAPE=1 tests/LandscapeTest.cpp main/FaceFit.cpp main/FaceConfig.cpp main/SevenSegment.cpp
face_tap_test tests/FaceTapTest.cpp main/FaceTap.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp
face_text_test tests/FaceTextTest.cpp main/FaceName.cpp main/FaceText.cpp main/Corners.cpp main/Air.cpp main/SpaceWeather.cpp main/FaceTable.cpp main/Tide.cpp main/TideLevels.cpp main/Almanac.cpp main/Planets.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp main/Language.cpp main/Zones.cpp main/Sky.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
aod_small_test tests/AodSmallTest.cpp main/FaceText.cpp main/Corners.cpp main/Air.cpp main/SpaceWeather.cpp main/FaceTable.cpp main/Tide.cpp main/TideLevels.cpp main/Almanac.cpp main/Planets.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp main/Language.cpp main/Zones.cpp main/Sky.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
analog_clock_test tests/AnalogClockTest.cpp main/AnalogClock.cpp -x c++ main/Constellations.c main/AodGlyphs.c main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp
time_faces_test tests/TimeFacesTest.cpp main/TimeFaces.cpp main/KpSymbol.cpp main/Satellite.cpp main/FaceTable.cpp main/Tide.cpp main/TideLevels.cpp main/Zones.cpp main/Earth.cpp -x c++ main/EarthMap.c -x none main/Astrolabe.cpp main/Corners.cpp main/Air.cpp main/SpaceWeather.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp main/Language.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp
milky_way_test tests/MilkyWayTest.cpp main/MilkyWay.cpp main/Astronomy.cpp
seven_segment_test tests/SevenSegmentTest.cpp main/SevenSegment.cpp
table_text_test tests/TableTextTest.cpp main/TableText.cpp
alarms_test tests/AlarmsTest.cpp main/Alarms.cpp main/AlarmIcons.cpp main/Zones.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
portal_form_test tests/PortalFormTest.cpp main/PortalForm.cpp main/WifiNetworks.cpp main/EmergencyCard.cpp main/TableText.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp main/Alarms.cpp main/AlarmIcons.cpp main/Zones.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
astrolabe_test tests/AstrolabeTest.cpp main/Astrolabe.cpp main/Astronomy.cpp
observing_test tests/ObservingTest.cpp main/Observing.cpp main/Messier.cpp main/Optics.cpp main/Astronomy.cpp
navigation_test tests/NavigationTest.cpp main/Almanac.cpp main/Aiming.cpp main/Magnetic.cpp main/Planets.cpp main/Astronomy.cpp
cycle_log_test tests/CycleLogTest.cpp main/CycleLog.cpp
cycle_test tests/CycleTest.cpp main/Cycle.cpp main/CycleLog.cpp
hayiz_test tests/HayizTest.cpp main/Hayiz.cpp main/CycleLog.cpp
corner_news_test tests/CornerNewsTest.cpp main/CornerNews.cpp main/FaceText.cpp main/Corners.cpp main/Air.cpp main/SpaceWeather.cpp main/Passes.cpp main/Satellite.cpp main/FaceTable.cpp main/Tide.cpp main/TideLevels.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp main/Language.cpp main/Zones.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
tide_test tests/TideTest.cpp main/Tide.cpp main/TideLevels.cpp main/OpenMeteo.cpp main/JsonReader.cpp main/Weather.cpp main/Sea.cpp main/Air.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
planets_test tests/PlanetsTest.cpp main/Planets.cpp main/Astronomy.cpp
radio_test tests/RadioTest.cpp main/Radio.cpp main/FMbassy.cpp main/EiBi.cpp main/CsvReader.cpp main/TableText.cpp main/Astronomy.cpp main/Dates.cpp
meteor_showers_test tests/MeteorShowersTest.cpp main/MeteorShowers.cpp main/Astronomy.cpp main/Dates.cpp
sky_names_test tests/SkyNamesTest.cpp main/SkyNames.cpp main/Planets.cpp main/Astronomy.cpp main/Dates.cpp
list_picker_test tests/ListPickerTest.cpp main/ListPickerRules.cpp
raise_detect_test tests/RaiseDetectTest.cpp main/RaiseDetect.cpp
make_corner_table tools/make_corner_table.cpp main/Corners.cpp main/Air.cpp main/SpaceWeather.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Dates.cpp main/Hijri.cpp main/Astronomy.cpp
END
$out/list_picker_test
$out/raise_detect_test tests/raise_left.csv tests/raise_right.csv
$out/cycle_log_test
$out/cycle_test
$out/hayiz_test
$out/holy_days_test
$out/calendars_test
$out/regatta_test
$out/melody_test
$out/corner_news_test
$out/tide_test tests/open_meteo_tide_answer.json tests/open_meteo_no_tide_answer.json
$out/astronomy_test tests/astronomy_reference.csv
$out/hijri_test
$out/corners_test
$out/zones_test
$out/sync_rules_test
$out/weather_test tests/open_meteo_answer.json tests/open_meteo_sea_answer.json tests/open_meteo_no_sea_answer.json tests/open_meteo_air_answer.json
$out/tonight_test tests/seven_timer_answer.json
$out/space_weather_test tests/swpc_kp_answer.json tests/swpc_scales_answer.json tests/swpc_flares_answer.json tests/swpc_wind_answer.json tests/swpc_regions_answer.json
$out/tray_test
$out/radio_test tests/fmbassy_fm.csv tests/fmbassy_stations.csv tests/eibi_b26.csv
$out/quakes_test tests/emsc_answer.json
$out/asteroids_test tests/jpl_cad_answer.json tests/launch_library_answer.json tests/cobs_answer.json tests/cobs_none_answer.json
$out/radar_test tests/rainviewer_answer.json
$out/network_log_test
$out/passes_test tests/celestrak_answer.json tests/pass_reference.csv
$out/sky_test
$out/prayer_test
$out/part_order_test
$out/tally_test
$out/calculator_test
$out/tilt_test
$out/battery_limit_test
$out/night_red_test
$out/face_fit_test
$out/landscape_test
$out/face_config_test tools/portal_preview.py
$out/face_tap_test
$out/face_text_test
$out/seven_segment_test
$out/aod_small_test main/AodGlyphs.c
$out/analog_clock_test
$out/time_faces_test
$out/milky_way_test
$out/table_text_test
$out/alarms_test
$out/portal_form_test tests/portal_save_form.txt
$out/astrolabe_test tests/astrolabe_reference.csv
$out/observing_test tests/observing_reference.csv
$out/navigation_test tests/navigation_reference.csv tests/wmm2025_test_values.txt
$out/meteor_showers_test
$out/sky_names_test
$out/planets_test tests/planet_reference.csv tests/planet_risings.csv tests/planet_arcs.csv
# main/CornerTable.c must be what the corner geometry gives today.
$out/make_corner_table > $out/CornerTable.c
if cmp -s $out/CornerTable.c main/CornerTable.c; then
    echo "Corner table: up to date"
else
    echo "Corner table: stale, run $out/make_corner_table > main/CornerTable.c"
    exit 1
fi
if [ -n "$SANITIZE" ]; then
    g++ -std=c++17 $flags -Wall -Wextra -I main -o $out/fuzz_test tests/FuzzTest.cpp main/FMbassy.cpp main/EiBi.cpp main/Radio.cpp main/CsvReader.cpp main/JsonReader.cpp main/OpenMeteo.cpp \
        main/SevenTimer.cpp main/CelesTrak.cpp main/NoaaSwpc.cpp main/Emsc.cpp main/JplCad.cpp main/Cobs.cpp main/LaunchLibrary.cpp \
        main/RainViewer.cpp main/RadarPicture.cpp main/Radar.cpp main/Dates.cpp main/Weather.cpp main/Sea.cpp main/Air.cpp main/TideLevels.cpp main/Seeing.cpp \
        main/Satellite.cpp main/SpaceWeather.cpp main/Quakes.cpp main/Asteroids.cpp main/Comet.cpp main/Launches.cpp \
        main/Astronomy.cpp main/FaceConfig.cpp main/FaceFit.cpp main/SevenSegment.cpp main/Alarms.cpp main/AlarmIcons.cpp \
        main/Zones.cpp main/Sky.cpp main/Almanac.cpp main/Planets.cpp main/MilkyWay.cpp main/Hijri.cpp \
        main/PortalForm.cpp main/WifiNetworks.cpp main/EmergencyCard.cpp main/TableText.cpp \
        -x c++ main/Coasts.c -x none -lz
    # Other seeds than last time: the date counts.
    first=$(date +%s)
    seq "$first" $((first + 7)) | xargs -P 8 -I{} $out/fuzz_test {} "${FUZZ_SECONDS:-20}"
fi
if [ -n "$COVERAGE" ]; then
    gcovr --root . --filter main/ --gcov-ignore-parse-errors=all --merge-mode-functions=merge-use-line-min $out \
        --json-summary $out/summary.json > /dev/null
    python3 tests/coverage_summary.py $out/summary.json
fi
