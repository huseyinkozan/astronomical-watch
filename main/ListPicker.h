#pragma once

#include "PageMarks.h"
#include "lvgl.h"

// A choice among named values (docs/superpowers/specs/2026-11-23-raise-wake-design.md, "The list
// picker", mock F): over the shown part, the name at the top, the values as rows that scroll with
// momentum when they do not fit, the present one outlined white with a green check, and Cancel at
// the bottom. A tap on a value chooses it and closes the list; Cancel, its back chevron and BOOT
// (the owner calls close()) close it without a change. One list at a time, shared by the pages.
class ListPicker
{
public:
    static const int MaxValues = 16;
    static const int MaxText = 24;

    typedef void ( *Chosen )( void *user, int index );
    typedef void ( *Changed )( void *user );

    // Called after every open and close (the owner of the tiles stops and restarts their swipe).
    void setListener( Changed changed, void *user );

    // `values`: `count` texts (copied, at most MaxText - 1 bytes each), `current` the present one
    // (-1: none). `parent`: the tile the list covers.
    void open( lv_obj_t *parent, const char *title, const char *const *values, int count, int current, Chosen chosen,
               void *user );
    void close();
    bool isOpen() const;
    // The object covering the tile while open, for the owner's back button (nullptr when closed).
    lv_obj_t *overlay() const;

    // Development commands: "pick <i>", "cancel", "scroll <px>".
    bool press( const char *name );

private:
    static void onRow( lv_event_t *event );
    static void onCancel( lv_event_t *event );
    static void onDrawBack( lv_event_t *event );
    static void onScrolled( lv_event_t *event );
    static void onDrawCheck( lv_event_t *event );
    void choose( int index );
    void showMarks();

    lv_obj_t *m_overlay = nullptr;
    lv_obj_t *m_list = nullptr;
    lv_obj_t *m_rows[MaxValues] = {};
    char m_texts[MaxValues][MaxText] = {};
    int m_count = 0;
    PageMarks m_marks;
    Chosen m_chosen = nullptr;
    void *m_user = nullptr;
    Changed m_changed = nullptr;
    void *m_changedUser = nullptr;
};
