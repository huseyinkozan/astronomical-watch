#include "PlanetPages.h"
#include "Dates.h"
#include "Fonts.h"
#include "Language.h"
#include "PageDraw.h"
#include "Screen.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

// Colours of Planets::Body; the Earth blue, Neptune violet so that the two stay apart. The tables
// write the names in them, so they are the key to the two drawings.
const uint32_t s_colours[Planets::BodyCount] = { 0xAAAAAA, 0xF0E1AA, 0x5A8CFF, 0xE65A3C,
                                                 0xE1BE8C, 0xDCBE6E, 0x96D7E1, 0x8C78FF };
const uint8_t s_orbitDotRadius[Planets::BodyCount] = { 3, 4, 5, 4, 7, 6, 5, 5 };
// Uranus and Neptune small in the sky: the eye does not see them.
const uint8_t s_skyDotRadius[Planets::BodyCount] = { 3, 4, 0, 4, 6, 5, 2, 2 };
const uint32_t s_sunColour = 0xFFD040;
const uint32_t s_moonColour = 0xDCE1EB;
const uint32_t s_lineColour = 0x5A5A5A;
const uint32_t s_dimLineColour = 0x373737;
const uint32_t s_orbitUpColour = 0x828282;  // an orbit's part above the horizon
const uint32_t s_grey = 0xA0A0A0;
const uint32_t s_nameLineColour = 0x787878;
const uint32_t s_dimNameLineColour = 0x4B4B4B;

// Mean distances (AU): the orbits on a logarithmic scale from Mercury's 30 px to Neptune's 180 px,
// so that all eight fit and the inner ones stay apart (the owner's choice over a square root).
const double s_meanDistance[Planets::BodyCount] = { 0.387, 0.723, 1.0, 1.524, 5.203, 9.537, 19.19, 30.07 };
const double s_innerOrbitPx = 30;
const double s_outerOrbitPx = Screen::fit( 180, 170 );

double orbitRadius( int body )
{
    const double scale = ( s_outerOrbitPx - s_innerOrbitPx ) / std::log( s_meanDistance[Planets::Neptune] / s_meanDistance[Planets::Mercury] );
    return s_innerOrbitPx + scale * std::log( s_meanDistance[body] / s_meanDistance[Planets::Mercury] );
}
// The sky: the sphere seen from the south, as a circle; its centre where the orbits' is.
const double s_skyRadius = Screen::fit( 160, 150 );
const int s_centreY = Screen::fit( 253, 208 );  // in the part, below its top padding: 12 more on the screen

// The planets in the tables, in Planets::Body order without the Earth.
const int s_planetCount = 7;
const Planets::Body s_planets[s_planetCount] = { Planets::Mercury, Planets::Venus,  Planets::Mars,   Planets::Jupiter,
                                                 Planets::Saturn,  Planets::Uranus, Planets::Neptune };
const Language::Text s_names[s_planetCount] = { Language::PlanetMercury, Language::PlanetVenus,  Language::PlanetMars,
                                                Language::PlanetJupiter, Language::PlanetSaturn, Language::PlanetUranus,
                                                Language::PlanetNeptune };

uint32_t dimmed( uint32_t rgb, int percent )
{
    const uint32_t r = ( ( rgb >> 16 ) & 0xFF ) * percent / 100;
    const uint32_t g = ( ( rgb >> 8 ) & 0xFF ) * percent / 100;
    const uint32_t b = ( rgb & 0xFF ) * percent / 100;
    return ( r << 16 ) | ( g << 8 ) | b;
}

// Below the horizon: a body in about a third of its colour, as the dim half of the orbits; its
// name brighter, to stay readable.
const int s_dimBody = 35;
const int s_dimName = 60;

// The names on the sky: small, as up to seven of them share the circle.
const lv_font_t *const s_nameFont = &jetbrains_mono_16;
const int s_nameHeight = 17;  // the letters' own, less than the font's line

TablePart::Layout tableLayout( const char *title )
{
    // As the information page's tables: a 160 px name and two 105 px values, centred.
    TablePart::Layout layout = { title, 1 + s_planetCount, {}, -1, TablePart::Pitch, TablePart::Pitch, 20, 160, 180, 105,
                                 0, TablePart::MaxHeight };
    for ( int i = 0; i < 1 + s_planetCount; ++i ) {
        layout.kinds[i] = TablePart::TwoValues;
    }
    return layout;
}

void drawDot( lv_layer_t *layer, int x, int y, int radius, uint32_t colour )
{
    lv_draw_rect_dsc_t disc;
    lv_draw_rect_dsc_init( &disc );
    disc.bg_color = lv_color_hex( colour );
    disc.radius = LV_RADIUS_CIRCLE;
    const lv_area_t area = { x - radius, y - radius, x + radius, y + radius };
    lv_draw_rect( layer, &disc, &area );
}

void drawCircle( lv_layer_t *layer, int cx, int cy, int radius, int from, int to, uint32_t colour, int width )
{
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init( &arc );
    arc.center.x = cx;
    arc.center.y = cy;
    arc.radius = static_cast<uint16_t>( radius );
    arc.start_angle = from;
    arc.end_angle = to;
    arc.width = width;
    arc.color = lv_color_hex( colour );
    lv_draw_arc( layer, &arc );
}

// "HH:MM" of a Unix time in local time, rounded to the minute, or "--:--".
void formatTime( char *text, size_t size, const Astronomy::Event &event, int utcOffsetMinutes )
{
    if ( !event.occurs ) {
        snprintf( text, size, "--:--" );
        return;
    }
    int64_t seconds = ( event.time + static_cast<int64_t>( utcOffsetMinutes ) * 60 ) % 86400;
    if ( seconds < 0 ) {
        seconds += 86400;
    }
    const int minutes = static_cast<int>( ( seconds + 30 ) / 60 ) % ( 24 * 60 );
    snprintf( text, size, "%02d:%02d", minutes / 60, minutes % 60 );
}

bool sameObserver( const Astronomy::Observer &a, const Astronomy::Observer &b )
{
    return a.latitude == b.latitude && a.longitude == b.longitude;
}

}  // namespace

static lv_obj_t *createDrawing( lv_obj_t *part, lv_event_cb_t onDraw, void *user )
{
    lv_obj_t *object = lv_obj_create( part );
    if ( object == nullptr ) {
        return nullptr;
    }
    lv_obj_remove_style_all( object );
    lv_obj_set_size( object, LV_PCT( 100 ), LV_PCT( 100 ) );
    lv_obj_set_clickable( object, false );
    lv_obj_set_scrollable( object, false );
    lv_obj_add_event_cb( object, onDraw, LV_EVENT_DRAW_MAIN, user );
    return object;
}

void PlanetPages::build( lv_obj_t *tile )
{
    m_stack.build( tile, PartCount, Language::text( Language::PlanetsPageName ) );
    m_orbits = createDrawing( m_stack.part( OrbitsPart ), onDrawOrbits, this );
    m_sky = createDrawing( m_stack.part( SkyPart ), onDrawSky, this );
    m_meteors = PageDraw::drawing( m_stack.part( MeteorPart ), 0, onDrawMeteors, this );

    m_riseSet.text().set( 0, 1, Language::text( Language::Rise ) );
    m_riseSet.text().set( 0, 2, Language::text( Language::Set ) );
    m_riseSet.text().setColours( 0, TableText::Grey, TableText::Grey );
    m_distance.text().set( 0, 1, Language::text( Language::AstronomicalUnit ) );
    m_distance.text().set( 0, 2, Language::text( Language::LightTime ) );
    m_distance.text().setColours( 0, TableText::Grey, TableText::Grey );
    for ( int i = 0; i < s_planetCount; ++i ) {
        const uint32_t colour = s_colours[s_planets[i]];
        m_riseSet.text().set( 1 + i, 0, Language::text( s_names[i] ) );
        m_riseSet.text().setColours( 1 + i, colour, TableText::White );
        m_distance.text().set( 1 + i, 0, Language::text( s_names[i] ) );
        m_distance.text().setColours( 1 + i, colour, TableText::White );
    }
    m_riseSet.build( m_stack.part( RiseSetPart ), tableLayout( Language::text( Language::RiseAndSet ) ) );
    m_distance.build( m_stack.part( DistancePart ), tableLayout( Language::text( Language::Distance ) ) );
    m_built = true;
    m_placedMinute = -1;
    fillRiseSet();
    if ( m_now != 0 ) {
        place();
    }
}

void PlanetPages::forget()
{
    m_stack.forget();
    m_riseSet.forget();
    m_distance.forget();
    m_orbits = nullptr;
    m_sky = nullptr;
    m_meteors = nullptr;
    m_built = false;
}

StackPage &PlanetPages::stack()
{
    return m_stack;
}

void PlanetPages::show( int64_t now, const Astronomy::Observer &observer, int utcOffsetMinutes, bool located )
{
    const bool moved = !sameObserver( observer, m_observer ) || located != m_located || utcOffsetMinutes != m_offsetMinutes;
    m_now = now;
    m_observer = observer;
    m_located = located;
    if ( utcOffsetMinutes != m_offsetMinutes ) {
        m_offsetMinutes = utcOffsetMinutes;
        fillRiseSet();
    }
    if ( m_built && ( moved || now / 60 != m_placedMinute ) ) {
        place();
    }
}

// The bodies' places on both drawings and the distances, once a minute.
void PlanetPages::place()
{
    m_placedMinute = m_now / 60;
    const double degree = M_PI / 180;
    const double cx = 205;
    for ( int i = 0; i < Planets::BodyCount; ++i ) {
        const Planets::Heliocentric helio = Planets::heliocentric( static_cast<Planets::Body>( i ), m_now );
        const double r = orbitRadius( i );
        // Seen from the ecliptic's north: anticlockwise, the vernal equinox to the right.
        Dot &dot = m_orbitDots[i];
        dot.x = static_cast<int16_t>( lround( cx + r * std::cos( helio.longitude * degree ) ) );
        dot.y = static_cast<int16_t>( lround( s_centreY - r * std::sin( helio.longitude * degree ) ) );
        dot.radius = s_orbitDotRadius[i];
        dot.colour = s_colours[i];
        dot.ring = i == Planets::Saturn;
    }
    const double earthLongitude = Planets::heliocentric( Planets::Earth, m_now ).longitude;
    m_overhead = Planets::overheadLongitude( m_now, m_observer );
    for ( int i = 0; i < Planets::BodyCount; ++i ) {
        m_halfArcs[i] = Planets::halfArcAbove( s_meanDistance[i], s_meanDistance[Planets::Earth], earthLongitude, m_overhead );
    }

    // The sky: the Sun and the Moon first, so that the small planets stay on top.
    Astronomy::Position positions[SkyBodies] = {};
    uint32_t colours[SkyBodies] = {};
    uint8_t radii[SkyBodies] = {};
    int count = 0;
    positions[count] = Astronomy::sunPosition( m_now, m_observer );
    colours[count] = s_sunColour;
    radii[count++] = 8;
    positions[count] = Astronomy::moonPosition( m_now, m_observer );
    colours[count] = s_moonColour;
    radii[count++] = 7;
    char text[24];
    for ( int i = 0; i < s_planetCount; ++i ) {
        const Planets::Body body = s_planets[i];
        // One geocentric place for the sky and the distance (each costs a few milliseconds).
        const Planets::Geocentric geo = Planets::geocentric( body, m_now );
        positions[count] = Astronomy::starPosition( geo.raHours, geo.decDegrees, m_now, m_observer );
        colours[count] = s_colours[body];
        radii[count++] = s_skyDotRadius[body];
        // The distance and the light time.
        // One decimal from 10 AU on: the two columns of Uranus and Neptune stay apart.
        snprintf( text, sizeof( text ), geo.distance < 10 ? "%.2f" : "%.1f", geo.distance );
        m_distance.text().set( 1 + i, 1, text );
        const double lightMinutes = geo.distance * 499.004784 / 60;
        if ( lightMinutes < 99.5 ) {
            snprintf( text, sizeof( text ), Language::text( Language::Minutes ), static_cast<int>( lround( lightMinutes ) ) );
        } else {
            snprintf( text, sizeof( text ), Language::text( Language::LightHours ), lightMinutes / 60 );
        }
        m_distance.text().set( 1 + i, 2, text );
    }
    for ( int i = 0; i < count; ++i ) {
        const double altitude = positions[i].altitude * degree;
        const double azimuth = positions[i].azimuth * degree;
        Dot &dot = m_skyDots[i];
        // The sphere seen from the south: east on the left, the zenith on top.
        dot.x = static_cast<int16_t>( lround( cx + s_skyRadius * std::cos( altitude ) * std::sin( azimuth - M_PI ) ) );
        dot.y = static_cast<int16_t>( lround( s_centreY - s_skyRadius * std::sin( altitude ) ) );
        dot.radius = m_located ? radii[i] : 0;
        m_skyUp[i] = positions[i].altitude > 0;
        dot.colour = m_skyUp[i] ? colours[i] : dimmed( colours[i], s_dimBody );
        dot.ring = false;
        // As in the sky, so that both parts tell the same.
        if ( m_located && i >= FirstPlanet && !m_skyUp[i] ) {
            m_orbitDots[s_planets[i - FirstPlanet]].colour = dot.colour;
        }
    }
    if ( m_located ) {
        placeNames();
    }
    m_distance.refresh();
    followShowers();
    if ( m_orbits != nullptr ) {
        lv_obj_invalidate( m_orbits );
    }
    if ( m_sky != nullptr ) {
        lv_obj_invalidate( m_sky );
    }
}

void PlanetPages::setPlace( const char *place )
{
    if ( strcmp( m_place, place ) == 0 ) {
        return;
    }
    snprintf( m_place, sizeof( m_place ), "%s", place );
    if ( m_meteors != nullptr ) {
        lv_obj_invalidate( m_meteors );
    }
}

// The nights stay until the first of them is over at noon: computed again only then or at another place.
void PlanetPages::followShowers()
{
    const int64_t end = m_showers[0].noon + 86400;
    if ( !m_located || ( m_showerCount > 0 && m_now < end && m_now >= m_showerFrom && sameObserver( m_observer, m_showerObserver ) &&
                         m_offsetMinutes == m_showerOffsetMinutes ) ) {
        return;
    }
    m_showerCount = MeteorShowers::comingNights( m_now, m_offsetMinutes, m_observer, m_showers, ShownShowers );
    m_showerBest = m_showerCount > 0 ? MeteorShowers::best( m_showers[0], m_observer ) : MeteorShowers::Best {};
    m_showerFrom = m_now;
    m_showerObserver = m_observer;
    m_showerOffsetMinutes = m_offsetMinutes;
    lv_obj_invalidate( m_meteors );
}

// The Sun and the Moon need no name, their discs tell them.
void PlanetPages::placeNames()
{
    SkyNames::Body bodies[SkyBodies] = {};
    for ( int i = 0; i < SkyBodies; ++i ) {
        const Dot &dot = m_skyDots[i];
        int width = 0;
        if ( i >= FirstPlanet ) {
            const char *name = Language::text( s_names[i - FirstPlanet] );
            lv_point_t size;
            lv_text_get_size( &size, name, s_nameFont, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_EXPAND );
            width = size.x;
        }
        bodies[i] = { static_cast<float>( dot.x ), static_cast<float>( dot.y ), dot.radius, m_skyUp[i], width };
    }
    const SkyNames::Circle circle = { 205, static_cast<float>( s_centreY ), static_cast<float>( s_skyRadius ), s_nameHeight };
    SkyNames::place( bodies, SkyBodies, circle, m_skyNames );
}

void PlanetPages::fillRiseSet()
{
    char text[8];
    for ( int i = 0; i < s_planetCount; ++i ) {
        const Astronomy::Crossings &crossings = m_day.riseSet[s_planets[i]];
        formatTime( text, sizeof( text ), m_dayValid ? crossings.rising : Astronomy::Event {}, m_offsetMinutes );
        m_riseSet.text().set( 1 + i, 1, text );
        formatTime( text, sizeof( text ), m_dayValid ? crossings.setting : Astronomy::Event {}, m_offsetMinutes );
        m_riseSet.text().set( 1 + i, 2, text );
    }
    m_riseSet.refresh();
}

bool PlanetPages::takeDayRequest( int64_t &localMidnight, Astronomy::Observer &observer )
{
    if ( !m_built || !m_located || m_now == 0 ) {
        return false;
    }
    int64_t midnight = 0;
    if ( !m_request.needed( m_now, m_offsetMinutes, m_observer, midnight ) ) {
        return false;
    }
    // Another day or place: yesterday's times must not stand for today's while the main task
    // computes.
    if ( m_dayValid && ( midnight != m_dayMidnight || !sameObserver( m_observer, m_dayObserver ) ) ) {
        m_dayValid = false;
        fillRiseSet();
    }
    localMidnight = midnight;
    observer = m_observer;
    return true;
}

void PlanetPages::showDay( const Planets::Day &day, int64_t localMidnight, const Astronomy::Observer &observer )
{
    // An answer for a day or place no longer shown is dropped; the page asks again.
    int64_t midnight = 0;
    m_request.needed( m_now, m_offsetMinutes, m_observer, midnight );
    if ( localMidnight != midnight || !sameObserver( observer, m_observer ) ) {
        return;
    }
    m_request.answered( localMidnight, observer );
    m_day = day;
    m_dayMidnight = localMidnight;
    m_dayObserver = observer;
    m_dayValid = true;
    fillRiseSet();
}

// Over the circles, higher than the tables' titles; the turned picture has no room for it.
static void drawName( lv_event_t *event, Language::Text name )
{
    if ( !Screen::Landscape ) {
        PageDraw::text( lv_event_get_layer( event ), PageDraw::origin( event ), &jetbrains_mono_26, StackPage::PartWidth / 2, 62,
                        PageDraw::Middle, PageDraw::Grey, Language::text( name ) );
    }
}

void PlanetPages::onDrawOrbits( lv_event_t *event )
{
    const PlanetPages *self = static_cast<PlanetPages *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( self->m_orbits, &area );
    drawName( event, Language::PartSolarSystem );
    const int cx = area.x1 + 205;
    const int cy = area.y1 + s_centreY;
    for ( int i = 0; i < Planets::BodyCount; ++i ) {
        const int r = static_cast<int>( lround( orbitRadius( i ) ) );
        const int half = self->m_located && self->m_placedMinute >= 0 ? static_cast<int>( lround( self->m_halfArcs[i] ) ) : 0;
        if ( half < 180 ) {
            drawCircle( layer, cx, cy, r, 0, 360, s_dimLineColour, 1 );
        }
        if ( half > 0 ) {
            // LVGL's angles go clockwise, the longitudes anticlockwise.
            const int middle = 720 - static_cast<int>( lround( self->m_overhead ) );
            const int from = half < 180 ? ( middle - half ) % 360 : 0;
            drawCircle( layer, cx, cy, r, from, from + 2 * half, s_orbitUpColour, 1 );
        }
    }
    drawDot( layer, cx, cy, 7, s_sunColour );
    if ( self->m_placedMinute < 0 ) {
        return;
    }
    for ( int i = 0; i < Planets::BodyCount; ++i ) {
        const Dot &dot = self->m_orbitDots[i];
        const int x = area.x1 + dot.x;
        const int y = area.y1 + dot.y;
        if ( dot.ring ) {
            // Saturn's ring, edge-on: a line through the disc.
            lv_draw_line_dsc_t line;
            lv_draw_line_dsc_init( &line );
            line.color = lv_color_hex( dot.colour );
            line.width = 2;
            line.p1.x = x - 11;
            line.p1.y = y;
            line.p2.x = x + 11;
            line.p2.y = y;
            lv_draw_line( layer, &line );
        }
        drawDot( layer, x, y, dot.radius, dot.colour );
    }
}

void PlanetPages::onDrawSky( lv_event_t *event )
{
    const PlanetPages *self = static_cast<PlanetPages *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    lv_area_t area;
    lv_obj_get_coords( self->m_sky, &area );
    drawName( event, Language::PartSky );
    const int cx = area.x1 + 205;
    const int cy = area.y1 + s_centreY;
    const int radius = static_cast<int>( s_skyRadius );
    // Above the horizon a line, below it dots, as the Full arcs face's orbits.
    drawCircle( layer, cx, cy, radius, 180, 360, s_lineColour, 2 );
    for ( int k = 1; k < 60; ++k ) {
        const double angle = k * 3 * M_PI / 180;
        const int x = cx + static_cast<int>( lround( radius * std::cos( angle ) ) );
        const int y = cy + static_cast<int>( lround( radius * std::sin( angle ) ) );
        drawDot( layer, x, y, 1, s_dimLineColour );
    }
    lv_draw_line_dsc_t horizon;
    lv_draw_line_dsc_init( &horizon );
    horizon.color = lv_color_hex( 0x6E6E6E );
    horizon.width = 2;
    horizon.p1.x = cx - radius - 4;
    horizon.p1.y = cy;
    horizon.p2.x = cx + radius + 4;
    horizon.p2.y = cy;
    lv_draw_line( layer, &horizon );
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init( &label );
    label.font = &jetbrains_mono_26;
    label.color = lv_color_hex( s_grey );
    label.text = Language::text( Language::EastLetter );
    const lv_area_t east = { cx - radius - 24, cy - 16, cx - radius - 6, cy + 16 };
    lv_draw_label( layer, &label, &east );
    label.text = Language::text( Language::WestLetter );
    const lv_area_t west = { cx + radius + 8, cy - 16, cx + radius + 26, cy + 16 };
    lv_draw_label( layer, &label, &west );
    if ( self->m_placedMinute < 0 || !self->m_located ) {
        return;
    }
    // The lines first: a body stays whole on a line that passes it.
    for ( int i = FirstPlanet; i < SkyBodies; ++i ) {
        const Dot &dot = self->m_skyDots[i];
        const SkyNames::Name &name = self->m_skyNames[i];
        lv_draw_line_dsc_t line;
        lv_draw_line_dsc_init( &line );
        line.color = lv_color_hex( self->m_skyUp[i] ? s_nameLineColour : s_dimNameLineColour );
        line.width = 1;
        line.p1.x = area.x1 + dot.x;
        line.p1.y = area.y1 + dot.y;
        line.p2.x = area.x1 + static_cast<int>( lroundf( name.lineX ) );
        line.p2.y = area.y1 + static_cast<int>( lroundf( name.lineY ) );
        lv_draw_line( layer, &line );
    }
    label.font = s_nameFont;
    const int lineHeight = lv_font_get_line_height( s_nameFont );
    for ( int i = FirstPlanet; i < SkyBodies; ++i ) {
        const SkyNames::Name &name = self->m_skyNames[i];
        const uint32_t colour = s_colours[s_planets[i - FirstPlanet]];
        label.color = lv_color_hex( self->m_skyUp[i] ? colour : dimmed( colour, s_dimName ) );
        label.text = Language::text( s_names[i - FirstPlanet] );
        const int x = area.x1 + static_cast<int>( lroundf( name.left ) );
        const int y = area.y1 + static_cast<int>( lroundf( name.middle ) ) - lineHeight / 2;
        const lv_area_t place = { x, y, x + 100, y + lineHeight };
        lv_draw_label( layer, &label, &place );
    }
    for ( int i = 0; i < SkyBodies; ++i ) {
        const Dot &dot = self->m_skyDots[i];
        if ( dot.radius > 0 ) {
            drawDot( layer, area.x1 + dot.x, area.y1 + dot.y, dot.radius, dot.colour );
        }
    }
}

void PlanetPages::onDrawMeteors( lv_event_t *event )
{
    const PlanetPages *self = static_cast<PlanetPages *>( lv_event_get_user_data( event ) );
    lv_layer_t *layer = lv_event_get_layer( event );
    const lv_point_t origin = PageDraw::origin( event );
    const int middle = StackPage::PartWidth / 2;
    const lv_font_t *font = &jetbrains_mono_26;
    PageDraw::title( layer, origin, Language::text( Language::MeteorShowersName ) );
    if ( !self->m_located || self->m_showerCount == 0 ) {
        PageDraw::text( layer, origin, font, middle, Screen::fit( 250, 208 ), PageDraw::Middle, PageDraw::Grey, Language::text( Language::NoLocation ) );
        return;
    }
    const int64_t offset = self->m_offsetMinutes * 60;
    char text[48];
    for ( int i = 0; i < self->m_showerCount; ++i ) {
        const MeteorShowers::Night &night = self->m_showers[i];
        const char *name = Language::text( static_cast<Language::Text>( Language::MeteorQuadrantids + night.shower ) );
        // The night's evening and morning.
        const int evening = Dates::dayOf( night.noon + offset );
        int year = 0;
        int month = 0;
        int day = 0;
        int nextMonth = 0;
        int nextDay = 0;
        Dates::civil( evening, year, month, day );
        Dates::civil( evening + 1, year, nextMonth, nextDay );
        char moon[8];
        snprintf( moon, sizeof( moon ), Language::text( Language::PercentFmt ), night.moon );
        const uint32_t moonColour = night.moon < 30 ? PageDraw::Green : ( night.moon > 60 ? PageDraw::Grey : PageDraw::White );
        if ( i > 0 ) {
            const int y = Screen::fit( 312, 244 ) + ( i - 1 ) * Screen::fit( 28, 27 );
            PageDraw::text( layer, origin, font, PageDraw::LeftX, y, PageDraw::Left, PageDraw::Grey, name );
            snprintf( text, sizeof( text ), "%d %s", nextDay, Language::shortMonth( nextMonth ) );
            PageDraw::text( layer, origin, font, 304, y, PageDraw::Right, PageDraw::White, text );
            PageDraw::text( layer, origin, font, PageDraw::RightX, y, PageDraw::Right, moonColour, moon );
            continue;
        }
        PageDraw::text( layer, origin, &jetbrains_mono_48, middle, Screen::fit( 131, 98 ), PageDraw::Middle, PageDraw::Amber, name );
        char from[16];
        if ( month == nextMonth ) {
            snprintf( from, sizeof( from ), "%d", day );
        } else {
            snprintf( from, sizeof( from ), "%d %s", day, Language::shortMonth( month ) );
        }
        snprintf( text, sizeof( text ), Language::text( Language::MeteorNightFmt ), from, nextDay, Language::shortMonth( nextMonth ) );
        PageDraw::text( layer, origin, font, middle, Screen::fit( 173, 132 ), PageDraw::Middle, PageDraw::White, text );

        const Language::Text rows[] = { Language::MeteorRate, Language::MeteorBest, Language::Moon };
        for ( int row = 0; row < 3; ++row ) {
            const int y = Screen::fit( 210, 160 ) + row * Screen::fit( 30, 27 );
            uint32_t colour = PageDraw::White;
            if ( row == 0 ) {
                snprintf( text, sizeof( text ), "%d", MeteorShowers::hourlyRate( night.shower ) );
            } else if ( row == 2 ) {
                snprintf( text, sizeof( text ), "%s", moon );
                colour = moonColour;
            } else if ( self->m_showerBest.occurs ) {
                const Astronomy::Position &radiant = self->m_showerBest.radiant;
                char clock[8];
                formatTime( clock, sizeof( clock ), { true, self->m_showerBest.time }, self->m_offsetMinutes );
                snprintf( text, sizeof( text ), "%s  %s %d°", clock,
                          Language::text( static_cast<Language::Text>( Language::WindN + lround( radiant.azimuth / 45 ) % 8 ) ),
                          static_cast<int>( lround( radiant.altitude ) ) );
            } else {
                snprintf( text, sizeof( text ), "--" );
            }
            PageDraw::text( layer, origin, font, PageDraw::LeftX, y, PageDraw::Left, PageDraw::Grey, Language::text( rows[row] ) );
            PageDraw::text( layer, origin, font, PageDraw::RightX, y, PageDraw::Right, colour, text );
        }
        const int lineY = Screen::fit( 291, 229 );
        PageDraw::line( layer, origin, 60, lineY, 350, lineY, s_lineColour, 1 );
    }
    PageDraw::place( layer, origin, self->m_place, static_cast<int>( lround( self->m_observer.latitude * 10 ) ),
                     static_cast<int>( lround( self->m_observer.longitude * 10 ) ) );
    PageDraw::note( layer, origin, Language::text( Language::MeteorSource ) );
}
