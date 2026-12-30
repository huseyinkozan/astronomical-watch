#include "Satellite.h"

#include <cmath>

namespace {

// The constants of WGS 72: the elements are fitted with them.
const double s_radius = 6378.135;  // km
const double s_xke = 60.0 / std::sqrt( s_radius * s_radius * s_radius / 398600.8 );
const double s_j2 = 0.001082616;
const double s_j4 = -0.00000165597;
const double s_j3oj2 = -0.00000253881 / s_j2;
const double s_degree = M_PI / 180;
const double s_turn = 2 * M_PI;

// The Earth of the observer, WGS 84.
const double s_equatorKm = 6378.137;
const double s_flattening = 1 / 298.257223563;

double wrapped( double angle )
{
    angle = std::fmod( angle, s_turn );
    return angle < 0 ? angle + s_turn : angle;
}

}  // namespace

bool Satellite::set( const Elements &elements )
{
    m_epochMs = elements.epochMs;
    m_inclination = elements.inclination * s_degree;
    m_node = elements.node * s_degree;
    m_e = elements.eccentricity;
    m_perigee = elements.perigee * s_degree;
    m_anomaly = elements.anomaly * s_degree;
    m_drag = elements.drag;
    const double kozai = elements.motion * s_turn / 1440;
    if ( elements.takenAt == 0 || !( elements.motion > 6.5 && elements.motion < 17 ) || !( m_e >= 1e-7 && m_e < 0.2 ) ||
         !( m_inclination >= 0 && m_inclination < 3 ) ) {
        return false;
    }

    const double cosio = std::cos( m_inclination );
    const double sinio = std::sin( m_inclination );
    const double cosio2 = cosio * cosio;
    const double cosio4 = cosio2 * cosio2;
    const double eccsq = m_e * m_e;
    const double omeosq = 1 - eccsq;
    const double rteosq = std::sqrt( omeosq );
    // The mean motion without Kozai's part.
    const double ak = std::pow( s_xke / kozai, 2.0 / 3 );
    const double d1 = 0.75 * s_j2 * ( 3 * cosio2 - 1 ) / ( rteosq * omeosq );
    double del = d1 / ( ak * ak );
    const double adel = ak * ( 1 - del * del - del * ( 1.0 / 3 + 134 * del * del / 81 ) );
    del = d1 / ( adel * adel );
    m_n = kozai / ( 1 + del );

    const double ao = std::pow( s_xke / m_n, 2.0 / 3 );
    m_axis = ao;
    const double con42 = 1 - 5 * cosio2;
    m_con41 = -con42 - cosio2 - cosio2;
    const double posq = ao * omeosq * ao * omeosq;
    const double perigeeRadius = ao * ( 1 - m_e );
    if ( perigeeRadius < 220 / s_radius + 1 ) {
        return false;
    }
    const double sfour = 78 / s_radius + 1;
    const double qzms24 = std::pow( 42 / s_radius, 4 );
    const double pinvsq = 1 / posq;
    const double tsi = 1 / ( ao - sfour );
    m_eta = ao * m_e * tsi;
    const double etasq = m_eta * m_eta;
    const double eeta = m_e * m_eta;
    const double psisq = std::fabs( 1 - etasq );
    const double coef = qzms24 * std::pow( tsi, 4 );
    const double coef1 = coef / std::pow( psisq, 3.5 );
    const double cc2 = coef1 * m_n * ( ao * ( 1 + 1.5 * etasq + eeta * ( 4 + etasq ) ) +
                                       0.375 * s_j2 * tsi / psisq * m_con41 * ( 8 + 3 * etasq * ( 8 + etasq ) ) );
    m_cc1 = m_drag * cc2;
    const bool round = m_e <= 1e-4;
    const double cc3 = round ? 0 : -2 * coef * tsi * s_j3oj2 * m_n * sinio / m_e;
    m_x1mth2 = 1 - cosio2;
    m_cc4 = 2 * m_n * coef1 * ao * omeosq *
            ( m_eta * ( 2 + 0.5 * etasq ) + m_e * ( 0.5 + 2 * etasq ) -
              s_j2 * tsi / ( ao * psisq ) *
                  ( -3 * m_con41 * ( 1 - 2 * eeta + etasq * ( 1.5 - 0.5 * eeta ) ) +
                    0.75 * m_x1mth2 * ( 2 * etasq - eeta * ( 1 + etasq ) ) * std::cos( 2 * m_perigee ) ) );
    m_cc5 = 2 * coef1 * ao * omeosq * ( 1 + 2.75 * ( etasq + eeta ) + eeta * etasq );
    const double temp1 = 1.5 * s_j2 * pinvsq * m_n;
    const double temp2 = 0.5 * temp1 * s_j2 * pinvsq;
    const double temp3 = -0.46875 * s_j4 * pinvsq * pinvsq * m_n;
    m_mdot = m_n + 0.5 * temp1 * rteosq * m_con41 + 0.0625 * temp2 * rteosq * ( 13 - 78 * cosio2 + 137 * cosio4 );
    m_argpdot = -0.5 * temp1 * con42 + 0.0625 * temp2 * ( 7 - 114 * cosio2 + 395 * cosio4 ) + temp3 * ( 3 - 36 * cosio2 + 49 * cosio4 );
    const double xhdot1 = -temp1 * cosio;
    m_nodedot = xhdot1 + ( 0.5 * temp2 * ( 4 - 19 * cosio2 ) + 2 * temp3 * ( 3 - 7 * cosio2 ) ) * cosio;
    m_omgcof = m_drag * cc3 * std::cos( m_perigee );
    m_xmcof = round ? 0 : -2.0 / 3 * coef * m_drag / eeta;
    m_nodecf = 3.5 * omeosq * xhdot1 * m_cc1;
    m_t2cof = 1.5 * m_cc1;
    m_xlcof = -0.25 * s_j3oj2 * sinio * ( 3 + 5 * cosio ) / ( 1 + cosio );
    m_aycof = -0.5 * s_j3oj2 * sinio;
    m_delmo = std::pow( 1 + m_eta * std::cos( m_anomaly ), 3 );
    m_sinmao = std::sin( m_anomaly );
    m_x7thm1 = 7 * cosio2 - 1;
    const double cc1sq = m_cc1 * m_cc1;
    m_d2 = 4 * ao * tsi * cc1sq;
    const double temp = m_d2 * tsi * m_cc1 / 3;
    m_d3 = ( 17 * ao + sfour ) * temp;
    m_d4 = 0.5 * temp * ao * tsi * ( 221 * ao + 31 * sfour ) * m_cc1;
    m_t3cof = m_d2 + 2 * cc1sq;
    m_t4cof = 0.25 * ( 3 * m_d3 + m_cc1 * ( 12 * m_d2 + 10 * cc1sq ) );
    m_t5cof = 0.2 * ( 3 * m_d4 + 12 * m_cc1 * m_d3 + 6 * m_d2 * m_d2 + 15 * cc1sq * ( 2 * m_d2 + cc1sq ) );
    return true;
}

bool Satellite::position( int64_t time, float place[3] ) const
{
    const double t = ( time * 1000 - m_epochMs ) / 60000.0;  // minutes
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double t4 = t3 * t;
    const double xmdf = m_anomaly + m_mdot * t;
    // From the angles on float, which the ESP32-S3 has in hardware: some metres.
    const float swing = 1 + static_cast<float>( m_eta ) * std::cos( static_cast<float>( wrapped( xmdf ) ) );
    const double drift = m_omgcof * t + m_xmcof * ( swing * swing * swing - m_delmo );
    const double mm = xmdf + drift;
    const double argpm = m_perigee + m_argpdot * t - drift;
    const double nodem = m_node + m_nodedot * t + m_nodecf * t2;
    const double tempa = 1 - m_cc1 * t - m_d2 * t2 - m_d3 * t3 - m_d4 * t4;
    const double tempe = m_drag * m_cc4 * t + m_drag * m_cc5 * ( std::sin( static_cast<float>( wrapped( mm ) ) ) - m_sinmao );
    const double templ = m_t2cof * t2 + m_t3cof * t3 + t4 * ( m_t4cof + t * m_t5cof );
    const float am = static_cast<float>( m_axis * tempa * tempa );
    const float em = static_cast<float>( std::fmax( m_e - tempe, 1e-6 ) );
    if ( !( em < 1 ) || !( am > 0.95f ) ) {
        return false;
    }
    const float longitude = static_cast<float>( wrapped( mm + m_n * templ + argpm ) );  // mean, from the node
    const float perigee = static_cast<float>( wrapped( argpm ) );

    // Long period periodics, then Kepler's equation.
    const float xlcof = static_cast<float>( m_xlcof );
    const float aycof = static_cast<float>( m_aycof );
    const float con41 = static_cast<float>( m_con41 );
    const float x1mth2 = static_cast<float>( m_x1mth2 );
    const float x7thm1 = static_cast<float>( m_x7thm1 );
    const float inclined = static_cast<float>( m_inclination );
    const float radius = static_cast<float>( s_radius );
    const float axnl = em * std::cos( perigee );
    const float inverse = 1 / ( am * ( 1 - em * em ) );
    const float aynl = em * std::sin( perigee ) + inverse * aycof;
    const float u = longitude + inverse * xlcof * axnl;
    float eo1 = u;
    float sineo1 = 0;
    float coseo1 = 0;
    for ( int i = 0; i < 10; ++i ) {
        sineo1 = std::sin( eo1 );
        coseo1 = std::cos( eo1 );
        const float step = ( u - aynl * coseo1 + axnl * sineo1 - eo1 ) / ( 1 - coseo1 * axnl - sineo1 * aynl );
        eo1 += std::fmin( std::fmax( step, -0.95f ), 0.95f );
        if ( std::fabs( step ) < 1e-6f ) {
            break;
        }
    }

    // Short period periodics.
    const float ecose = axnl * coseo1 + aynl * sineo1;
    const float esine = axnl * sineo1 - aynl * coseo1;
    const float el2 = axnl * axnl + aynl * aynl;
    const float pl = am * ( 1 - el2 );
    if ( !( pl > 0 ) ) {
        return false;
    }
    const float rl = am * ( 1 - ecose );
    const float betal = std::sqrt( 1 - el2 );
    const float temp = esine / ( 1 + betal );
    const float sinu = am / rl * ( sineo1 - aynl - axnl * temp );
    const float cosu = am / rl * ( coseo1 - axnl + aynl * temp );
    const float sin2u = 2 * cosu * sinu;
    const float cos2u = 1 - 2 * sinu * sinu;
    const float temp1 = 0.5f * static_cast<float>( s_j2 ) / pl;
    const float temp2 = temp1 / pl;
    const float cosip = std::cos( inclined );
    const float sinip = std::sin( inclined );
    const float distance = rl * ( 1 - 1.5f * temp2 * betal * con41 ) + 0.5f * temp1 * x1mth2 * cos2u;
    const float su = std::atan2( sinu, cosu ) - 0.25f * temp2 * x7thm1 * sin2u;
    const float node = static_cast<float>( wrapped( nodem ) ) + 1.5f * temp2 * cosip * sin2u;
    const float inclination = inclined + 1.5f * temp2 * cosip * sinip * cos2u;
    const float sinsu = std::sin( su );
    const float cossu = std::cos( su );
    const float snod = std::sin( node );
    const float cnod = std::cos( node );
    const float cosi = std::cos( inclination );
    place[0] = distance * radius * ( cnod * cossu - snod * cosi * sinsu );
    place[1] = distance * radius * ( snod * cossu + cnod * cosi * sinsu );
    place[2] = distance * radius * std::sin( inclination ) * sinsu;
    return distance >= 1;
}

bool Satellite::below( int64_t time, float &latitude, float &longitude ) const
{
    float place[3];
    if ( !position( time, place ) ) {
        return false;
    }
    const float degree = static_cast<float>( s_degree );
    // From the Earth's centre: at most 0.2 degrees off the map's latitude.
    latitude = std::atan2( place[2], std::sqrt( place[0] * place[0] + place[1] * place[1] ) ) / degree;
    longitude = std::remainder( std::atan2( place[1], place[0] ) / degree - static_cast<float>( Astronomy::greenwichSiderealTime( time ) ), 360.0f );
    return true;
}

Satellite::Direction Satellite::towardsSun( int64_t time )
{
    double rightAscension = 0;
    double declination = 0;
    Astronomy::sunEquatorial( time, rightAscension, declination );
    const float ra = static_cast<float>( rightAscension * s_degree );
    const float dec = static_cast<float>( declination * s_degree );
    return { std::cos( dec ) * std::cos( ra ), std::cos( dec ) * std::sin( ra ), std::sin( dec ) };
}

Satellite::View Satellite::seenFrom( const Astronomy::Observer &observer, int64_t time, const Direction &sun ) const
{
    float place[3];
    if ( !position( time, place ) ) {
        return { -90, 0, 0, false };
    }
    // The observer on the ellipsoid, turned with the Earth.
    const float latitude = static_cast<float>( observer.latitude * s_degree );
    const float local = static_cast<float>( wrapped( ( Astronomy::greenwichSiderealTime( time ) + observer.longitude ) * s_degree ) );
    const float sinLatitude = std::sin( latitude );
    const float cosLatitude = std::cos( latitude );
    const float sinLocal = std::sin( local );
    const float cosLocal = std::cos( local );
    const float squash = static_cast<float>( s_flattening * ( 2 - s_flattening ) );
    const float normal = static_cast<float>( s_equatorKm ) / std::sqrt( 1 - squash * sinLatitude * sinLatitude );
    const float x = place[0] - normal * cosLatitude * cosLocal;
    const float y = place[1] - normal * cosLatitude * sinLocal;
    const float z = place[2] - normal * ( 1 - squash ) * sinLatitude;
    const float outward = x * cosLocal + y * sinLocal;
    const float east = -x * sinLocal + y * cosLocal;
    const float north = -outward * sinLatitude + z * cosLatitude;
    const float up = outward * cosLatitude + z * sinLatitude;

    const float degree = static_cast<float>( s_degree );
    const float azimuth = std::atan2( east, north ) / degree;
    View view = {};
    view.altitude = std::atan2( up, std::sqrt( east * east + north * north ) ) / degree;
    view.azimuth = azimuth < 0 ? azimuth + 360 : azimuth;
    view.sunAltitude = std::asin( cosLatitude * ( sun.x * cosLocal + sun.y * sinLocal ) + sun.z * sinLatitude ) / degree;
    const float along = place[0] * sun.x + place[1] * sun.y + place[2] * sun.z;
    const float square = place[0] * place[0] + place[1] * place[1] + place[2] * place[2];
    // Behind the Earth and closer to the shadow's axis than its radius.
    view.sunlit = along > 0 || square - along * along > static_cast<float>( s_equatorKm * s_equatorKm );
    return view;
}
