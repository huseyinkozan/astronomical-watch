#include "WeatherSymbol.h"

#include <cmath>

namespace {

struct List
{
    WeatherSymbol::Part *parts;
    int count;

    void add( WeatherSymbol::Shape shape, WeatherSymbol::Colour colour, float x0, float y0, float x1, float y1, float size )
    {
        if ( count < WeatherSymbol::MaxParts ) {
            parts[count++] = { shape, colour, x0, y0, x1, y1, size };
        }
    }
};

void addBody( List &list, bool night, float x, float y, float s )
{
    if ( night ) {
        list.add( WeatherSymbol::Disc, WeatherSymbol::Moon, x, y, 0, 0, s * 0.3f );
        list.add( WeatherSymbol::Disc, WeatherSymbol::Background, x + s * 0.15f, y - s * 0.08f, 0, 0, s * 0.27f );
        return;
    }
    list.add( WeatherSymbol::Disc, WeatherSymbol::Sun, x, y, 0, 0, s * 0.22f );
    for ( int i = 0; i < 8; ++i ) {
        const float a = static_cast<float>( i * M_PI / 4 );
        list.add( WeatherSymbol::Line, WeatherSymbol::Sun, x + std::cos( a ) * s * 0.32f, y + std::sin( a ) * s * 0.32f,
                  x + std::cos( a ) * s * 0.45f, y + std::sin( a ) * s * 0.45f, std::fmax( 2.0f, s * 0.05f ) );
    }
}

// `edge` wider on every side.
void addCloud( List &list, WeatherSymbol::Colour colour, float x, float y, float s, float edge = 0 )
{
    list.add( WeatherSymbol::Disc, colour, x - s * 0.2f, y + s * 0.05f, 0, 0, s * 0.17f + edge );
    list.add( WeatherSymbol::Disc, colour, x + s * 0.03f, y - s * 0.08f, 0, 0, s * 0.24f + edge );
    list.add( WeatherSymbol::Disc, colour, x + s * 0.26f, y + s * 0.06f, 0, 0, s * 0.16f + edge );
    list.add( WeatherSymbol::Box, colour, x - s * 0.2f, y + s * 0.02f - edge, x + s * 0.26f, y + s * 0.22f + edge, 0 );
}

}  // namespace

int WeatherSymbol::parts( Weather::Kind kind, bool night, float size, Part parts[MaxParts] )
{
    List list = { parts, 0 };
    const float s = size;
    if ( kind == Weather::Clear || kind == Weather::MostlyClear ) {
        addBody( list, night, 0, 0, s );
        return list.count;
    }
    if ( kind == Weather::PartlyCloudy ) {
        addBody( list, night, -s * 0.16f, -s * 0.14f, s * 0.8f );
        addCloud( list, Background, s * 0.08f, s * 0.1f, s * 0.8f, std::fmax( 2.0f, s * 0.04f ) );
        addCloud( list, LightCloud, s * 0.08f, s * 0.1f, s * 0.8f );
        return list.count;
    }
    if ( kind == Weather::Overcast ) {
        addCloud( list, LightCloud, 0, 0, s * 0.95f );
        return list.count;
    }
    addCloud( list, DarkCloud, 0, -s * 0.1f, s * 0.95f );
    const float line = std::fmax( 2.0f, s * 0.05f );
    if ( kind == Weather::Fog ) {
        for ( int i = 0; i < 2; ++i ) {
            const float y = s * ( 0.23f + 0.13f * i );
            list.add( Line, LightCloud, -s * ( 0.32f - 0.1f * i ), y, s * ( 0.32f - 0.1f * i ), y, line );
        }
    } else if ( kind == Weather::Snow || kind == Weather::SnowShowers ) {
        for ( int i = 0; i < 3; ++i ) {
            list.add( Disc, Ice, s * ( -0.2f + 0.2f * i ), s * ( i == 1 ? 0.37f : 0.25f ), 0, 0, std::fmax( 2.0f, s * 0.045f ) );
        }
    } else if ( kind == Weather::Thunderstorm ) {
        list.add( Line, Bolt, s * 0.06f, s * 0.12f, -s * 0.06f, s * 0.27f, line * 1.3f );
        list.add( Line, Bolt, -s * 0.06f, s * 0.27f, s * 0.08f, s * 0.27f, line * 1.3f );
        list.add( Line, Bolt, s * 0.08f, s * 0.27f, -s * 0.04f, s * 0.43f, line * 1.3f );
    } else {
        // A drizzle's drops are shorter.
        const float length = kind == Weather::Drizzle ? 0.09f : 0.18f;
        for ( int i = 0; i < 3; ++i ) {
            const float x = s * ( -0.18f + 0.22f * i );
            list.add( Line, Water, x, s * 0.2f, x - s * length * 0.4f, s * ( 0.2f + length ), line );
        }
    }
    return list.count;
}
