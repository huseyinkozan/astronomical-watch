#pragma once

#include "lvgl.h"

// The looks of a choice (docs/superpowers/specs/2026-11-23-raise-wake-design.md): a switch for
// on/off, a two-part selector for two named values, a chevron where a tap opens a list
// (ListPicker). None takes taps itself: the row around it does. Drawn with shapes, as the
// watch font has no chevron.
namespace Selection
{
// A 60 x 32 px pill: green with the knob right when on, grey with the knob left when off.
lv_obj_t *createSwitch( lv_obj_t *parent, bool on );
void setSwitch( lv_obj_t *sw, bool on );

// 36 px high, each half at least 62 px and as wide as the longer text: `left` and `right` side
// by side, the chosen one (0 left, 1 right) white with black text, the other grey text. The texts are kept by pointer (Language's texts live on).
lv_obj_t *createSelector( lv_obj_t *parent, const char *left, const char *right, int chosen );
void setSelector( lv_obj_t *selector, int chosen );

// A 10 x 18 px ">" of two grey lines.
lv_obj_t *createChevron( lv_obj_t *parent );
}
