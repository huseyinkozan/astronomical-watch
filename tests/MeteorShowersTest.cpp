// Host test of main/MeteorShowers.cpp against the peaks of the IMO's Meteor Shower Calendar 2027.
// Build and run: sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>

#include "Dates.h"
#include "MeteorShowers.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( bool ok, const char *what )
{
    ++s_checks;
    if ( !ok ) {
        ++s_failures;
        printf( "FAIL %s\n", what );
    }
}

static int64_t utc( int year, int month, int day, int hour, int minute = 0 )
{
    return Dates::dayNumber( year, month, day ) * 86400LL + hour * 3600 + minute * 60;
}

int main()
{
    // The calendar gives an hour for these and the date alone for the Orionids and the Delta Aquariids (within the day).
    // For the Eta Aquariids it says 09 h, but the Sun reaches its 45.5 degrees at 15:20 (Skyfield, DE421): that is taken.
    const struct
    {
        MeteorShowers::Shower shower;
        int64_t time;
        int within;  // minutes
    } peaks[] = {
        { MeteorShowers::Quadrantids, utc( 2027, 1, 4, 3, 25 ), 15 }, { MeteorShowers::Lyrids, utc( 2027, 4, 23, 1, 40 ), 15 },
        { MeteorShowers::EtaAquariids, utc( 2027, 5, 6, 15, 20 ), 15 }, { MeteorShowers::DeltaAquariids, utc( 2027, 7, 31, 12 ), 720 },
        { MeteorShowers::Perseids, utc( 2027, 8, 13, 8 ), 60 },       { MeteorShowers::Orionids, utc( 2027, 10, 22, 0 ), 1080 },
        { MeteorShowers::Leonids, utc( 2027, 11, 18, 6 ), 60 },       { MeteorShowers::Geminids, utc( 2027, 12, 14, 20 ), 60 },
        { MeteorShowers::Ursids, utc( 2027, 12, 23, 4 ), 60 },
    };
    const int64_t start = utc( 2026, 12, 31, 12 );
    for ( int i = 0; i < MeteorShowers::ShowerCount; ++i ) {
        const int64_t peak = MeteorShowers::nextPeak( peaks[i].shower, start );
        const double off = ( peak - peaks[i].time ) / 60.0;
        printf( "Shower %d: %.0f min from the calendar\n", i, off );
        check( std::fabs( off ) <= peaks[i].within, "peak of 2027" );
        // Asked from any day of the year, the same peak comes back until it is over, then next year's.
        for ( int day = 0; day < 365; ++day ) {
            const int64_t after = start + day * 86400LL;
            const int64_t next = MeteorShowers::nextPeak( peaks[i].shower, after );
            const double expected = after < peak ? 0 : 365.256;
            check( std::fabs( ( next - peak ) / 86400.0 - expected ) < 0.05, "the same peak from every day" );
        }
    }

    // Istanbul, UTC+3.
    const Astronomy::Observer istanbul = { 41.0, 29.0 };
    MeteorShowers::Night nights[MeteorShowers::ShowerCount] = {};
    check( MeteorShowers::comingNights( start, 180, istanbul, nights, 5 ) == 5, "five nights" );
    const MeteorShowers::Shower order[] = { MeteorShowers::Quadrantids, MeteorShowers::Lyrids, MeteorShowers::EtaAquariids,
                                            MeteorShowers::DeltaAquariids, MeteorShowers::Perseids };
    for ( int i = 0; i < 5; ++i ) {
        check( nights[i].shower == order[i], "order of the nights" );
    }
    check( nights[0].noon == utc( 2027, 1, 3, 9 ), "the Quadrantids' night, 3 to 4 January" );
    check( nights[4].noon == utc( 2027, 8, 12, 9 ), "the Perseids' night, 12 to 13 August" );
    // New Moon on 2027-05-06, full on 2027-04-20 and 2027-08-17.
    check( nights[2].moon <= 2 && nights[1].moon > 85 && nights[4].moon > 70, "the Moon" );
    const MeteorShowers::Best best = MeteorShowers::best( nights[0], istanbul );
    printf( "Quadrantids at 41 N: %+.1f h from midnight, altitude %.0f, azimuth %.0f\n", ( best.time - nights[0].noon ) / 3600.0 - 12,
            best.radiant.altitude, best.radiant.azimuth );
    check( best.occurs && best.radiant.altitude > 50 && best.radiant.azimuth > 20 && best.radiant.azimuth < 90, "before dawn in the north-east" );
    check( Astronomy::sunPosition( best.time, istanbul ).altitude < -12, "in the dark" );

    // The night lasts until noon, then the next shower is first.
    MeteorShowers::Night later[2] = {};
    MeteorShowers::comingNights( nights[0].noon + 86400 - 1, 180, istanbul, later, 2 );
    check( later[0].shower == MeteorShowers::Quadrantids && later[0].noon == nights[0].noon, "still the same night" );
    MeteorShowers::comingNights( nights[0].noon + 86400, 180, istanbul, later, 2 );
    check( later[0].shower == MeteorShowers::Lyrids, "over at noon" );

    // Everywhere, all year: sorted, none over, each at most a year ahead, a best time only in twilight or dark.
    for ( int latitude = -90; latitude <= 90; latitude += 10 ) {
        const Astronomy::Observer place = { static_cast<double>( latitude ), 150.0 };
        for ( int day = 0; day < 365; day += 13 ) {
            const int64_t now = start + day * 86400LL;
            const int count = MeteorShowers::comingNights( now, 600, place, nights, MeteorShowers::ShowerCount );
            check( count >= 1, "a shower everywhere" );
            for ( int i = 0; i < count; ++i ) {
                check( nights[i].noon + 86400 > now && nights[i].noon < now + 367 * 86400LL, "within a year" );
                check( i == 0 || nights[i].noon >= nights[i - 1].noon, "sorted" );
            }
            const MeteorShowers::Best b = MeteorShowers::best( nights[0], place );
            check( !b.occurs || ( b.radiant.altitude > 0 && Astronomy::sunPosition( b.time, place ).altitude < -6 ), "best time" );
        }
    }
    // The Ursids and the Perseids never climb over Sydney, the Quadrantids hardly.
    const Astronomy::Observer sydney = { -33.9, 151.2 };
    const int count = MeteorShowers::comingNights( start, 600, sydney, nights, MeteorShowers::ShowerCount );
    for ( int i = 0; i < count; ++i ) {
        check( nights[i].shower != MeteorShowers::Ursids && nights[i].shower != MeteorShowers::Perseids && nights[i].shower != MeteorShowers::Quadrantids,
               "left out in the south" );
    }
    check( count == 6, "six in Sydney" );
    printf( "Meteor showers: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
