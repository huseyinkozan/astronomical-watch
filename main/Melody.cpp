#include "Melody.h"

#include <cmath>

static const float s_pi = 3.14159265f;
// Each note fades in and out this fast, against clicks.
static const float s_attackS = 0.004f;
static const float s_releaseS = 0.03f;

static const float s_a5 = 880.0f;
static const float s_c6 = 1046.5f;
static const float s_e6 = 1318.5f;
static const float s_g6 = 1568.0f;

static const Melody::Partial s_bell[] = { { 1.0f, 1.0f, 0.16f }, { 2.0f, 0.25f, 0.08f }, { 2.76f, 0.12f, 0.04f } };
static const Melody::Partial s_marimba[] = { { 1.0f, 1.0f, 0.07f }, { 3.9f, 0.18f, 0.015f } };

static const Melody::Note s_powerOn[] = { { 0, s_c6 }, { 110, s_e6 }, { 220, s_g6 } };
static const Melody::Note s_powerOff[] = { { 0, s_g6 }, { 100, s_e6 }, { 200, s_c6 } };
static const Melody::Note s_alarm[] = { { 0, s_a5 },   { 150, s_e6 }, { 300, s_a5 },
                                        { 450, s_e6 }, { 600, s_g6 }, { 750, s_e6 } };

const Melody Melody::PowerOn = { s_powerOn, 3, s_bell, 3, 500, 750, 0.544f };
const Melody Melody::PowerOff = { s_powerOff, 3, s_bell, 3, 340, 550, 0.574f };
const Melody Melody::Alarm = { s_alarm, 6, s_marimba, 2, 300, 1200, 0.899f };

void Melody::render( int sampleRate, int first, float *samples, int count ) const
{
    for ( int i = 0; i < count; ++i ) {
        samples[i] = 0;
    }
    const int noteSamples = sampleRate * noteMs / 1000;
    for ( int n = 0; n < noteCount; ++n ) {
        // The note's own sample at the block's start, and the part of the block it sounds in.
        const int offset = first - sampleRate * notes[n].startMs / 1000;
        const int begin = offset < 0 ? -offset : 0;
        const int end = noteSamples - offset < count ? noteSamples - offset : count;
        if ( begin >= end ) {
            continue;
        }
        const float beginS = static_cast<float>( offset + begin ) / sampleRate;
        for ( int p = 0; p < partialCount; ++p ) {
            const float step = 2.0f * s_pi * notes[n].frequency * partials[p].ratio / sampleRate;
            float phase = fmodf( step * ( offset + begin ), 2.0f * s_pi );
            float level = gain * partials[p].level * expf( -beginS / partials[p].decayS );
            const float fade = expf( -1.0f / ( sampleRate * partials[p].decayS ) );
            for ( int i = begin; i < end; ++i ) {
                const float t = static_cast<float>( offset + i ) / sampleRate;
                const float left = static_cast<float>( noteSamples - offset - i ) / sampleRate;
                float envelope = t < s_attackS ? t / s_attackS : 1.0f;
                if ( left < s_releaseS ) {
                    envelope *= left / s_releaseS;
                }
                samples[i] += level * envelope * sinf( phase );
                phase += step;
                level *= fade;
            }
        }
    }
}
