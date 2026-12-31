#include "CornerNews.h"

#include <cmath>
#include <cstdio>

#include "Dates.h"
#include "Language.h"

static const int s_daySeconds = 86400;

bool CornerNews::isNote( int cornerItem )
{
    return cornerItem == FaceConfig::AirIcon || cornerItem == FaceConfig::StationIcon || cornerItem == FaceConfig::ShowerIcon;
}

int64_t CornerNews::nextPass( const Source &source, int64_t now )
{
    Passes::Coming coming = {};
    if ( Passes::coming( source.stations, now, &coming, 1 ) == 0 ) {
        return 0;
    }
    const Passes::List &list = source.stations[coming.station]->list;
    const int64_t time = list.from + list.passes[coming.pass].times[Passes::Appears];
    return time - now < s_daySeconds ? time : 0;
}

static void clockText( int64_t time, int utcOffsetMinutes, char *text, int size )
{
    const int minute = static_cast<int>( ( time / 60 + utcOffsetMinutes ) % 1440 );
    snprintf( text, size, "%02d:%02d", minute / 60, minute % 60 );
}

bool CornerNews::note( int cornerItem, const Source &source, const FaceTable &table, int64_t now, int utcOffsetMinutes, Note &note )
{
    note = {};
    note.band = -1;
    note.lit = true;
    if ( cornerItem == FaceConfig::AirIcon ) {
        const int hour = source.air != nullptr ? source.air->hourAt( now ) : -1;
        if ( hour < 0 || source.air->hours[hour].index == Air::Unknown ) {
            return false;
        }
        const uint8_t index = source.air->hours[hour].index;
        note.band = Air::bandOf( index );
        snprintf( note.text, sizeof( note.text ), "%d", index );
        return true;
    }
    if ( cornerItem == FaceConfig::StationIcon ) {
        const int64_t time = nextPass( source, now );
        if ( time != 0 ) {
            clockText( time, utcOffsetMinutes, note.text, sizeof( note.text ) );
        }
        return time != 0;
    }
    if ( cornerItem != FaceConfig::ShowerIcon || table.showerBest == 0 || now >= table.showerNoon + s_daySeconds ) {
        return false;
    }
    const int days = Dates::dayOf( table.showerNoon + utcOffsetMinutes * 60 ) - Dates::dayOf( now + utcOffsetMinutes * 60 );
    if ( days > ShowerDays ) {
        return false;
    }
    // From the morning of its day to the next noon.
    note.lit = days <= 0;
    if ( note.lit ) {
        clockText( table.showerBest, utcOffsetMinutes, note.text, sizeof( note.text ) );
    } else {
        snprintf( note.text, sizeof( note.text ), Language::text( Language::ShowerDaysFmt ), days );
    }
    return true;
}

int CornerNews::symbol( int cornerItem, bool lit, WeatherSymbol::Part parts[WeatherSymbol::MaxParts] )
{
    int count = 0;
    if ( cornerItem == FaceConfig::AirIcon ) {
        // Two breaths of wind under the number, one and a half waves each.
        const int steps = 9;
        for ( int line = 0; line < 2; ++line ) {
            const float half = line == 0 ? 19 : 13;
            const float y = 14.0f + line * 8;
            float lastX = -half;
            float lastY = y;
            for ( int i = 1; i <= steps; ++i ) {
                const float x = -half + 2 * half * i / steps;
                const float nextY = y - 2.6f * std::sin( 3 * static_cast<float>( M_PI ) * i / steps );
                parts[count++] = { WeatherSymbol::Line, WeatherSymbol::Water, lastX, lastY, x, nextY, 2 };
                lastX = x;
                lastY = nextY;
            }
        }
    } else if ( cornerItem == FaceConfig::StationIcon ) {
        const float y = SymbolY;
        parts[count++] = { WeatherSymbol::Line, WeatherSymbol::Moon, -22, y, 22, y, 2 };
        // The solar panels, two on each side.
        const float lefts[4] = { -23, -15, 9, 17 };
        for ( int i = 0; i < 4; ++i ) {
            parts[count++] = { WeatherSymbol::Box, WeatherSymbol::Sun, lefts[i], y - 10, lefts[i] + 6, y + 10, 0 };
        }
        parts[count++] = { WeatherSymbol::Box, WeatherSymbol::Moon, -5, y - 5, 5, y + 5, 0 };
    } else if ( cornerItem == FaceConfig::ShowerIcon ) {
        const float x = -11;
        const float y = -2;
        const WeatherSymbol::Colour tail = lit ? WeatherSymbol::Sun : WeatherSymbol::DarkCloud;
        parts[count++] = { WeatherSymbol::Line, tail, x, y, x + 30, y - 18.6f, 3 };
        parts[count++] = { WeatherSymbol::Line, tail, x + 6, y - 7, x + 26, y - 19.4f, 2 };
        parts[count++] = { WeatherSymbol::Line, tail, x + 6, y + 6, x + 24, y - 5.2f, 2 };
        parts[count++] = { WeatherSymbol::Disc, lit ? WeatherSymbol::Moon : WeatherSymbol::DarkCloud, x, y, 0, 0, 4.5f };
    }
    return count;
}

void CornerNews::fill( const Source &source, int64_t now, Corners::Context &context )
{
    const int hour = source.air != nullptr ? source.air->hourAt( now ) : -1;
    context.airIndex = hour >= 0 && source.air->hours[hour].index != Air::Unknown ? source.air->hours[hour].index : -1;
    context.uvTenths = hour >= 0 && source.air->hours[hour].uv != Air::Unknown ? source.air->hours[hour].uv : -1;
    const int kp = source.magnetic != nullptr ? source.magnetic->kpAt( now ) : static_cast<int>( SpaceWeather::Unknown );
    context.kp = kp != SpaceWeather::Unknown ? kp : -1;
    context.nextPass = nextPass( source, now );
}
