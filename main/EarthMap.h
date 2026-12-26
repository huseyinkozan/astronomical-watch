#pragma once

#include <stdint.h>

// The land of the Earth from above the north pole, a bit per pixel, row by row from the top left, the
// first pixel in the highest bit (tools/make_earth_map.py): the pole in the middle, 60 S at the edge, the
// latitudes evenly between them, Greenwich up, the east counter-clockwise.
#define EARTH_MAP_SIZE 432

#ifdef __cplusplus
extern "C" {
#endif

extern const uint8_t earthMap[EARTH_MAP_SIZE * EARTH_MAP_SIZE / 8];

#ifdef __cplusplus
}
#endif
