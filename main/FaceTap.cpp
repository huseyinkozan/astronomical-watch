#include "FaceTap.h"
#include "Screen.h"

#include <cmath>

namespace {

// A rectangle from (x1, y1) up to, not including, (x2, y2).
struct Box
{
    int x1;
    int y1;
    int x2;
    int y2;
};

bool inside( const Box &box, int x, int y )
{
    return x >= box.x1 && x < box.x2 && y >= box.y1 && y < box.y2;
}

int distance2( int x1, int y1, int x2, int y2 )
{
    return ( x1 - x2 ) * ( x1 - x2 ) + ( y1 - y2 ) * ( y1 - y2 );
}

const int s_w = Screen::Width;
const int s_h = Screen::Height;
const int s_bodyRadius = 26;
const int s_cornerHalf = 32;  // the corner icons' 64 px boxes
// Each corner gauge's L, by corner: along the side edge, then along the top or bottom edge.
const Box s_gaugeZones[4][2] = { { { 0, 0, 34, 150 }, { 34, 0, 120, 38 } },
                                 { { s_w - 34, 0, s_w, 150 }, { s_w - 120, 0, s_w - 34, 38 } },
                                 { { 0, s_h - 150, 34, s_h }, { 34, s_h - 38, 120, s_h } },
                                 { { s_w - 34, s_h - 150, s_w, s_h }, { s_w - 120, s_h - 38, s_w - 34, s_h } } };
const Box s_textZones[FaceConfig::TextSlotCount] = {
    { 120, 8, s_w - 120, 42 }, { 100, 43, s_w - 100, 78 }, { 100, s_h - 78, s_w - 100, s_h - 43 }, { 120, s_h - 42, s_w - 120, s_h - 7 } };
// The ring between the arcs, around the arcs' centre, and the clock's zone around its centre: of a
// normal face, larger on a wide one (FaceConfig::ClockPlace).
const int s_ringInner = 95;
const int s_ringOuter = 155;
const int s_clockHalfWidth = 95;
const int s_clockHalfHeight = 62;

}  // namespace

FaceTap::Target FaceTap::gaugeTarget( int gauge )
{
    switch ( gauge ) {
    case FaceConfig::DayNightGauge:
    case FaceConfig::NextSunriseGauge:
    case FaceConfig::NextSunsetGauge:
    case FaceConfig::SunAltitudeGauge:
        return SunPart;
    case FaceConfig::BatteryGauge:
        return BatteryPart;
    case FaceConfig::MoonPassGauge:
    case FaceConfig::MoonPhaseGauge:
    case FaceConfig::NextMoonriseGauge:
    case FaceConfig::NextMoonsetGauge:
        return MoonPart;
    case FaceConfig::NextPrayerGauge:
        return PrayerPart;
    case FaceConfig::WeekGauge:
    case FaceConfig::MonthGauge:
    case FaceConfig::YearGauge:
        return GregorianPart;
    case FaceConfig::HijriMonthGauge:
        return HijriPart;
    case FaceConfig::DayCounterGauge:
        return DaysPart;
    case FaceConfig::HourGauge:
    case FaceConfig::MinuteGauge:
    case FaceConfig::SecondGauge:
        return TimePart;
    case FaceConfig::TimeoutGauge:
        return SettingsPart;
    case FaceConfig::TideGauge:
        return TidePart;
    case FaceConfig::CycleGauge:
        return CyclePart;
    case FaceConfig::AirGauge:
    case FaceConfig::UvGauge:
        return AirPart;
    case FaceConfig::KpGauge:
        return MagneticPart;
    case FaceConfig::PassGauge:
        return StationPart;
    default:
        return NoTarget;
    }
}

FaceTap::Target FaceTap::cornerTarget( int item, bool stopwatchRunning, bool countdownRunning )
{
    switch ( item ) {
    case FaceConfig::MoonIcon:
    case FaceConfig::MoonAltitudeCorner:
        return MoonPart;
    case FaceConfig::WeekdayIcon:
    case FaceConfig::WeekdayShort:
    case FaceConfig::DayOfMonth:
    case FaceConfig::MonthShort:
        return GregorianPart;
    case FaceConfig::HijriDayOfMonth:
    case FaceConfig::HijriMonthShort:
        return HijriPart;
    case FaceConfig::SunAltitudeCorner:
        return SunPart;
    case FaceConfig::HourCorner:
    case FaceConfig::MinuteCorner:
    case FaceConfig::SecondCorner:
    case FaceConfig::TimeCorner:
        return TimePart;
    case FaceConfig::AlarmDays:
    case FaceConfig::TimeIcon:
    case FaceConfig::TimerGlass:
        // What the icon shows: the timer that runs (the countdown first), else the alarms.
        return countdownRunning ? CountdownPart : ( stopwatchRunning ? StopwatchPart : AlarmsPart );
    case FaceConfig::WifiIcon:
        return SetupPart;
    case FaceConfig::TideIcon:
        return TidePart;
    case FaceConfig::WeatherIcon:
        return WeatherPart;
    case FaceConfig::ObservingIcon:
        return TonightPart;
    case FaceConfig::KpIcon:
        return MagneticPart;
    case FaceConfig::AirIcon:
        return AirPart;
    case FaceConfig::StationIcon:
        return StationPart;
    case FaceConfig::ShowerIcon:
        return MeteorPart;
    case FaceConfig::CycleIcon:
        return CyclePart;
    default:
        return NoTarget;
    }
}

FaceTap::Target FaceTap::textTarget( int item )
{
    switch ( item ) {
    case FaceConfig::LongDate:
    case FaceConfig::ShortDate:
    case FaceConfig::WeekdayText:
    case FaceConfig::DayOfMonthText:
    case FaceConfig::MonthText:
    case FaceConfig::PlanetOfDay:
        return GregorianPart;
    case FaceConfig::HijriDate:
    case FaceConfig::HijriDayText:
    case FaceConfig::HijriMonthText:
        return HijriPart;
    case FaceConfig::NextSunEvent:
    case FaceConfig::SunAltitude:
        return SunPart;
    case FaceConfig::NextPrayer:
        return PrayerPart;
    case FaceConfig::BatteryPercent:
        return BatteryPart;
    case FaceConfig::CityTime:
        return WorldPart;
    case FaceConfig::DayCounter:
        return DaysPart;
    case FaceConfig::MoonAltitude:
        return MoonPart;
    case FaceConfig::TimeText:
    case FaceConfig::DialTime:
    case FaceConfig::Seconds:
    case FaceConfig::HourText:
    case FaceConfig::MinuteText:
    case FaceConfig::PlanetOfHour:
        return TimePart;
    case FaceConfig::EmergencyText:
        return EmergencyPart;
    default:
        return NoTarget;
    }
}

FaceTap::Target FaceTap::at( const Input &input, int x, int y )
{
    const FaceConfig::Page &page = *input.page;
    const bool arcs = page.layout == FaceConfig::FullArcs || page.layout == FaceConfig::HalfArcs;
    if ( arcs ) {
        const int limit = s_bodyRadius * s_bodyRadius;
        const int sun = input.sunShown ? distance2( x, y, input.sunX, input.sunY ) : limit + 1;
        const int moon = input.moonShown ? distance2( x, y, input.moonX, input.moonY ) : limit + 1;
        // The nearer of the two when their circles overlap.
        if ( sun <= limit && sun <= moon ) {
            return SunPart;
        }
        if ( moon <= limit ) {
            return MoonPart;
        }
    }
    for ( int i = 0; i < 4; ++i ) {
        const int item = page.items[FaceConfig::TopLeft + i];
        const int dx = x - FaceConfig::CornerX[i];
        const int dy = y - FaceConfig::CornerY[i];
        const bool inBox = dx >= -s_cornerHalf && dx < s_cornerHalf && dy >= -s_cornerHalf && dy < s_cornerHalf;
        if ( inBox && item != FaceConfig::NoCorner ) {
            return cornerTarget( item, input.stopwatchRunning, input.countdownRunning );
        }
        // A corner without an item belongs to its gauge.
        if ( inBox || inside( s_gaugeZones[i][0], x, y ) || inside( s_gaugeZones[i][1], x, y ) ) {
            return gaugeTarget( input.gauges[i] );
        }
    }
    for ( int i = 0; i < FaceConfig::TextSlotCount; ++i ) {
        if ( inside( s_textZones[i], x, y ) ) {
            return textTarget( page.items[i] );
        }
    }
    const FaceConfig::ClockPlace place = FaceConfig::clockPlace( page );
    // Half arcs: the paths lie over the horizon, the clock below it.
    if ( arcs && ( page.layout == FaceConfig::FullArcs || y <= place.arcY ) ) {
        const float d = std::sqrt( static_cast<float>( distance2( x, y, FaceConfig::CentreX, place.arcY ) ) );
        if ( d >= s_ringInner * place.arcScale && d <= s_ringOuter * place.arcScale ) {
            return SkyPart;
        }
    }
    const float scale = arcs ? place.arcScale : place.analogRadius / 140.0f;
    int halfWidth = static_cast<int>( s_clockHalfWidth * scale );
    int halfHeight = static_cast<int>( s_clockHalfHeight * scale );
    if ( place.digitSet == FaceConfig::TwoLineDigits ) {
        // Both lines.
        halfWidth = s_clockHalfWidth + 20;
        halfHeight = place.digitHeight + FaceConfig::TwoLineGap / 2;
    }
    const Box clock = { FaceConfig::CentreX - halfWidth, place.centreY - halfHeight, FaceConfig::CentreX + halfWidth,
                        place.centreY + halfHeight };
    return inside( clock, x, y ) ? WorldPart : NoTarget;
}
