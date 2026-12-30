#include "Tray.h"

#include <cstdio>

#include "TableText.h"

static const int64_t s_newSeconds = 86400;
static const int s_stormHours = 12;
static const int s_gale = 62;  // km/h, Beaufort 8
static const int s_stormKp = 5;
static const int s_letterWidth = 16;

// The start of the magnetic storm that lasts at `now`.
static int64_t stormStart( const SpaceWeather::Magnetic &magnetic, int64_t now )
{
    int step = magnetic.stepAt( now );
    if ( step < 0 || magnetic.kpAt( now ) < s_stormKp ) {
        return 0;
    }
    while ( step > 0 && ( magnetic.steps[step - 1] + 5 ) / 10 >= s_stormKp ) {
        --step;
    }
    return magnetic.firstStep + step * static_cast<int64_t>( SpaceWeather::Magnetic::StepSeconds );
}

static int64_t weatherStorm( const Weather &weather, int64_t now )
{
    const int first = weather.hourAt( now );
    for ( int i = first; first >= 0 && i < weather.hourCount && i <= first + s_stormHours; ++i ) {
        const Weather::Hour &hour = weather.hours[i];
        if ( hour.kind == Weather::Thunderstorm || hour.heavy || ( hour.wind != Weather::Unknown && hour.wind >= s_gale ) ) {
            return weather.firstHour + i * 3600LL;
        }
    }
    return 0;
}

int64_t Tray::event( Sign sign, const Input &input, int64_t now )
{
    if ( sign == QuakeSign && input.quakes != nullptr && input.quakes->isFresh( now ) && input.quakes->count > 0 ) {
        const int64_t newest = input.quakes->list[0].time;
        return now - newest < s_newSeconds ? newest : 0;
    }
    if ( sign == SpaceSign ) {
        const int64_t storm = input.magnetic != nullptr ? stormStart( *input.magnetic, now ) : 0;
        const bool flare = input.sun != nullptr && input.sun->isFresh( now ) && input.sun->flareClass == 'X' && now - input.sun->flareAt < s_newSeconds;
        return flare && input.sun->flareAt > storm ? input.sun->flareAt : storm;
    }
    if ( sign == StormSign && input.weather != nullptr ) {
        return weatherStorm( *input.weather, now );
    }
    if ( sign == TimerSign && input.timerRunning ) {
        return now;
    }
    return sign == UpdateSign && input.updateLateAt != 0 && now >= input.updateLateAt ? input.updateLateAt : 0;
}

int Tray::list( const Input &input, const FaceConfig::Page &page, int64_t now, Sign signs[MaxSigns] )
{
    bool shownAlready[SignCount] = {};
    for ( int i = 0; i < 4; ++i ) {
        const int item = page.items[FaceConfig::TopLeft + i];
        shownAlready[SpaceSign] = shownAlready[SpaceSign] || item == FaceConfig::KpIcon;
        shownAlready[TimerSign] = shownAlready[TimerSign] || FaceConfig::isTimeIcon( item );
        shownAlready[UpdateSign] = shownAlready[UpdateSign] || item == FaceConfig::WifiIcon;
    }
    // The Kp icon tells of a storm, not of a flare.
    Input rest = input;
    if ( shownAlready[SpaceSign] ) {
        rest.magnetic = nullptr;
        shownAlready[SpaceSign] = false;
    }
    int count = 0;
    for ( int i = 0; i < SignCount && count < MaxSigns; ++i ) {
        const Sign sign = static_cast<Sign>( i );
        const int64_t at = event( sign, rest, now );
        const bool wanted = at != 0 && !shownAlready[i] && ( input.seen == nullptr || at > input.seen->until[i] );
        if ( input.forced != 0 ? ( input.forced & 1 << i ) != 0 : wanted ) {
            signs[count++] = sign;
        }
    }
    return count;
}

bool Tray::look( Sign sign, const Input &input, int64_t now )
{
    // The running timer's sign stays: it tells of the present.
    int64_t at = sign == TimerSign ? 0 : event( sign, input, now );
    if ( at == 0 || input.seen == nullptr || at <= input.seen->until[sign] ) {
        return false;
    }
    // The coming hours of the same storm bring no new sign.
    input.seen->until[sign] = sign == StormSign ? at + s_stormHours * 3600 : at;
    return true;
}

int Tray::fit( char *text, int size, int count, int &letters )
{
    letters = 0;
    for ( const char *c = text; *c != '\0'; ++c ) {
        letters += ( *c & 0xC0 ) != 0x80 ? 1 : 0;
    }
    if ( count == 0 ) {
        return 0;
    }
    if ( letters > MostLetters ) {
        char whole[64];
        snprintf( whole, sizeof( whole ), "%s", text );
        TableText::fitWithDots( whole, MostLetters, text, size );
        letters = MostLetters;
    }
    return letters > 6 && count > 2 ? 2 : count;
}

void Tray::place( int index, int count, int letters, int &x, int &y )
{
    int away = 0;
    int side = index % 2 == 0 ? -1 : 1;
    if ( letters > 0 ) {
        away = letters * s_letterWidth / 2 + 19 + index / 2 * 30;
    } else if ( count % 2 == 0 ) {
        away = 17 + index / 2 * 34;
    } else {
        away = ( index + 1 ) / 2 * 34;
    }
    x = FaceConfig::CentreX + side * away;
    y = FaceConfig::TextY[FaceConfig::TopEdge] + ( away > 70 ? ( away - 70 ) * 8 / 27 : 0 );
}

int Tray::points( Sign sign, int line, int8_t x[MaxPoints], int8_t y[MaxPoints] )
{
    struct Line
    {
        uint8_t sign;
        uint8_t count;
        int8_t points[MaxPoints][2];
    };
    static const Line s_lines[] = {
        { QuakeSign, 8, { { -15, 0 }, { -9, 0 }, { -6, -7 }, { -1, 10 }, { 4, -10 }, { 8, 4 }, { 10, 0 }, { 15, 0 } } },
        // The field lines of the Kp icon around a small Sun.
        { SpaceSign, 4, { { -6, -6 }, { -8, -2 }, { -8, 2 }, { -6, 6 } } },
        { SpaceSign, 4, { { 6, -6 }, { 8, -2 }, { 8, 2 }, { 6, 6 } } },
        { SpaceSign, 4, { { -10, -10 }, { -13, -4 }, { -13, 4 }, { -10, 10 } } },
        { SpaceSign, 4, { { 10, -10 }, { 13, -4 }, { 13, 4 }, { 10, 10 } } },
        { SpaceSign, 5, { { -2, -1 }, { 0, -2 }, { 2, 0 }, { 0, 2 }, { -2, 1 } } },
        // A bolt.
        { StormSign, 7, { { 3, -12 }, { -8, 2 }, { -1, 2 }, { -4, 12 }, { 8, -3 }, { 1, -3 }, { 3, -12 } } },
        { StormSign, 4, { { 0, -6 }, { -4, 0 }, { 3, 0 }, { -1, 6 } } },
        // An hourglass.
        { TimerSign, 5, { { -8, -11 }, { 8, -11 }, { -8, 11 }, { 8, 11 }, { -8, -11 } } },
        // The Wi-Fi's fan, crossed out.
        { UpdateSign, 5, { { -12, -2 }, { -7, -7 }, { 0, -9 }, { 7, -7 }, { 12, -2 } } },
        { UpdateSign, 3, { { -6, 3 }, { 0, 0 }, { 6, 3 } } },
        { UpdateSign, 2, { { 0, 8 }, { 0, 9 } } },
        { UpdateSign, 2, { { -9, 10 }, { 9, -11 } } } };
    for ( int i = 0; i < static_cast<int>( sizeof( s_lines ) / sizeof( s_lines[0] ) ); ++i ) {
        if ( s_lines[i].sign == sign && line-- == 0 ) {
            for ( int k = 0; k < s_lines[i].count; ++k ) {
                x[k] = s_lines[i].points[k][0];
                y[k] = s_lines[i].points[k][1];
            }
            return s_lines[i].count;
        }
    }
    return 0;
}
