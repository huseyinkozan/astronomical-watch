#pragma once

// The watch's melodies, computed instead of stored: a few notes, each a sum of fading sine waves
// (partials), which overlap as on a real instrument. Plain C++ like the other rules, so that the host
// tests cover them; Sound plays them. All notes lie in the speaker's loudest region (docs/hardware.md).
struct Melody
{
    struct Note
    {
        int startMs;
        float frequency;
    };

    struct Partial
    {
        float ratio;   // to the note's frequency
        float level;
        float decayS;  // the time to fall to 1/e
    };

    const Note *notes;
    int noteCount;
    const Partial *partials;
    int partialCount;
    int noteMs;    // how long each note sounds
    int lengthMs;  // the whole melody, with the silence after its last note
    float gain;    // brings the highest peak to just below 1

    static const Melody PowerOn;   // a small bell, rising
    static const Melody PowerOff;  // and falling
    static const Melody Alarm;     // a marimba phrase, repeated without a gap

    // `count` samples from sample `first` on, -1 to 1, into `samples`.
    void render( int sampleRate, int first, float *samples, int count ) const;
};
