#pragma once

#include "lvgl.h"

// The window while PWR is held (docs/power.md, Off): the power symbol in a ring that fills until
// the watch powers off; the page under it is dimmed. Built at the first show and deleted by hide.
// Every call with the display lock held.
class PowerOffWindow
{
public:
    // `permille` of the ring filled; `alarmLost`: a line says that a pending alarm will not ring.
    void show( int permille, bool alarmLost );

    // The last picture: the ring full, the page black, "release the key".
    void showDone();

    void hide();

private:
    void build();

    lv_obj_t *m_shade = nullptr;
    lv_obj_t *m_ring = nullptr;
    lv_obj_t *m_title = nullptr;
    lv_obj_t *m_hint = nullptr;
    lv_obj_t *m_alarm = nullptr;
};
