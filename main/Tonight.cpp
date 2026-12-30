#include "Tonight.h"

#include <cmath>

#include "Observing.h"

static const int s_hour = 3600;
static const int s_day = 86400;
static const double s_twilight = -6;         // degrees: the Sun's altitude for a night without darkness
static const double s_moonHorizon = -0.833;  // the upper limb with refraction (the position is topocentric)
static const int s_moonStep = 10 * 60;
// For a suitable night: so much clear dark time, or most of a shorter one. For a partly suitable one an hour, or half.
static const int s_goodTime = 3 * s_hour;

// Degrees above the horizon where the Moon rises and sets.
static double moonHeight( int64_t time, const Astronomy::Observer &observer )
{
    return Astronomy::moonPosition( time, observer ).altitude - s_moonHorizon;
}

static Tonight::Night nightAfter( int64_t noon, const Astronomy::Observer &observer )
{
    Tonight::Night night = {};
    night.noon = noon;
    night.latitude = static_cast<float>( observer.latitude );
    night.longitude = static_cast<float>( observer.longitude );
    const Observing::Night dark = Observing::night( noon, observer );
    const int64_t midnight = noon + s_day / 2;
    night.dark = dark.dark;
    night.usable = dark.dark || Astronomy::sunPosition( midnight, observer ).altitude < s_twilight;
    night.start = dark.dark ? dark.dusk : midnight - 2 * s_hour;
    night.end = dark.dark ? dark.dawn : midnight + 2 * s_hour;
    night.moonPercent = static_cast<uint8_t>( std::lround( Astronomy::moonIllumination( ( night.start + night.end ) / 2 ) * 100 ) );
    double height = moonHeight( night.start, observer );
    const bool up = height > 0;
    night.moon = up ? Tonight::MoonUp : Tonight::MoonDown;
    int64_t next = 0;
    for ( int64_t t = night.start; t < night.end; t = next ) {
        next = t + static_cast<int64_t>( Astronomy::stepsOnSide( height, s_moonStep ) ) * s_moonStep;
        height = moonHeight( next, observer );
        if ( ( height > 0 ) == up ) {
            continue;
        }
        // Halved to the minute.
        int64_t before = t;
        int64_t after = next;
        while ( after - before > 30 ) {
            const int64_t middle = ( before + after ) / 2;
            ( ( moonHeight( middle, observer ) > 0 ) == up ? before : after ) = middle;
        }
        if ( after < night.end ) {
            night.moon = up ? Tonight::MoonSets : Tonight::MoonRises;
            night.moonTime = after;
        }
        break;
    }
    return night;
}

bool Tonight::follow( Night &night, int64_t now, const Astronomy::Observer &observer )
{
    // The last mean noon of the place.
    const int64_t shift = static_cast<int64_t>( observer.longitude * 240 ) + s_day / 2;
    const int64_t noon = ( now + shift ) / s_day * s_day - shift;
    const bool here = night.latitude == static_cast<float>( observer.latitude ) && night.longitude == static_cast<float>( observer.longitude );
    if ( night.noon != 0 && here && ( ( night.noon == noon && now < night.end ) || night.noon == noon + s_day ) ) {
        return false;
    }
    night = nightAfter( noon, observer );
    if ( now >= night.end ) {
        night = nightAfter( noon + s_day, observer );
    }
    return true;
}

Tonight::Forecast Tonight::judge( const Data &data, const Weather *weather, int64_t now )
{
    Forecast result = {};
    result.air = { Seeing::Unknown, Seeing::Unknown };
    const Night &night = data.night;
    if ( weather == nullptr || night.noon == 0 || weather->hourAt( now ) < 0 ) {
        return result;
    }
    result.firstCell = night.start / s_hour * s_hour - s_hour;
    result.cellCount = static_cast<int>( ( night.end - result.firstCell + s_hour - 1 ) / s_hour ) + 1;
    result.cellCount = result.cellCount < MaxCells ? result.cellCount : MaxCells;
    const int64_t from = now > night.start ? now : night.start;
    bool known = false;
    int64_t runStart = 0;
    int64_t longest = 0;
    for ( int i = 0; i < result.cellCount; ++i ) {
        const int64_t start = result.firstCell + i * s_hour;
        const int64_t index = start >= weather->firstHour ? ( start - weather->firstHour ) / s_hour : -1;
        const uint8_t cloud = index >= 0 && index < weather->hourCount ? weather->hours[index].cloud : Weather::Unknown;
        result.clouds[i] = cloud;
        // Only the dark time still to come counts.
        const bool counts = start + s_hour > from && start < night.end;
        known = known || ( counts && cloud != Weather::Unknown );
        if ( !counts || cloud > ClearCloud ) {
            runStart = 0;
            continue;
        }
        runStart = runStart != 0 ? runStart : start;
        const int64_t length = ( start + s_hour < night.end ? start + s_hour : night.end ) - ( runStart > from ? runStart : from );
        if ( length > longest ) {
            longest = length;
            result.clearStart = runStart;
            result.clearEnd = start + s_hour;
        }
    }
    if ( !known ) {
        return result;
    }
    const int64_t middle = longest > 0 ? ( result.clearStart + result.clearEnd ) / 2 : ( from + night.end ) / 2;
    if ( data.seeing.latitude == weather->latitude && data.seeing.longitude == weather->longitude ) {
        result.air = data.seeing.at( middle, now );
    }
    const int64_t left = night.end - from;
    const int64_t good = left * 3 / 4 < s_goodTime ? left * 3 / 4 : s_goodTime;
    const int64_t some = left / 2 < s_hour ? left / 2 : s_hour;
    const bool poorAir = result.air.seeing == Seeing::Poor || result.air.transparency == Seeing::Poor;
    if ( !night.usable || longest < some || longest == 0 ) {
        result.verdict = Unsuitable;
    } else {
        result.verdict = longest >= good && night.dark && !poorAir ? Suitable : Partly;
    }
    return result;
}
