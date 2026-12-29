#pragma once

#include "FaceConfig.h"
#include "Language.h"

// A face page in two short texts, for choosing one without drawing it (QuickChoice); the portal's list
// says the same (`faceName` in index.html). Plain C++ for the host tests.
class FaceName
{
public:
    // The clock.
    static Language::Text clock( const FaceConfig::Page &page );

    // What tells it from the other faces with that clock; Language::TextCount: nothing.
    static Language::Text detail( const FaceConfig::Page &page );
};
