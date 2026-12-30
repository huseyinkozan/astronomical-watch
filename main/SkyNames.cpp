#include "SkyNames.h"

#include <algorithm>
#include <cmath>

namespace {

struct Point
{
    float x;
    float y;
};

struct Box
{
    float x0;
    float y0;
    float x1;
    float y1;
};

const int s_directions = 24;
const float s_distances[] = { 20, 28, 38, 52, 68, 86, 106, 128, 155, 185 };
const int s_distanceCount = sizeof( s_distances ) / sizeof( s_distances[0] );
const float s_gap = 3;  // between the line and the text, and to the horizon and the circle

// What a fault costs, in pixels of a longer line.
const float s_overNameCost = 2000;
const float s_overBodyCost = 500;
const float s_crossingCost = 300;
const float s_lineOverBodyCost = 150;
// Names keep this room between them where they can, so that each line is easy to follow.
const float s_room = 20;
const float s_roomCost = 4;    // per missing pixel
const float s_steepCost = 12;  // a line that runs up along the text's side reads worse than a level one

float side( const Point &a, const Point &b, const Point &c )
{
    return ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x );
}

bool linesCross( const Point &a, const Point &b, const Point &c, const Point &d )
{
    return side( a, b, c ) * side( a, b, d ) < 0 && side( c, d, a ) * side( c, d, b ) < 0;
}

bool inside( const Point &p, const Box &box )
{
    return p.x > box.x0 && p.x < box.x1 && p.y > box.y0 && p.y < box.y1;
}

bool lineHitsBox( const Point &a, const Point &b, const Box &box )
{
    // Most pairs lie apart: the cheap test first.
    if ( std::max( a.x, b.x ) <= box.x0 || std::min( a.x, b.x ) >= box.x1 || std::max( a.y, b.y ) <= box.y0
         || std::min( a.y, b.y ) >= box.y1 ) {
        return false;
    }
    return inside( a, box ) || inside( b, box ) || linesCross( a, b, { box.x0, box.y0 }, { box.x1, box.y1 } )
           || linesCross( a, b, { box.x0, box.y1 }, { box.x1, box.y0 } );
}

bool lineNear( const Point &a, const Point &b, const Point &p, float distance )
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float t = std::max( 0.0f, std::min( 1.0f, ( ( p.x - a.x ) * dx + ( p.y - a.y ) * dy ) / ( dx * dx + dy * dy ) ) );
    const float ex = a.x + t * dx - p.x;
    const float ey = a.y + t * dy - p.y;
    return ex * ex + ey * ey < distance * distance;
}

Box boxOf( const SkyNames::Name &name, int width, int height )
{
    return { name.left, name.middle - height * 0.5f, name.left + width, name.middle + height * 0.5f };
}

bool fits( const Box &box, bool up, const SkyNames::Circle &circle )
{
    if ( up ? box.y1 > circle.y - s_gap : box.y0 < circle.y + s_gap ) {
        return false;
    }
    // The box's far corner lies inside the circle.
    const float dx = std::max( std::fabs( box.x0 - circle.x ), std::fabs( box.x1 - circle.x ) );
    const float dy = up ? circle.y - box.y0 : box.y1 - circle.y;
    const float room = circle.radius - s_gap;
    return dx * dx + dy * dy < room * room;
}

// The cost of `name` for body `index`, given up once above `limit`.
float cost( const SkyNames::Body *bodies, int count, const SkyNames::Circle &circle, const SkyNames::Name *names,
            const bool *placed, int index, const SkyNames::Name &name, float distance, float limit )
{
    const SkyNames::Body &body = bodies[index];
    const Point from = { body.x, body.y };
    const Point to = { name.lineX, name.lineY };
    const Box box = boxOf( name, body.nameWidth, circle.textHeight );
    float sum = distance;
    for ( int i = 0; i < count && sum < limit; ++i ) {
        const SkyNames::Body &other = bodies[i];
        const float margin = other.radius + 2.0f;
        const Point centre = { other.x, other.y };
        if ( inside( centre, { box.x0 - margin, box.y0 - margin, box.x1 + margin, box.y1 + margin } ) ) {
            sum += s_overBodyCost;
        }
        if ( i == index ) {
            continue;
        }
        if ( lineNear( from, to, centre, other.radius + 1.0f ) ) {
            sum += s_lineOverBodyCost;
        }
        if ( !placed[i] || other.up != body.up ) {
            continue;
        }
        const Box otherBox = boxOf( names[i], other.nameWidth, circle.textHeight );
        const Point otherTo = { names[i].lineX, names[i].lineY };
        if ( box.x0 < otherBox.x1 + 4 && otherBox.x0 < box.x1 + 4 && box.y0 < otherBox.y1 && otherBox.y0 < box.y1 ) {
            sum += s_overNameCost;
        }
        const float apart = std::max( std::max( box.x0 - otherBox.x1, otherBox.x0 - box.x1 ),
                                      std::max( box.y0 - otherBox.y1, otherBox.y0 - box.y1 ) );
        if ( apart < s_room ) {
            sum += ( s_room - std::max( apart, 0.0f ) ) * s_roomCost;
        }
        if ( linesCross( from, to, centre, otherTo ) ) {
            sum += s_crossingCost;
        }
        if ( lineHitsBox( from, to, otherBox ) ) {
            sum += s_crossingCost;
        }
        if ( lineHitsBox( centre, otherTo, box ) ) {
            sum += s_crossingCost;
        }
    }
    return sum;
}

// The best place of one name among the others'.
float placeOne( const Point *directions, const SkyNames::Body *bodies, int count, const SkyNames::Circle &circle,
                SkyNames::Name *names, const bool *placed, int index )
{
    const SkyNames::Body &body = bodies[index];
    float best = 1e9f;
    SkyNames::Name bestName = { body.x, body.y, body.x, body.y };
    for ( int i = 0; i < s_distanceCount && s_distances[i] < best; ++i ) {
        for ( int k = 0; k < s_directions; ++k ) {
            const float ux = directions[k].x;
            const float x = body.x + s_distances[i] * ux;
            const float y = body.y + s_distances[i] * directions[k].y;
            // The text continues the line; from a steep line it goes to either side.
            for ( int toRight = 0; toRight < 2; ++toRight ) {
                if ( toRight == 1 ? ux < -0.3f : ux > 0.3f ) {
                    continue;
                }
                const SkyNames::Name name = { toRight == 1 ? x + s_gap : x - s_gap - body.nameWidth, y, x, y };
                if ( !fits( boxOf( name, body.nameWidth, circle.textHeight ), body.up, circle ) ) {
                    continue;
                }
                const float sum = cost( bodies, count, circle, names, placed, index, name,
                                        s_distances[i] + s_steepCost * std::fabs( directions[k].y ), best );
                if ( sum < best ) {
                    best = sum;
                    bestName = name;
                }
            }
        }
    }
    names[index] = bestName;
    return best;
}

}  // namespace

void SkyNames::place( const Body *bodies, int count, const Circle &circle, Name *names )
{
    // Once here: in the search they would take most of the time.
    Point directions[s_directions];
    for ( int k = 0; k < s_directions; ++k ) {
        const float angle = k * 2 * static_cast<float>( M_PI ) / s_directions;
        directions[k] = { std::cos( angle ), std::sin( angle ) };
    }
    // The names take their best places in turn, again after the others have moved. The result
    // depends on who begins, so each name begins once and the best result stays.
    float best = 1e9f;
    for ( int start = 0; start < count; ++start ) {
        Name trial[MaxBodies] = {};
        bool placed[MaxBodies] = {};
        float sum = 0;
        for ( int turn = 0; turn < 3; ++turn ) {
            sum = 0;
            for ( int k = 0; k < count; ++k ) {
                const int i = ( start + k ) % count;
                if ( bodies[i].nameWidth > 0 ) {
                    sum += placeOne( directions, bodies, count, circle, trial, placed, i );
                    placed[i] = true;
                }
            }
        }
        if ( sum < best ) {
            best = sum;
            for ( int i = 0; i < count; ++i ) {
                if ( bodies[i].nameWidth > 0 ) {
                    names[i] = trial[i];
                }
            }
        }
    }
}
