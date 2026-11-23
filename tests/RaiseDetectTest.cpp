// Host test of main/RaiseDetect.cpp (docs/superpowers/specs/2026-11-23-raise-wake-design.md,
// "Raise to wake") on recorded wrist movements: tests/raise_left.csv, the guided test "raise"
// with the watch on the owner's left wrist (tools/make_raise_reference.py).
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
static std::vector<size_t> detect( const std::vector<Sample> &samples, int sensitivity, bool right, bool mirrored )
{
    RaiseDetect detector;
    detector.reset( sensitivity, right, mirrored );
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

static Score score( const std::vector<Sample> &samples, int sensitivity, bool right, bool mirrored )
{
    const std::vector<size_t> found = detect( samples, sensitivity, right, mirrored );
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

// The right wrist as the spec assumes until the owner's run (Task 7 of the plan): x mirrored.
static std::vector<Sample> mirroredX( std::vector<Sample> samples )
{
    for ( size_t i = 0; i < samples.size(); ++i ) {
        samples[i].mg[0] = static_cast<int16_t>( -samples[i].mg[0] );
    }
    return samples;
}

int main( int argc, char **argv )
{
    if ( argc < 2 ) {
        printf( "usage: raise_detect_test tests/raise_left.csv\n" );
        return 1;
    }
    const std::vector<Sample> left = load( argv[1] );

    check( "params medium", RaiseDetect::params( 2 ).womMg, 32 );
    check( "params low cone", RaiseDetect::params( 1 ).coneDeg, 20 );
    check( "params high hold", RaiseDetect::params( 3 ).holdMs, 150 );

    const Score medium = score( left, 2, false, false );
    check( "left: the look prompts recorded", medium.lookSteps, 11 );
    check( "left: every look found", medium.looksFound, medium.lookSteps );
    check( "left: at most one false detection", medium.falseFound <= 1, 1 );
    check( "left: found within 3 s of the prompt", medium.slowest <= 3000, 1 );

    // The wrong wrist setting finds (almost) nothing: the setting matters.
    check( "wrong wrist misses", score( left, 2, true, false ).looksFound <= 2, 1 );
    // A right wrist as assumed (x mirrored) behaves as the left one.
    check( "right wrist (assumed)", score( mirroredX( left ), 2, true, false ).looksFound, medium.lookSteps );
    // A lower sensitivity never finds more false looks than a higher one.
    check( "low not more false than high",
           score( left, 1, false, false ).falseFound <= score( left, 3, false, false ).falseFound, 1 );

    // The back-off after windows without a look (the owner's choice: start small, double, cap).
    check( "noFailure", RaiseDetect::backoffSeconds( 0, 2 ), 0 );
    check( "mediumFirst", RaiseDetect::backoffSeconds( 1, 2 ), 2 );
    check( "mediumDoubles", RaiseDetect::backoffSeconds( 3, 2 ), 8 );
    check( "capped", RaiseDetect::backoffSeconds( 9, 2 ), 60 );
    check( "capped far on", RaiseDetect::backoffSeconds( 40, 2 ), 60 );
    check( "lowFirst", RaiseDetect::backoffSeconds( 1, 1 ), 4 );
    check( "highFirst", RaiseDetect::backoffSeconds( 1, 3 ), 1 );
    check( "backoffResetsAfterQuietMinute", RaiseDetect::backoffResets( 1000, 1060 ), 1 );
    check( "notBeforeAMinute", RaiseDetect::backoffResets( 1000, 1059 ), 0 );

    printf( "RaiseDetect: %d checks, %d failures (medium: %d/%d looks, %d false, slowest %lld ms)\n", checks, failures,
            medium.looksFound, medium.lookSteps, medium.falseFound, medium.slowest );
    return failures == 0 ? 0 : 1;
}
