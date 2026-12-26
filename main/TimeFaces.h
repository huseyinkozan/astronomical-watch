#pragma once

#include <cstdint>

#include "AnalogClock.h"
#include "Corners.h"
#include "FaceConfig.h"

// The time faces (docs/superpowers/specs/2026-12-25-time-faces-design.md): other ways to show the time
// than digits and hands, made of AnalogClock's parts for the active and the always-on face. What
// is past is filled, now is amber, what is to come is an outline. Plain C++ for the host tests.
class TimeFaces
{
public:
    struct Input
    {
        bool timeValid;
        int year;
        int month;
        int day;
        int hour;
        int minute;
        int second;
        bool seconds;  // the active face, with the page's seconds on
        float cometSecond;  // `second` with its fraction, for the comet
        // setSky(): without a location the rest is not set.
        bool located;
        bool south;
        float latitude;
        float longitude;
        int64_t now;  // Unix time
        bool sunUp;
        int solarSeconds;     // of the apparent solar day
        int siderealSeconds;  // of the local sidereal day
        // The sunrise and sunset of the day or of the night's day before, and the last sunset, in hours of the
        // watch's time (0 to 24); not known on a day without them.
        bool sunKnown;
        float sunrise;
        float sunset;
        float lastSunset;
        float dayPart;  // how much of the day (sunUp) or the night has passed, 0 to 1
    };

    // The sky's part of `input`, whose time is already set. `now`: the same moment as Unix time.
    static void setSky( Input &input, const Corners::Input &corners, double latitude, double longitude, int equationOfTime, int64_t now );

    // Hands the page's time face to `drawPart` part by part, from the back, around the clock's centre;
    // nothing without a valid time or when ready() is false.
    static void draw( const FaceConfig::Page &page, int radius, const Input &input, AnalogClock::DrawPart drawPart, void *context );

    // False for the sun and star clock without a location.
    static bool ready( const FaceConfig::Page &page, const Input &input );

    // The part of the face that changes with the second (left, top, right, bottom around the clock's
    // centre); false when none does.
    static bool secondsBox( const FaceConfig::Page &page, int box[4] );

    // The comet's part at `second`, with its path of the last second; false on a face without a comet.
    static bool cometBox( const FaceConfig::Page &page, int radius, float second, int box[4] );

    // The time in the face's own count, e.g. "Ezani 10:40"; empty on a face without one.
    static void dialTime( const FaceConfig::Page &page, const Input &input, char *out, int size );
};
