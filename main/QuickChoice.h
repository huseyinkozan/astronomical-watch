#pragma once

#include "lvgl.h"

// What the watch face and the stacked pages show while a finger drags along the marks at the right edge:
// black, with the number and the name of the face or part there. A face takes a tenth of a second and more to draw, too
// slow to follow the finger; the chosen one is drawn at the release. Called with the display lock held.
class QuickChoice
{
public:
    void build( lv_obj_t *parent );

    // `place`: 0 the first of the `count` ones shown. The texts are kept, not copied; `detail` may be empty.
    void show( int place, int count, const char *name, const char *detail );
    void hide();
    bool isShown() const;
    // Its object, to be put under the marks; and gone with its page.
    lv_obj_t *object() const;
    void forget();

private:
    lv_obj_t *m_shade = nullptr;
    lv_obj_t *m_number = nullptr;
    lv_obj_t *m_name = nullptr;
    lv_obj_t *m_detail = nullptr;
    bool m_shown = false;
};
