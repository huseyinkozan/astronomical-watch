#pragma once

#include "ListPicker.h"
#include "Motion.h"
#include "RaiseDetect.h"
#include "Settings.h"
#include "lvgl.h"

// The settings page's raise test (docs/superpowers/specs/2026-11-23-raise-wake-design.md, mock
// G): while it shows, the accelerometer streams and the raise detector runs with the chosen
// sensitivity and wrist; a dial shows the watch's attitude against the look cone, a line says
// "raise your wrist" or how many looks were found. The title button opens the sensitivity's list.
class RaiseTestPart
{
public:
    typedef void ( *Changed )( void *user );

    // `changed`: the sensitivity was chosen here (saved by the owner, the settings row redrawn).
    void build( lv_obj_t *part, lv_obj_t *tile, Settings &settings, Motion *motion, ListPicker &picker, Changed changed,
                void *user );
    // The part shows (or not): the stream and the detector start or stop.
    void setShown( bool shown );
    // The page was freed with its objects.
    void forget();
    // The sensitivity changed elsewhere (the settings row): shown again.
    void refresh();
    // Development command "sens": opens the list.
    bool press( const char *name );

private:
    static void onTick( lv_timer_t *timer );
    static void onTitle( lv_event_t *event );
    static void onChosen( void *user, int index );
    static void onDrawDial( lv_event_t *event );
    void openList();
    void showTexts();

    Settings *m_settings = nullptr;
    Motion *m_motion = nullptr;
    ListPicker *m_picker = nullptr;
    lv_obj_t *m_tile = nullptr;
    lv_obj_t *m_title = nullptr;
    lv_obj_t *m_dial = nullptr;
    lv_obj_t *m_line = nullptr;
    lv_timer_t *m_timer = nullptr;
    Changed m_changed = nullptr;
    void *m_user = nullptr;
    RaiseDetect m_detect;
    bool m_shown = false;
    int m_found = 0;
    bool m_sampled = false;  // a sample came since the part showed: the dot has a place
    int m_dotX = 0;  // the dial's dot, tenths of a degree (RaiseDetect::dial)
    int m_dotY = 0;
};
