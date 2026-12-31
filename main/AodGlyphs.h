#pragma once

// The always-on face's bitmaps, made by tools/make_aod_glyphs.py (main/AodGlyphs.c). One bit per
// pixel: the panel's idle mode shows each colour channel only on or off, so no grey levels are
// kept.

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Rows one after another without padding, most significant bit first.
typedef struct
{
    int16_t width;
    int16_t height;
    const uint8_t *bits;
} AodGlyph;

// The digits and the colon of a digital clock (no colon on Two lines: width 0).
typedef struct
{
    AodGlyph digits[11];  // 0 to 9, then the dash of "--:--" (no valid time): AOD_DASH
    AodGlyph colon;
    // Top-left corners of the two hour digits, the colon and the two minute digits in the time
    // block.
    int16_t x[5];
    int16_t y[5];
    int16_t width;
    int16_t height;
} AodStyle;

// aodStyles[AOD_SIZE_* * 2 + FaceConfig::DigitalStyle]: JetBrains Mono Light, seven segments
// filled with dots; Large (122 px), Medium (64 px, the arc templates), Wide (79 px, their wide
// layout), Two lines (140 px, the hours above the minutes), in the order of FaceConfig::DigitSet.
enum
{
    AOD_SIZE_LARGE = 0,
    AOD_SIZE_MEDIUM = 1,
    AOD_SIZE_WIDE = 2,
    AOD_SIZE_TWO_LINES = 3,
    AOD_STYLE_COUNT = 8,
    AOD_SMALL_COUNT = 108,
    AOD_DASH = 10
};

extern const AodStyle aodStyles[AOD_STYLE_COUNT];

// The slot texts' characters: the watch font's set at 26 px, each aodSmallAdvance wide and the
// line aodSmallHeight high (the glyphs share its top); aodSmallCodes holds their code points.
extern const uint16_t aodSmallCodes[AOD_SMALL_COUNT];
extern const AodGlyph aodSmall[AOD_SMALL_COUNT];
extern const int aodSmallAdvance;
extern const int aodSmallHeight;

// The analog dial's numerals, each one bitmap cut to its ink: Latin, Arabic, Roman, hexadecimal, dozenal
// (FaceConfig::Marks from LatinMarks), at 22, 26 and 36 px (AnalogClock::Part::size), 1 to 12; the
// zodiac signs, Aries to Pisces.
extern const AodGlyph aodNumerals[5][3][12];
extern const AodGlyph aodSigns[12];
// The Japanese hours' animals from sunrise on, Rabbit to Tiger.
extern const AodGlyph aodAnimals[12];

// The time faces' digits at 18 and 36 px, 0 to 9 and the colon in one box each, aodDigitAdvance apart.
extern const AodGlyph aodDigits[2][11];
extern const int aodDigitAdvance[2];

// The time in words, 48 px, and in base 16, 110 px (AnalogClock::WordText, HugeText): the glyphs of a set share
// one box, `left` from the character's cell and with the digits' middle `middle` rows below its top.
typedef struct
{
    const uint16_t *codes;
    const AodGlyph *glyphs;
    int16_t count;
    int16_t advance;
    int16_t left;
    int16_t middle;
} AodText;
// The third: the corner icons' notes (CornerNews), 18 px.
enum
{
    AOD_TEXT_NOTE = 2
};
extern const AodText aodTexts[3];

#ifdef __cplusplus
}
#endif
