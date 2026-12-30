#pragma once

#include "lvgl.h"

// JetBrains Mono (SIL Open Font License), made by tools/make_fonts.sh: ASCII, the degree sign,
// the Turkish letters and the calculator's signs (² ± × ÷ π ↔ √ ⌫ …). Monospaced, so that
// numbers line up in columns.
LV_FONT_DECLARE( jetbrains_mono_14 )  // the small notes, rulers and legends of the cycle page
LV_FONT_DECLARE( jetbrains_mono_16 )  // also the planets' names on the sky
LV_FONT_DECLARE( jetbrains_mono_18 )
LV_FONT_DECLARE( jetbrains_mono_26 )
LV_FONT_DECLARE( jetbrains_mono_48 )
// The large digits of the watch faces: 0-9 and the colon only.
LV_FONT_DECLARE( jetbrains_mono_light_110 )
LV_FONT_DECLARE( jetbrains_mono_light_90 )
LV_FONT_DECLARE( jetbrains_mono_light_64 )
LV_FONT_DECLARE( jetbrains_mono_light_80 )   // the arcs' wide layout
LV_FONT_DECLARE( jetbrains_mono_light_189 )  // Two lines: 140 px digits
// The analog dial: Arabic digits and the zodiac signs; the small numerals (0-9, I, V, X, Arabic
// digits); the large ones (0-9, colon, Arabic digits). Noto Sans Arabic and Symbols, SIL Open Font License.
LV_FONT_DECLARE( dial_26 )
LV_FONT_DECLARE( dial_22 )
LV_FONT_DECLARE( dial_36 )
