#include "Passes.h"

#include <cmath>

namespace {

const double s_lowest = 10;       // degrees
const double s_darkSun = -6;      // the Sun's altitude, civil dusk
const int s_step = 240;           // seconds between two looks
const int s_sunStep = 1200;
// A pass that reaches 10 degrees is at least this high at one of the looks, two minutes from its middle at most.
const double s_candidate = 5;
const int s_shortest = 30;        // seconds
const int s_seenStep = 20;        // shorter than that
const int s_slice = 12 * 3600;  // some 50 ms on the watch

}  // namespace

int Passes::List::next( int64_t now ) const
{
    for ( int i = 0; i < count; ++i ) {
        if ( from + passes[i].times[Vanishes] > now ) {
            return i;
        }
    }
    return -1;
}

int Passes::coming( const Station *const *stations, int64_t now, Coming *found, int most )
{
    int next[StationCount];
    for ( int i = 0; i < StationCount; ++i ) {
        next[i] = stations[i] != nullptr ? stations[i]->list.next( now ) : -1;
    }
    int count = 0;
    while ( count < most ) {
        int first = -1;
        int64_t firstTime = 0;
        for ( int i = 0; i < StationCount; ++i ) {
            if ( next[i] >= 0 ) {
                const List &list = stations[i]->list;
                const int64_t time = list.from + list.passes[next[i]].times[Appears];
                if ( first < 0 || time < firstTime ) {
                    first = i;
                    firstTime = time;
                }
            }
        }
        if ( first < 0 ) {
            break;
        }
        found[count++] = { first, next[first] };
        next[first] = next[first] + 1 < stations[first]->list.count ? next[first] + 1 : -1;
    }
    return count;
}

bool Passes::start( const Satellite::Elements &elements, const Astronomy::Observer &observer, int64_t now )
{
    m_list = {};
    m_list.from = now;
    m_observer = observer;
    m_at = now;
    m_sunAt = now;
    m_end = now + Days * 86400;
    const bool usable = now * 1000 - elements.epochMs < MaxAgeDays * 86400000LL && m_satellite.set( elements );
    if ( !usable ) {
        m_end = now;
    }
    return usable;
}

const Passes::List &Passes::list() const
{
    return m_list;
}

double Passes::altitude( int64_t time ) const
{
    return m_satellite.seenFrom( m_observer, time, m_sun ).altitude;
}

bool Passes::visible( int64_t time ) const
{
    const Satellite::View view = m_satellite.seenFrom( m_observer, time, m_sun );
    return view.altitude >= s_lowest && view.sunlit && view.sunAltitude < s_darkSun;
}

int64_t Passes::edge( int64_t good, int64_t bad, bool lit ) const
{
    while ( good - bad > 1 || bad - good > 1 ) {
        const int64_t middle = ( good + bad ) / 2;
        if ( lit ? visible( middle ) : altitude( middle ) >= s_lowest ) {
            good = middle;
        } else {
            bad = middle;
        }
    }
    return good;
}

void Passes::track( int64_t from, int64_t to, Point *points ) const
{
    for ( int i = 0; i < TrackCount; ++i ) {
        const Satellite::View p = m_satellite.seenFrom( m_observer, from + ( to - from ) * i / ( TrackCount - 1 ), m_sun );
        const double out = ( 90 - p.altitude ) * 100 / 90;
        const double angle = p.azimuth * M_PI / 180;
        points[i] = { static_cast<int8_t>( std::lround( -out * std::sin( angle ) ) ), static_cast<int8_t>( std::lround( -out * std::cos( angle ) ) ) };
    }
}

void Passes::addPass( int64_t rise, int64_t set )
{
    m_sun = Satellite::towardsSun( ( rise + set ) / 2 );
    // The seen part: from the first to the last moment in the Sun under a dark sky.
    int64_t first = 0;
    int64_t last = 0;
    for ( int64_t t = rise; t <= set; t += s_seenStep ) {
        if ( visible( t ) ) {
            first = first == 0 ? t : first;
            last = t;
        }
    }
    if ( first == 0 ) {
        return;
    }
    first = first > rise ? edge( first, first - s_seenStep, true ) : first;
    last = edge( last, last + s_seenStep <= set ? last + s_seenStep : set + 1, true );
    if ( last - first < s_shortest ) {
        return;
    }
    // One highest moment: halve towards the side that rises.
    int64_t low = first;
    int64_t high = last;
    while ( high - low > 1 ) {
        const int64_t middle = ( low + high ) / 2;
        if ( altitude( middle + 1 ) > altitude( middle ) ) {
            low = middle;
        } else {
            high = middle;
        }
    }
    const int64_t times[MomentCount] = { first, altitude( low ) > altitude( high ) ? low : high, last };
    Pass &pass = m_list.passes[m_list.count++];
    for ( int i = 0; i < MomentCount; ++i ) {
        const Satellite::View p = m_satellite.seenFrom( m_observer, times[i], m_sun );
        pass.times[i] = static_cast<int32_t>( times[i] - m_list.from );
        pass.altitudes[i] = static_cast<uint8_t>( std::lround( p.altitude ) );
        pass.winds[i] = static_cast<uint8_t>( std::lround( p.azimuth / 45 ) & 7 );
    }
    track( rise, set, pass.whole );
    track( first, last, pass.seen );
}

bool Passes::step()
{
    const int64_t sliceEnd = m_at + s_slice < m_end ? m_at + s_slice : m_end;
    while ( m_at < sliceEnd && m_list.count < MaxCount ) {
        // By day nothing is seen: on to the next look at the Sun, which sinks at most 5 degrees between two.
        if ( m_at >= m_sunAt ) {
            m_sunAt = m_at + s_sunStep;
            if ( Astronomy::sunPosition( m_at, m_observer ).altitude > s_darkSun + 7 ) {
                m_at = m_sunAt;
                continue;
            }
        }
        const double height = altitude( m_at );
        if ( height < s_candidate ) {
            // Far below the horizon it cannot be up at the next looks.
            m_at += height < -45 ? 5 * s_step : ( height < -20 ? 2 * s_step : s_step );
            continue;
        }
        // Over the lowest altitude near here?
        int64_t inside = 0;
        for ( int64_t t = m_at - s_step; t <= m_at + s_step && inside == 0; t += 20 ) {
            inside = altitude( t ) >= s_lowest ? t : 0;
        }
        if ( inside == 0 ) {
            m_at += s_step;
            continue;
        }
        const int64_t rise = edge( inside, inside - 900, false );
        const int64_t set = edge( inside, inside + 900, false );
        // One that was running when the search began counts too.
        if ( set > m_list.from ) {
            addPass( rise, set );
        }
        m_at = set + 1800;
    }
    if ( m_list.count == MaxCount ) {
        m_at = m_end;
    }
    return m_at >= m_end;
}
