#pragma once

// The zodiac's constellations as stick figures, made by tools/make_constellations.py
// (main/Constellations.c).

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// In a box of -100 to 100, x to the right and y down; `radius` of the star's dot in pixels.
typedef struct
{
    int8_t x;
    int8_t y;
    uint8_t radius;
} ConstellationStar;

typedef struct
{
    uint8_t starCount;
    uint8_t lineCount;
    const ConstellationStar *stars;
    const uint8_t ( *lines )[2];  // from star to star
} Constellation;

extern const Constellation constellations[12];  // Aries to Pisces

#ifdef __cplusplus
}
#endif
