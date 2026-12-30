#include "Astronomy.h"

#include <cmath>

#include "Angles.h"

static const double s_arcsecondsPerRadian = 206264.8062;
static const double s_earthRadiusKm = 6378.14;
static const double s_auKm = 149597870.7;
static const int64_t s_dayS = 86400;
// TT - UT, about 69 s in the 2020s; it moves the Moon by about 0.01 degree.
static const double s_deltaTS = 69.0;
static const double s_synodicMonthDays = 29.530588853;

// Sampling step of the altitude search; crossings closer than this can be missed, which does not
// happen for the Sun or the Moon away from the polar circles' edge cases.
static const int s_sampleStepS = 600;
static const int s_sampleCount = s_dayS / s_sampleStepS + 1;

static double fraction( double value )
{
    return value - std::floor( value );
}

static double julianDay( int64_t time )
{
    return static_cast<double>( time ) / s_dayS + 2440587.5;
}

// Julian centuries of Terrestrial Time since J2000.0.
static double centuriesTt( int64_t time )
{
    return ( julianDay( time ) + s_deltaTS / s_dayS - 2451545.0 ) / 36525.0;
}

static double obliquity( double t )
{
    const double omega = Angles::toRadians( 125.04 - 1934.136 * t );
    return 23.4392911 - 0.0130042 * t + 0.00256 * std::cos( omega );
}

// Greenwich mean sidereal time in degrees (Meeus 12.4).
static double siderealTime( int64_t time )
{
    const double days = julianDay( time ) - 2451545.0;
    const double t = days / 36525.0;
    return Angles::normalised( 280.46061837 + 360.98564736629 * days + 0.000387933 * t * t - t * t * t / 38710000.0 );
}

struct Ecliptic
{
    double longitude;
    double latitude;
    double distanceKm;
};

struct Equatorial
{
    double rightAscension;
    double declination;
    double distanceKm;
};

// Apparent geocentric Sun (Meeus chapter 25, low accuracy).
static Ecliptic sunEcliptic( double t )
{
    const double meanLongitude = 280.46646 + 36000.76983 * t + 0.0003032 * t * t;
    const double meanAnomaly = Angles::toRadians( 357.52911 + 35999.05029 * t - 0.0001537 * t * t );
    const double eccentricity = 0.016708634 - 0.000042037 * t;
    const double centre = ( 1.914602 - 0.004817 * t - 0.000014 * t * t ) * std::sin( meanAnomaly ) +
                          ( 0.019993 - 0.000101 * t ) * std::sin( 2 * meanAnomaly ) +
                          0.000289 * std::sin( 3 * meanAnomaly );
    const double trueAnomaly = meanAnomaly + Angles::toRadians( centre );
    const double omega = Angles::toRadians( 125.04 - 1934.136 * t );
    Ecliptic sun = {};
    sun.longitude = Angles::normalised( meanLongitude + centre - 0.00569 - 0.00478 * std::sin( omega ) );
    sun.latitude = 0.0;
    sun.distanceKm =
        s_auKm * 1.000001018 * ( 1 - eccentricity * eccentricity ) / ( 1 + eccentricity * std::cos( trueAnomaly ) );
    return sun;
}

// The geocentric Moon's distance from the main terms of Meeus table 47.A.
static double moonDistanceKm( double t )
{
    // Distance: arguments in degrees after Meeus (47.2 to 47.5); coefficients in 0.001 km.
    const double dm = Angles::toRadians( 297.8501921 + 445267.1114034 * t );
    const double m = Angles::toRadians( 357.5291092 + 35999.0502909 * t );
    const double mm = Angles::toRadians( 134.9633964 + 477198.8675055 * t );
    const double fm = Angles::toRadians( 93.2720950 + 483202.0175233 * t );
    static const int terms[12][5] = {
        { 0, 0, 1, 0, -20905355 }, { 2, 0, -1, 0, -3699111 }, { 2, 0, 0, 0, -2955968 }, { 0, 0, 2, 0, -569925 },
        { 0, 1, 0, 0, 48888 },     { 0, 0, 0, 2, -3149 },     { 2, 0, -2, 0, 246158 },  { 2, -1, -1, 0, -152138 },
        { 2, 0, 1, 0, -170733 },   { 2, -1, 0, 0, -204586 },  { 0, 1, -1, 0, -129620 }, { 1, 0, 0, 0, 108743 },
    };
    double sumR = 0;
    for ( int i = 0; i < 12; ++i ) {
        sumR += terms[i][4] * std::cos( terms[i][0] * dm + terms[i][1] * m + terms[i][2] * mm + terms[i][3] * fm );
    }
    return 385000.56 + sumR / 1000.0;
}

// Geocentric Moon: longitude and latitude from Montenbruck and Pfleger's MiniMoon. Without its distance, a third
// of the work.
static Ecliptic moonDirection( double t )
{
    const double twoPi = 2 * Angles::Pi;
    const double meanLongitude = fraction( 0.606433 + 1336.855225 * t );
    const double l = twoPi * fraction( 0.374897 + 1325.552410 * t );   // Moon's mean anomaly
    const double ls = twoPi * fraction( 0.993133 + 99.997361 * t );    // Sun's mean anomaly
    const double d = twoPi * fraction( 0.827361 + 1236.853086 * t );   // elongation of the Moon
    const double f = twoPi * fraction( 0.259086 + 1342.227825 * t );   // argument of latitude
    const double dL = 22640 * std::sin( l ) - 4586 * std::sin( l - 2 * d ) + 2370 * std::sin( 2 * d ) +
                      769 * std::sin( 2 * l ) - 668 * std::sin( ls ) - 412 * std::sin( 2 * f ) -
                      212 * std::sin( 2 * l - 2 * d ) - 206 * std::sin( l + ls - 2 * d ) + 192 * std::sin( l + 2 * d ) -
                      165 * std::sin( ls - 2 * d ) - 125 * std::sin( d ) - 110 * std::sin( l + ls ) +
                      148 * std::sin( l - ls ) - 55 * std::sin( 2 * f - 2 * d );
    const double s = f + ( dL + 412 * std::sin( 2 * f ) + 541 * std::sin( ls ) ) / s_arcsecondsPerRadian;
    const double h = f - 2 * d;
    const double n = -526 * std::sin( h ) + 44 * std::sin( l + h ) - 31 * std::sin( -l + h ) -
                     23 * std::sin( ls + h ) + 11 * std::sin( -ls + h ) - 25 * std::sin( -2 * l + f ) +
                     21 * std::sin( -l + f );

    Ecliptic moon = {};
    moon.longitude = Angles::normalised( 360.0 * fraction( meanLongitude + dL / 1296.0e3 ) );
    moon.latitude = Angles::toDegrees( ( 18520.0 * std::sin( s ) + n ) / s_arcsecondsPerRadian );
    return moon;
}

static Ecliptic moonEcliptic( double t )
{
    Ecliptic moon = moonDirection( t );
    moon.distanceKm = moonDistanceKm( t );
    return moon;
}

static Equatorial toEquatorial( const Ecliptic &ecliptic, double t )
{
    const double epsilon = Angles::toRadians( obliquity( t ) );
    const double lambda = Angles::toRadians( ecliptic.longitude );
    const double beta = Angles::toRadians( ecliptic.latitude );
    Equatorial equatorial = {};
    equatorial.rightAscension = Angles::normalised( Angles::toDegrees( std::atan2(
        std::sin( lambda ) * std::cos( epsilon ) - std::tan( beta ) * std::sin( epsilon ), std::cos( lambda ) ) ) );
    equatorial.declination = Angles::toDegrees( std::asin( std::sin( beta ) * std::cos( epsilon ) +
                                                   std::cos( beta ) * std::sin( epsilon ) * std::sin( lambda ) ) );
    equatorial.distanceKm = ecliptic.distanceKm;
    return equatorial;
}

// Geocentric altitude and azimuth (azimuth from north through east).
static Astronomy::Position toHorizontal( const Equatorial &equatorial, int64_t time,
                                         const Astronomy::Observer &observer )
{
    const double hourAngle = Angles::toRadians( siderealTime( time ) + observer.longitude - equatorial.rightAscension );
    const double latitude = Angles::toRadians( observer.latitude );
    const double declination = Angles::toRadians( equatorial.declination );
    const double sinAltitude = std::sin( latitude ) * std::sin( declination ) +
                               std::cos( latitude ) * std::cos( declination ) * std::cos( hourAngle );
    const double east = -std::cos( declination ) * std::sin( hourAngle );
    const double north = std::sin( declination ) * std::cos( latitude ) -
                         std::cos( declination ) * std::cos( hourAngle ) * std::sin( latitude );
    Astronomy::Position position = {};
    position.altitude = Angles::toDegrees( std::asin( sinAltitude ) );
    position.azimuth = Angles::normalised( Angles::toDegrees( std::atan2( east, north ) ) );
    return position;
}

// Horizontal parallax of the Moon, degrees.
static double moonParallax( double distanceKm )
{
    return Angles::toDegrees( std::asin( s_earthRadiusKm / distanceKm ) );
}

Astronomy::Position Astronomy::sunPosition( int64_t time, const Observer &observer )
{
    const double t = centuriesTt( time );
    return toHorizontal( toEquatorial( sunEcliptic( t ), t ), time, observer );
}

void Astronomy::precess( double raHours, double decDegrees, int64_t time, double &rightAscension, double &declination )
{
    const double t = centuriesTt( time );
    const double zeta = Angles::toRadians( ( 2306.2181 * t + 0.30188 * t * t + 0.017998 * t * t * t ) / 3600.0 );
    const double z = Angles::toRadians( ( 2306.2181 * t + 1.09468 * t * t + 0.018203 * t * t * t ) / 3600.0 );
    const double theta = Angles::toRadians( ( 2004.3109 * t - 0.42665 * t * t - 0.041833 * t * t * t ) / 3600.0 );
    const double alpha0 = Angles::toRadians( raHours * 15.0 );
    const double delta0 = Angles::toRadians( decDegrees );
    const double a = std::cos( delta0 ) * std::sin( alpha0 + zeta );
    const double b = std::cos( theta ) * std::cos( delta0 ) * std::cos( alpha0 + zeta ) - std::sin( theta ) * std::sin( delta0 );
    const double c = std::sin( theta ) * std::cos( delta0 ) * std::cos( alpha0 + zeta ) + std::cos( theta ) * std::sin( delta0 );
    rightAscension = Angles::normalised( Angles::toDegrees( std::atan2( a, b ) + z ) );
    declination = Angles::toDegrees( std::asin( c ) );
}

Astronomy::Position Astronomy::starPosition( double raHours, double decDegrees, int64_t time, const Observer &observer )
{
    Equatorial equatorial = {};
    precess( raHours, decDegrees, time, equatorial.rightAscension, equatorial.declination );
    return toHorizontal( equatorial, time, observer );
}

Astronomy::Position Astronomy::moonPosition( int64_t time, const Observer &observer )
{
    const double t = centuriesTt( time );
    const Equatorial moon = toEquatorial( moonEcliptic( t ), t );
    Position position = toHorizontal( moon, time, observer );
    // Topocentric: the parallax lowers the Moon by up to about one degree near the horizon.
    position.altitude -= moonParallax( moon.distanceKm ) * std::cos( Angles::toRadians( position.altitude ) );
    return position;
}

// Altitude above the threshold of rise and set: the Sun's centre at -0.833 degrees (refraction
// and semi-diameter); the Moon's geocentric centre at 0.7275 parallax - 0.5667 degrees (Meeus 15).

static double sunAltitude( int64_t time, const Astronomy::Observer &observer )
{
    return Astronomy::sunPosition( time, observer ).altitude;
}

static double moonRiseAltitude( int64_t time, const Astronomy::Observer &observer )
{
    const double t = centuriesTt( time );
    const Equatorial moon = toEquatorial( moonEcliptic( t ), t );
    const double threshold = 0.7275 * moonParallax( moon.distanceKm ) - 0.5667;
    return toHorizontal( moon, time, observer ).altitude - threshold;
}

// The two altitudes above in the form dayCrossings() takes.
static double sunAltitudeOf( int64_t time, const Astronomy::Observer &observer, int )
{
    return sunAltitude( time, observer );
}

static double moonRiseAltitudeOf( int64_t time, const Astronomy::Observer &observer, int )
{
    return moonRiseAltitude( time, observer );
}

int Astronomy::stepsOnSide( double degrees, int stepSeconds )
{
    // The sky turns by 15.04 degrees an hour; 16.2 leaves room for the bodies' own motion.
    const int steps = static_cast<int>( std::fabs( degrees ) / ( 16.2 * stepSeconds / 3600.0 ) );
    return steps > 1 ? steps : 1;
}

// The altitudes of a day at start + i * s_sampleStepS, each computed when it is first needed.
class DaySamples
{
public:
    DaySamples( Astronomy::Altitude altitude, int body, int64_t start, const Astronomy::Observer &observer ) :
        m_altitude( altitude ), m_body( body ), m_start( start ), m_observer( observer )
    {
    }

    int64_t time( int i ) const
    {
        return m_start + static_cast<int64_t>( i ) * s_sampleStepS;
    }

    double at( int i )
    {
        if ( !m_known[i] ) {
            m_values[i] = m_altitude( time( i ), m_observer, m_body );
            m_known[i] = true;
        }
        return m_values[i];
    }

private:
    Astronomy::Altitude m_altitude;
    int m_body;
    int64_t m_start;
    const Astronomy::Observer &m_observer;
    double m_values[s_sampleCount];
    bool m_known[s_sampleCount] = {};
};

// The first second past the crossing of `threshold` between `low` and `high`, whose altitudes lie on its two
// sides. The straight line between them points to it within seconds; halving, should that not close in.
static int64_t crossingTime( Astronomy::Altitude altitude, int body, const Astronomy::Observer &observer, double threshold,
                             int64_t low, double atLow, int64_t high, double atHigh )
{
    const bool aboveBefore = atLow > threshold;
    for ( int i = 0; high - low > 1; ++i ) {
        int64_t middle = ( low + high ) / 2;
        if ( i < 6 ) {
            middle = low + static_cast<int64_t>( ( high - low ) * ( threshold - atLow ) / ( atHigh - atLow ) );
            middle = middle <= low ? low + 1 : ( middle >= high ? high - 1 : middle );
        }
        const double value = altitude( middle, observer, body );
        if ( ( value > threshold ) == aboveBefore ) {
            low = middle;
            atLow = value;
        } else {
            high = middle;
            atHigh = value;
        }
    }
    return high;
}

// First rising and setting through `threshold`, to one second. Samples too far from it for a crossing before
// the next one are passed over.
static Astronomy::Crossings findCrossings( Astronomy::Altitude altitude, int body, DaySamples &samples,
                                           const Astronomy::Observer &observer, double threshold )
{
    Astronomy::Crossings crossings = {};
    const int last = s_sampleCount - 1;
    bool changes = false;
    int i = 0;
    while ( i < last ) {
        const double before = samples.at( i );
        const int steps = Astronomy::stepsOnSide( before - threshold, s_sampleStepS );
        const int next = i + steps < last ? i + steps : last;
        const double after = samples.at( next );
        if ( ( before > threshold ) != ( after > threshold ) ) {
            changes = true;
            Astronomy::Event &event = after > threshold ? crossings.rising : crossings.setting;
            if ( !event.occurs ) {
                event.occurs = true;
                event.time = crossingTime( altitude, body, observer, threshold, samples.time( i ), before,
                                           samples.time( next ), after );
            }
        }
        i = next;
    }
    crossings.alwaysAbove = !changes && samples.at( 0 ) > threshold;
    crossings.alwaysBelow = !changes && !crossings.alwaysAbove;
    return crossings;
}

Astronomy::Crossings Astronomy::dayCrossings( Altitude altitude, int body, int64_t localMidnight, const Observer &observer,
                                              double threshold )
{
    DaySamples samples( altitude, body, localMidnight, observer );
    return findCrossings( altitude, body, samples, observer, threshold );
}

Astronomy::Crossings Astronomy::sunCrossings( int64_t localMidnight, const Observer &observer, double altitude )
{
    return dayCrossings( sunAltitudeOf, 0, localMidnight, observer, altitude );
}

int Astronomy::dayLength( const Crossings &sun, int64_t localMidnight )
{
    if ( sun.alwaysAbove ) {
        return s_dayS;
    }
    if ( sun.rising.occurs && sun.setting.occurs ) {
        const int64_t length = sun.setting.time - sun.rising.time;
        return static_cast<int>( length > 0 ? length : s_dayS + length );
    }
    if ( sun.rising.occurs ) {
        return static_cast<int>( localMidnight + s_dayS - sun.rising.time );
    }
    return sun.setting.occurs ? static_cast<int>( sun.setting.time - localMidnight ) : 0;
}

Astronomy::SunDay Astronomy::sunDay( int64_t localMidnight, const Observer &observer )
{
    DaySamples samples( sunAltitudeOf, 0, localMidnight, observer );
    SunDay day = {};
    day.riseSet = findCrossings( sunAltitudeOf, 0, samples, observer, SunRiseSet );
    day.civil = findCrossings( sunAltitudeOf, 0, samples, observer, SunCivil );
    day.nautical = findCrossings( sunAltitudeOf, 0, samples, observer, SunNautical );
    day.astronomical = findCrossings( sunAltitudeOf, 0, samples, observer, SunAstronomical );
    day.goldenHour = findCrossings( sunAltitudeOf, 0, samples, observer, SunGoldenHour );
    day.blueHour = findCrossings( sunAltitudeOf, 0, samples, observer, SunBlueHour );

    // Transit: the hour angle is zero. The Sun's hour angle grows by about 360 degrees a day.
    int64_t noon = localMidnight + s_dayS / 2;
    for ( int i = 0; i < 4; ++i ) {
        const double t = centuriesTt( noon );
        const Equatorial sun = toEquatorial( sunEcliptic( t ), t );
        const double hourAngle = Angles::signedAngle( siderealTime( noon ) + observer.longitude - sun.rightAscension );
        const int64_t change = static_cast<int64_t>( std::lround( hourAngle / 360.0 * s_dayS ) );
        // No change: the next round would only repeat this one (so in the searches below).
        if ( change == 0 ) {
            break;
        }
        noon -= change;
    }
    day.noon.occurs = noon >= localMidnight && noon < localMidnight + s_dayS;
    day.noon.time = noon;
    day.noonAltitude = sunAltitude( noon, observer );

    day.dayLengthSeconds = dayLength( day.riseSet, localMidnight );
    return day;
}

Astronomy::Crossings Astronomy::moonDay( int64_t localMidnight, const Observer &observer )
{
    return dayCrossings( moonRiseAltitudeOf, 0, localMidnight, observer, 0.0 );
}

bool Astronomy::moonsetWithin( int64_t start, int span, const Observer &observer, int64_t &moonset )
{
    int64_t low = start;
    double atLow = moonRiseAltitude( low, observer );
    if ( atLow <= 0 ) {
        return false;
    }
    while ( low < start + span ) {
        const int64_t high = low + static_cast<int64_t>( stepsOnSide( atLow, s_sampleStepS ) ) * s_sampleStepS;
        const double atHigh = moonRiseAltitude( high, observer );
        if ( atHigh <= 0 ) {
            moonset = crossingTime( moonRiseAltitudeOf, 0, observer, 0.0, low, atLow, high, atHigh );
            return true;
        }
        low = high;
        atLow = atHigh;
    }
    return false;
}

// Moon minus Sun in ecliptic longitude, 0 to 360.
static double elongationAt( int64_t time )
{
    const double t = centuriesTt( time );
    return Angles::normalised( moonDirection( t ).longitude - sunEcliptic( t ).longitude );
}

double Astronomy::moonIllumination( int64_t time )
{
    const double t = centuriesTt( time );
    const Ecliptic moon = moonEcliptic( t );
    const Ecliptic sun = sunEcliptic( t );
    // Angle Sun - Earth - Moon, then the phase angle Sun - Moon - Earth (Meeus 48.2 and 48.3).
    const double cosPsi = std::cos( Angles::toRadians( moon.latitude ) ) * std::cos( Angles::toRadians( moon.longitude - sun.longitude ) );
    const double psi = std::acos( cosPsi );
    const double phaseAngle = std::atan2( sun.distanceKm * std::sin( psi ), moon.distanceKm - sun.distanceKm * cosPsi );
    return ( 1 + std::cos( phaseAngle ) ) / 2;
}

Astronomy::MoonPhase Astronomy::moonPhase( int64_t time )
{
    MoonPhase phase = {};
    phase.illumination = moonIllumination( time );
    phase.elongation = elongationAt( time );
    phase.ageDays = static_cast<double>( time - previousNewMoon( time ) ) / s_dayS;
    return phase;
}

int64_t Astronomy::previousNewMoon( int64_t time )
{
    // The elongation grows by about 12.19 degrees a day.
    const double rate = 360.0 / s_synodicMonthDays / s_dayS;
    int64_t newMoon = time - static_cast<int64_t>( elongationAt( time ) / rate );
    for ( int i = 0; i < 5; ++i ) {
        const int64_t change = static_cast<int64_t>( Angles::signedAngle( elongationAt( newMoon ) ) / rate );
        if ( change == 0 ) {
            break;
        }
        newMoon -= change;
    }
    if ( newMoon > time ) {
        newMoon = previousNewMoon( newMoon - s_dayS );
    }
    return newMoon;
}

double Astronomy::moonSunSeparation( int64_t time )
{
    const double t = centuriesTt( time );
    const Ecliptic moon = moonDirection( t );
    const Ecliptic sun = sunEcliptic( t );
    return Angles::toDegrees( std::acos( std::cos( Angles::toRadians( moon.latitude ) ) *
                                 std::cos( Angles::toRadians( moon.longitude - sun.longitude ) ) ) );
}

double Astronomy::moonSemiDiameter( int64_t time )
{
    // The Moon's radius is 0.2725 Earth radii.
    return 0.2725 * moonParallax( moonDistanceKm( centuriesTt( time ) ) );
}

bool Astronomy::sunsetNear( int64_t localNoon, const Observer &observer, int64_t &sunset )
{
    const double latitude = Angles::toRadians( observer.latitude );
    int64_t time = localNoon;
    for ( int i = 0; i < 3; ++i ) {
        const double t = centuriesTt( time );
        const Equatorial sun = toEquatorial( sunEcliptic( t ), t );
        const double declination = Angles::toRadians( sun.declination );
        const double cosHourAngle = ( std::sin( Angles::toRadians( -0.833 ) ) - std::sin( latitude ) * std::sin( declination ) ) /
                                    ( std::cos( latitude ) * std::cos( declination ) );
        if ( cosHourAngle < -1.0 || cosHourAngle > 1.0 ) {
            return false;
        }
        const double setHourAngle = Angles::toDegrees( std::acos( cosHourAngle ) );
        const double hourAngle = Angles::signedAngle( siderealTime( time ) + observer.longitude - sun.rightAscension );
        // The Sun's hour angle grows by about 360 degrees a day.
        const int64_t change = static_cast<int64_t>( std::lround( ( setHourAngle - hourAngle ) / 360.0 * s_dayS ) );
        if ( change == 0 ) {
            break;
        }
        time += change;
    }
    sunset = time;
    return true;
}

int64_t Astronomy::nextSeason( int64_t time, int &season )
{
    // The Sun's longitude grows by about 0.9856 degrees a day.
    const double rate = 0.98564736 / s_dayS;
    const double longitude = sunEcliptic( centuriesTt( time ) ).longitude;
    season = ( static_cast<int>( longitude / 90.0 ) + 1 ) % 4;
    const double target = season * 90.0;
    int64_t when = time + static_cast<int64_t>( Angles::normalised( target - longitude ) / rate );
    for ( int i = 0; i < 4; ++i ) {
        const int64_t change = static_cast<int64_t>( Angles::signedAngle( sunEcliptic( centuriesTt( when ) ).longitude - target ) / rate );
        if ( change == 0 ) {
            break;
        }
        when -= change;
    }
    return when;
}

double Astronomy::greenwichSiderealTime( int64_t time )
{
    return siderealTime( time );
}

void Astronomy::sunEquatorial( int64_t time, double &rightAscension, double &declination )
{
    const double t = centuriesTt( time );
    const Equatorial sun = toEquatorial( sunEcliptic( t ), t );
    rightAscension = sun.rightAscension;
    declination = sun.declination;
}

double Astronomy::obliquityOfDate( int64_t time )
{
    return obliquity( centuriesTt( time ) );
}

double Astronomy::sunDistanceKm( int64_t time )
{
    return sunEcliptic( centuriesTt( time ) ).distanceKm;
}

void Astronomy::moonEquatorial( int64_t time, double &rightAscension, double &declination, double &distanceKm )
{
    const double t = centuriesTt( time );
    const Equatorial moon = toEquatorial( moonEcliptic( t ), t );
    rightAscension = moon.rightAscension;
    declination = moon.declination;
    distanceKm = moon.distanceKm;
}

void Astronomy::sunDeclinationAndEquation( int64_t time, double &declination, double &equationMinutes )
{
    const double t = centuriesTt( time );
    const Equatorial sun = toEquatorial( sunEcliptic( t ), t );
    declination = sun.declination;
    // Meeus 28.3 without the nutation term (about a second).
    const double meanLongitude = Angles::normalised( 280.46646 + 36000.76983 * t + 0.0003032 * t * t );
    equationMinutes = Angles::signedAngle( meanLongitude - 0.0057183 - sun.rightAscension ) * 4.0;
}
