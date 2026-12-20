// Host test of main/Melody.cpp: no clipping, near the full level, silent at both ends, the same in
// any block size.
// Build and run: sh tests/run_host_tests.sh

#include <cmath>
#include <cstdio>
#include <vector>

#include "Melody.h"

static const int s_rate = 16000;
static int failures = 0;

static void check( const char *name, const char *what, bool ok )
{
    if ( !ok ) {
        printf( "FAIL %s: %s\n", name, what );
        ++failures;
    }
}

// In blocks as Sound::play does: the phase is exact at each block's start and drifts (float) within it, by
// up to 0.02 over a whole melody in one piece, which nobody plays.
static void renderBlocks( const Melody &melody, int size, std::vector<float> &samples )
{
    const int total = static_cast<int>( samples.size() );
    for ( int done = 0; done < total; done += size ) {
        melody.render( s_rate, done, &samples[done], total - done < size ? total - done : size );
    }
}

static void testMelody( const char *name, const Melody &melody )
{
    const int total = s_rate * melody.lengthMs / 1000;
    std::vector<float> samples( total );
    std::vector<float> blocks( total );
    renderBlocks( melody, 256, samples );
    renderBlocks( melody, 100, blocks );
    float peak = 0;
    float difference = 0;
    for ( int i = 0; i < total; ++i ) {
        peak = fmaxf( peak, fabsf( samples[i] ) );
        difference = fmaxf( difference, fabsf( samples[i] - blocks[i] ) );
    }
    printf( "%s: peak %.3f, largest difference between blocks %.4f\n", name, peak, difference );
    check( name, "peak below 1", peak < 1.0f );
    check( name, "peak near the full level", peak > 0.95f );
    check( name, "the same in blocks", difference < 0.005f );
    check( name, "starts silent", fabsf( samples[0] ) < 0.001f );
    check( name, "ends silent", fabsf( samples[total - 1] ) < 0.001f );
    const Melody::Note &last = melody.notes[melody.noteCount - 1];
    check( name, "the last note fits", last.startMs + melody.noteMs <= melody.lengthMs );
}

int main()
{
    testMelody( "power-on", Melody::PowerOn );
    testMelody( "power-off", Melody::PowerOff );
    testMelody( "alarm", Melody::Alarm );
    printf( "Melody: %d failures\n", failures );
    return failures == 0 ? 0 : 1;
}
