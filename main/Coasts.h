#pragma once

#include <stdint.h>

// The coasts and the borders between countries, for the rain radar: tools/make_coasts.py. Plain C for the generated file.
#define COAST_UNITS 90         // a degree
#define COAST_PIECE_REACH 180  // units: no point of a piece is farther from its start, east or north

typedef struct
{
    int16_t longitude;  // of the start, units
    int16_t latitude;
    uint8_t count;      // of its steps, which follow those of the piece before in coastSteps
    uint8_t border;     // 1: between two countries
} CoastPiece;

#ifdef __cplusplus
extern "C" {
#endif

extern const int coastPieceCount;
extern const CoastPiece coastPieces[];
extern const int8_t coastSteps[][2];  // east, north

#ifdef __cplusplus
}
#endif
