#pragma once

#include "FaceConfig.h"
#include "lvgl.h"

// What the watch face shows while a finger drags along the marks at the right edge: black, with the
// number and the name of the face there. A face takes a tenth of a second and more to draw, too slow to
// follow the finger; the chosen one is drawn at the release. Called with the display lock held.
class FaceScrub
{
public:
    void build( lv_obj_t *parent );

    // `place`: 0 the first of the `count` faces shown.
    void show( int place, int count, const FaceConfig::Page &page );
    void hide();
    bool isShown() const;

private:
    lv_obj_t *m_shade = nullptr;
    lv_obj_t *m_number = nullptr;
    lv_obj_t *m_name = nullptr;
    lv_obj_t *m_detail = nullptr;
    bool m_shown = false;
};
