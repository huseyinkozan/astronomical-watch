// Host test of main/RaiseDetect.cpp (docs/superpowers/specs/2026-11-23-raise-wake-design.md,
// "Raise to wake") on recorded wrist movements: tests/raise_left.csv and tests/raise_right.csv, the
// guided test "raise" with the watch on the owner's left and right wrist
// (tools/make_raise_reference.py).
// Build and run: sh tests/run_host_tests.sh

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "RaiseDetect.h"

static int failures = 0;
static int checks = 0;

static void check( const char *name, long long value, long long expected )
{
    ++checks;
    if ( value != expected ) {
        printf( "FAIL %s: %lld, expected %lld\n", name, value, expected );
        ++failures;
    }
}

struct Sample
{
    long long ms;
    int16_t mg[3];
    char step;  // 'l' look, 's' still, 'm' move
};

// A run of samples of one prompt (consecutive samples with the same step).
struct Run
{
    size_t first;
    size_t last;  // one past
    char step;
    bool moving;  // an axis changed by more than 100 mg: the prompt was followed
};

static std::vector<Sample> load( const char *path )
{
    std::vector<Sample> samples;
    FILE *file = fopen( path, "r" );
    if ( file == nullptr ) {
        printf( "FAIL cannot read %s\n", path );
        exit( 1 );
    }
    char line[96];
    fgets( line, sizeof( line ), file );
    while ( fgets( line, sizeof( line ), file ) != nullptr ) {
        long long ms = 0;
        int x = 0;
        int y = 0;
        int z = 0;
        char step[8] = "";
        if ( sscanf( line, "%lld,%d,%d,%d,%7s", &ms, &x, &y, &z, step ) == 5 ) {
            samples.push_back( { ms, { static_cast<int16_t>( x ), static_cast<int16_t>( y ), static_cast<int16_t>( z ) }, step[0] } );
        }
    }
    fclose( file );
    return samples;
}

static std::vector<Run> runs( const std::vector<Sample> &samples )
{
    std::vector<Run> result;
    size_t first = 0;
    for ( size_t i = 1; i <= samples.size(); ++i ) {
        if ( i == samples.size() || samples[i].step != samples[first].step ) {
            int low[3] = { 99999, 99999, 99999 };
            int high[3] = { -99999, -99999, -99999 };
            for ( size_t k = first; k < i; ++k ) {
                for ( int a = 0; a < 3; ++a ) {
                    low[a] = samples[k].mg[a] < low[a] ? samples[k].mg[a] : low[a];
                    high[a] = samples[k].mg[a] > high[a] ? samples[k].mg[a] : high[a];
                }
            }
            const bool moving = high[0] - low[0] > 100 || high[1] - low[1] > 100 || high[2] - low[2] > 100;
            result.push_back( { first, i, samples[first].step, moving } );
            first = i;
        }
    }
    return result;
}

// The detections' sample indices with the given arrangement.
static std::vector<size_t> detect( const std::vector<Sample> &samples, int sensitivity, bool turned )
{
    RaiseDetect detector;
    detector.reset( sensitivity, turned );
    std::vector<size_t> found;
    for ( size_t i = 0; i < samples.size(); ++i ) {
        if ( detector.add( samples[i].ms, samples[i].mg ) ) {
            found.push_back( i );
        }
    }
    return found;
}

struct Score
{
    int lookSteps;     // look prompts followed (moving)
    int looksFound;    // of those, with a detection
    int falseFound;    // detections in the other prompts
    long long slowest; // the longest time from a look prompt's start to its detection (ms)
};

static Score score( const std::vector<Sample> &samples, int sensitivity, bool turned )
{
    const std::vector<size_t> found = detect( samples, sensitivity, turned );
    Score s = {};
    const std::vector<Run> all = runs( samples );
    for ( size_t r = 0; r < all.size(); ++r ) {
        const Run &run = all[r];
        int inRun = 0;
        long long firstMs = -1;
        for ( size_t f = 0; f < found.size(); ++f ) {
            const size_t index = found[f];
            if ( index >= run.first && index < run.last ) {
                ++inRun;
                firstMs = firstMs < 0 ? samples[index].ms : firstMs;
            }
        }
        if ( run.step == 'l' && run.moving ) {
            ++s.lookSteps;
            s.looksFound += inRun > 0 ? 1 : 0;
            const long long delay = firstMs - samples[run.first].ms;
            s.slowest = inRun > 0 && delay > s.slowest ? delay : s.slowest;
        } else if ( run.step != 'l' ) {
            s.falseFound += inRun;
        }
    }
    return s;
}

// The same movements with the watch worn the other way round (Settings::Mirror 3): the sensor's x
// and y point the other way.
static std::vector<Sample> turnedRound( std::vector<Sample> samples )
{
    for ( size_t i = 0; i < samples.size(); ++i ) {
        samples[i].mg[0] = static_cast<int16_t>( -samples[i].mg[0] );
        samples[i].mg[1] = static_cast<int16_t>( -samples[i].mg[1] );
    }
    return samples;
}

// The look prompts found as the sleeping watch sees them (RaiseWake): asleep until a change above
// the wake-on-motion threshold between two samples 47 ms apart (21 Hz), the detector starting
// 350 ms later (the boot) for 1.5 s; no back-off, 4 s of face after a look. `movement`: the motion
// wake counts as the movement before the look.
static int looksFromSleep( const std::vector<Sample> &samples, bool movement )
{
    const int womMg = RaiseDetect::params( 2 ).womMg;
    std::vector<size_t> found;
    size_t i = 0;
    while ( i < samples.size() ) {
        size_t reference = i;
        bool moved = false;
        for ( ; i < samples.size() && !moved; ++i ) {
            if ( samples[i].ms - samples[reference].ms < 47 ) {
                continue;
            }
            for ( int a = 0; a < 3; ++a ) {
                moved = moved || abs( samples[i].mg[a] - samples[reference].mg[a] ) > womMg;
            }
            reference = i;
        }
        if ( i >= samples.size() ) {
            break;
        }
        const long long start = samples[i].ms + 350;
        RaiseDetect detector;
        detector.reset( 2, false );
        if ( movement ) {
            detector.movedAt( start );
        }
        bool look = false;
        for ( ; i < samples.size() && samples[i].ms < start + 1500 && !look; ++i ) {
            look = samples[i].ms >= start && detector.add( samples[i].ms, samples[i].mg );
        }
        if ( look && i < samples.size() ) {
            found.push_back( i );
            const long long dark = samples[i].ms + 4000;
            while ( i < samples.size() && samples[i].ms < dark ) {
                ++i;
            }
        }
    }
    int looks = 0;
    const std::vector<Run> all = runs( samples );
    for ( size_t r = 0; r < all.size(); ++r ) {
        bool inRun = false;
        for ( size_t f = 0; f < found.size(); ++f ) {
            inRun = inRun || ( found[f] >= all[r].first && found[f] <= all[r].last );
        }
        looks += all[r].step == 'l' && all[r].moving && inRun ? 1 : 0;
    }
    return looks;
}

// Medium sensitivity on one recording.
static void checkRecording( const char *name, const std::vector<Sample> &samples, int lookSteps )
{
    const Score medium = score( samples, 2, false );
    printf( "RaiseDetect %s: %d/%d looks, %d false, slowest %lld ms\n", name, medium.looksFound, medium.lookSteps,
            medium.falseFound, medium.slowest );
    check( "the look prompts recorded", medium.lookSteps, lookSteps );
    check( "every look found", medium.looksFound, medium.lookSteps );
    check( "at most one false detection", medium.falseFound <= 1, 1 );
    check( "found within 3 s of the prompt", medium.slowest <= 3000, 1 );
    check( "from sleep: every look found", looksFromSleep( samples, true ), medium.lookSteps );
    // Without the wake as the movement, a raise that ended while the watch started is missed.
    check( "from sleep: the motion wake counts", looksFromSleep( samples, false ) < medium.lookSteps, 1 );
    // Worn the other way round the setting matters: right with it, (almost) nothing without it.
    check( "turned round: every look found", score( turnedRound( samples ), 2, true ).looksFound, medium.lookSteps );
    check( "turned round without the setting misses", score( turnedRound( samples ), 2, false ).looksFound <= 2, 1 );
    // A lower sensitivity never finds more false looks than a higher one.
    check( "low not more false than high",
           score( samples, 1, false ).falseFound <= score( samples, 3, false ).falseFound, 1 );
}

int main( int argc, char **argv )
{
    if ( argc < 3 ) {
        printf( "usage: raise_detect_test tests/raise_left.csv tests/raise_right.csv\n" );
        return 1;
    }
    const std::vector<Sample> left = load( argv[1] );
    const std::vector<Sample> right = load( argv[2] );

    check( "params medium", RaiseDetect::params( 2 ).womMg, 32 );
    check( "params low cone", RaiseDetect::params( 1 ).coneDeg, 20 );
    check( "params high hold", RaiseDetect::params( 3 ).holdMs, 150 );

    // Gravity's share toward the top edge is the same on both wrists, as the watch is read upright
    // on either: one look axis serves both, without a setting for the wrist.
    checkRecording( "left wrist", left, 11 );
    checkRecording( "right wrist", right, 12 );

    // The angle to the look axis (30 degrees from screen-up toward the top edge), which the still
    // wake of Raise compares with the cone; worn the other way round x and y point the other way.
    const int16_t lookAxis[3] = { 500, 0, -866 };
    const int16_t screenUp[3] = { 0, 0, -1000 };
    const int16_t topEdgeDown[3] = { 1000, 0, 0 };
    const int16_t lookAxisTurned[3] = { -500, 0, -866 };
    check( "lookAngle on the axis", RaiseDetect::lookAngle( lookAxis, false ), 0 );
    check( "lookAngle screen up", RaiseDetect::lookAngle( screenUp, false ), 30 );
    check( "lookAngle top edge down", RaiseDetect::lookAngle( topEdgeDown, false ), 60 );
    check( "lookAngle turned", RaiseDetect::lookAngle( lookAxisTurned, true ), 0 );

    // The window's record for the debug log: a watch held still at the look angle with no raise
    // before it is no look, but shows how close it came.
    RaiseDetect held;
    held.reset( 2, false );
    const int16_t atLook[3] = { 500, 0, -866 };
    bool heldFound = false;
    for ( int ms = 2000; ms <= 3000; ms += 20 ) {
        heldFound = held.add( ms, atLook ) || heldFound;
    }
    check( "held without a raise: no look", heldFound, 0 );
    check( "held: smallest angle", held.minAngle(), 0 );
    check( "held: still in the cone", held.longestStillMs(), 980 );
    check( "held: too late after a raise", held.heldLate(), 1 );
    RaiseDetect away;
    away.reset( 2, false );
    const int16_t flat[3] = { 0, 0, -1000 };
    away.add( 0, flat );
    away.add( 20, flat );
    check( "flat: angle from the look axis", away.minAngle(), 30 );
    check( "flat: never in the cone", away.longestStillMs(), 0 );
    check( "flat: not held", away.heldLate(), 0 );

    printf( "RaiseDetect: %d checks, %d failures\n", checks, failures );
    return failures == 0 ? 0 : 1;
}
