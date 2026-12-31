#pragma once

#include <cstdint>

#include "lvgl.h"

// What the pages of the internet's data (WeatherPages, SkyNewsPages) are drawn with: places on the screen, seen from
// a part's own `origin`.
class PageDraw
{
public:
    static const uint32_t White = 0xFFFFFF;
    static const uint32_t Grey = 0x969696;
    static const uint32_t Dim = 0x6A6A6A;
    static const uint32_t Amber = 0xFFB040;
    static const uint32_t Yellow = 0xFFCD3C;
    static const uint32_t Green = 0x3CC85A;
    static const uint32_t Red = 0xFF4637;
    static const uint32_t Cyan = 0x40C8E1;
    // A row's name and value.
    static const int LeftX = 32;
    static const int RightX = 384;

    enum Anchor
    {
        Left,
        Middle,
        Right
    };

    // The origin of the part's drawing whose draw event this is: (0, 0) of the screen while the part stands still.
    static lv_point_t origin( lv_event_t *event );

    // `text` with its middle line at `y`, at `x` by `anchor`.
    static void text( lv_layer_t *layer, const lv_point_t &origin, const lv_font_t *font, int x, int y, Anchor anchor, uint32_t colour,
                      const char *text );
    static void box( lv_layer_t *layer, const lv_point_t &origin, float x0, float y0, float x1, float y1, uint32_t colour, int radius = 0 );
    static void line( lv_layer_t *layer, const lv_point_t &origin, float x0, float y0, float x1, float y1, uint32_t colour, float width );
    static void ring( lv_layer_t *layer, const lv_point_t &origin, float x, float y, float radius, uint32_t colour );

    // The part's name at the top.
    static void title( lv_layer_t *layer, const lv_point_t &origin, const char *text );

    // The two lines at the bottom: the place's name (empty: its coordinates in tenths of a degree), and when the data was
    // taken, with the day when that is not today, and by whom. `lower`: that much farther down than usual.
    static void source( lv_layer_t *layer, const lv_point_t &origin, const char *place, int latitude, int longitude, int64_t takenAt,
                        int64_t now, int utcOffsetMinutes, const char *name, int lower = 0 );
    // Its two lines alone: the place, for what the watch computes itself, and a small dim note.
    static void place( lv_layer_t *layer, const lv_point_t &origin, const char *place, int latitude, int longitude, int lower = 0 );
    static void note( lv_layer_t *layer, const lv_point_t &origin, const char *line, int lower = 0 );
    // "<" and ">" with room for a word between them at SidewaysY: a sideways swipe steps this part.
    static const int SidewaysY;
    static void sideways( lv_layer_t *layer, const lv_point_t &origin );
    // Only the second line, for data that is the same everywhere.
    static void taken( lv_layer_t *layer, const lv_point_t &origin, int64_t takenAt, int64_t now, int utcOffsetMinutes, const char *name,
                       int lower = 0 );

    // A drawn object over the whole `part`; `index` is its user data.
    static lv_obj_t *drawing( lv_obj_t *part, int index, lv_event_cb_t onDraw, void *user );
};
