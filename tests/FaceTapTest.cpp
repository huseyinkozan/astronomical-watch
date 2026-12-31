// Host test of main/FaceTap.cpp. Build and run: sh tests/run_host_tests.sh

#include <cstdio>

#include "FaceTap.h"

static int failures = 0;
static int checks = 0;

static void check( const char *name, int value, int expected )
{
    ++checks;
    if ( value != expected ) {
        printf( "FAIL %s: %d, expected %d\n", name, value, expected );
        ++failures;
    }
}

int main()
{
    FaceConfig::Page page = {};
    page.layout = FaceConfig::FullArcs;
    page.items[FaceConfig::TopEdge] = FaceConfig::LongDate;
    page.items[FaceConfig::TopInner] = FaceConfig::NoText;
    page.items[FaceConfig::BottomInner] = FaceConfig::NextPrayer;
    page.items[FaceConfig::BottomEdge] = FaceConfig::CityTime;
    page.items[FaceConfig::TopLeft] = FaceConfig::MoonIcon;
    page.items[FaceConfig::TopRight] = FaceConfig::NoCorner;
    page.items[FaceConfig::BottomLeft] = FaceConfig::TimeIcon;
    page.items[FaceConfig::BottomRight] = FaceConfig::HijriDayOfMonth;
    const uint8_t gauges[4] = { FaceConfig::DayNightGauge, FaceConfig::BatteryGauge, FaceConfig::MoonPassGauge,
                                FaceConfig::NoGauge };
    FaceTap::Input input = { &page, gauges, true, 205, 101, true, 327, 251, false, false };

    // The bodies first, the nearer one when both are close.
    check( "sun", FaceTap::at( input, 210, 110 ), FaceTap::SunPart );
    check( "moon", FaceTap::at( input, 320, 260 ), FaceTap::MoonPart );
    input.moonX = 220;
    input.moonY = 101;
    check( "nearer body", FaceTap::at( input, 216, 101 ), FaceTap::MoonPart );
    input.moonShown = false;
    check( "hidden body: the ring", FaceTap::at( input, 327, 251 ), FaceTap::SkyPart );

    // Corner icons, and a corner without an item falls through to its gauge.
    check( "moon icon", FaceTap::at( input, 66, 70 ), FaceTap::MoonPart );
    check( "empty corner: battery gauge", FaceTap::at( input, 344, 70 ), FaceTap::BatteryPart );
    check( "time icon: alarms", FaceTap::at( input, 66, 432 ), FaceTap::AlarmsPart );
    input.stopwatchRunning = true;
    check( "time icon: stopwatch", FaceTap::at( input, 66, 432 ), FaceTap::StopwatchPart );
    input.countdownRunning = true;
    check( "time icon: countdown first", FaceTap::at( input, 66, 432 ), FaceTap::CountdownPart );
    check( "hijri day corner", FaceTap::at( input, 344, 432 ), FaceTap::HijriPart );

    // The gauges' L zones, the very corner included; a corner without a gauge does nothing.
    check( "top left corner pixel", FaceTap::at( input, 0, 0 ), FaceTap::SunPart );
    check( "top left along the top", FaceTap::at( input, 110, 20 ), FaceTap::SunPart );
    check( "top right along the side", FaceTap::at( input, 400, 140 ), FaceTap::BatteryPart );
    check( "bottom left", FaceTap::at( input, 20, 480 ), FaceTap::MoonPart );
    check( "bottom right without a gauge", FaceTap::at( input, 400, 500 ), FaceTap::NoTarget );

    // Text slots; an empty one does nothing.
    check( "top edge date", FaceTap::at( input, 205, 25 ), FaceTap::GregorianPart );
    check( "empty top slot", FaceTap::at( input, 205, 60 ), FaceTap::NoTarget );
    check( "bottom prayer", FaceTap::at( input, 205, 442 ), FaceTap::PrayerPart );
    check( "bottom edge city", FaceTap::at( input, 205, 478 ), FaceTap::WorldPart );

    // The ring between the arcs, the clock inside it, nothing between the zones.
    check( "ring", FaceTap::at( input, 205 - 120, 251 ), FaceTap::SkyPart );
    check( "clock", FaceTap::at( input, 205, 251 ), FaceTap::WorldPart );
    check( "outside every zone", FaceTap::at( input, 30, 251 ), FaceTap::NoTarget );

    // The Large template: no bodies and no ring, the clock box only.
    page.layout = FaceConfig::Large;
    input.moonShown = true;
    check( "large: no body", FaceTap::at( input, 210, 110 ), FaceTap::NoTarget );
    check( "large: no ring", FaceTap::at( input, 205 - 120, 251 ), FaceTap::NoTarget );
    check( "large: clock", FaceTap::at( input, 150, 200 ), FaceTap::WorldPart );
    // Two lines: both lines open the world clock.
    page.layout = FaceConfig::TwoLines;
    check( "two lines: the hours", FaceTap::at( input, 205, 160 ), FaceTap::WorldPart );
    check( "two lines: the minutes", FaceTap::at( input, 205, 340 ), FaceTap::WorldPart );
    // Half arcs: the ring is above the horizon only, the clock below it opens the world clock.
    page.layout = FaceConfig::HalfArcs;
    input.moonShown = false;
    check( "half arcs: the clock's lower part", FaceTap::at( input, 205, 335 ), FaceTap::WorldPart );
    page.clock = FaceConfig::AnalogClock;
    page.items[FaceConfig::BottomInner] = FaceConfig::NoText;
    const FaceConfig::ClockPlace dial = FaceConfig::clockPlace( page );
    check( "half arcs wide: the dial's lower half", FaceTap::at( input, 205, dial.centreY + dial.analogRadius / 2 ),
           FaceTap::WorldPart );
    check( "half arcs wide: the ring", FaceTap::at( input, 205 - 130, 232 - 60 ), FaceTap::SkyPart );
    page.clock = FaceConfig::DigitalClock;
    page.items[FaceConfig::BottomInner] = FaceConfig::NextPrayer;
    page.layout = FaceConfig::Large;

    // Every item kind has its target.
    check( "gauge: second", FaceTap::gaugeTarget( FaceConfig::SecondGauge ), FaceTap::TimePart );
    check( "gauge: display timeout", FaceTap::gaugeTarget( FaceConfig::TimeoutGauge ), FaceTap::SettingsPart );
    check( "gauge: cycle", FaceTap::gaugeTarget( FaceConfig::CycleGauge ), FaceTap::CyclePart );
    check( "corner: cycle icon", FaceTap::cornerTarget( FaceConfig::CycleIcon, false, false ), FaceTap::CyclePart );
    check( "gauge: counter", FaceTap::gaugeTarget( FaceConfig::DayCounterGauge ), FaceTap::DaysPart );
    check( "corner: Wi-Fi icon", FaceTap::cornerTarget( FaceConfig::WifiIcon, false, false ), FaceTap::SetupPart );
    check( "corner: old hourglass", FaceTap::cornerTarget( FaceConfig::TimerGlass, false, false ), FaceTap::AlarmsPart );
    check( "corner: old alarm days, stopwatch", FaceTap::cornerTarget( FaceConfig::AlarmDays, true, false ), FaceTap::StopwatchPart );
    check( "text: emergency", FaceTap::textTarget( FaceConfig::EmergencyText ), FaceTap::EmergencyPart );
    check( "text: minute", FaceTap::textTarget( FaceConfig::MinuteText ), FaceTap::TimePart );
    check( "text: none", FaceTap::textTarget( FaceConfig::NoText ), FaceTap::NoTarget );

    // The tide's gauge and wave icon open the Info page's tide part.
    check( "tide gauge opens the tide", FaceTap::gaugeTarget( FaceConfig::TideGauge ), FaceTap::TidePart );
    check( "tide icon opens the tide", FaceTap::cornerTarget( FaceConfig::TideIcon, false, false ), FaceTap::TidePart );
    check( "weather icon opens the weather", FaceTap::cornerTarget( FaceConfig::WeatherIcon, false, false ), FaceTap::WeatherPart );
    check( "observing star opens tonight", FaceTap::cornerTarget( FaceConfig::ObservingIcon, false, false ), FaceTap::TonightPart );
    check( "air icon opens the air", FaceTap::cornerTarget( FaceConfig::AirIcon, false, false ), FaceTap::AirPart );
    check( "station icon opens the passes", FaceTap::cornerTarget( FaceConfig::StationIcon, false, false ), FaceTap::StationPart );
    check( "shower icon opens the showers", FaceTap::cornerTarget( FaceConfig::ShowerIcon, false, false ), FaceTap::MeteorPart );
    check( "UV gauge opens the air", FaceTap::gaugeTarget( FaceConfig::UvGauge ), FaceTap::AirPart );
    check( "air gauge opens the air", FaceTap::gaugeTarget( FaceConfig::AirGauge ), FaceTap::AirPart );
    check( "Kp gauge opens the magnetic field", FaceTap::gaugeTarget( FaceConfig::KpGauge ), FaceTap::MagneticPart );
    check( "pass gauge opens the passes", FaceTap::gaugeTarget( FaceConfig::PassGauge ), FaceTap::StationPart );
    check( "Kp icon opens the magnetic field", FaceTap::cornerTarget( FaceConfig::KpIcon, false, false ), FaceTap::MagneticPart );
    // A wide Full arcs page (no inner texts): the ring between the arcs grows with them.
    page.layout = FaceConfig::FullArcs;
    FaceConfig::Page widePage = page;
    widePage.items[FaceConfig::BottomInner] = FaceConfig::NoText;
    FaceTap::Input wideInput = input;
    wideInput.page = &widePage;
    const float scale = FaceConfig::clockPlace( widePage ).arcScale;
    const int ringX = 205 - static_cast<int>( 150 * scale - 3 );
    check( "wide: the grown ring", FaceTap::at( wideInput, ringX, 251 ), FaceTap::SkyPart );
    check( "normal: outside the ring", FaceTap::at( input, ringX, 251 ), FaceTap::NoTarget );

    printf( "Face tap: %d checks, %d failures\n", checks, failures );
    return failures == 0 ? 0 : 1;
}
