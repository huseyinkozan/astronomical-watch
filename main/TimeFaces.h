#pragma once

#include <cstdint>

#include "AnalogClock.h"
#include "Comet.h"
#include "Corners.h"
#include "FaceConfig.h"
#include "FaceTable.h"
#include "Passes.h"

// The time faces (docs/superpowers/specs/2026-12-25-time-faces-design.md): other ways to show the time
// than digits and hands, made of AnalogClock's parts for the active and the always-on face. What
// is past is filled, now is amber, what is to come is an outline. Plain C++ for the host tests.
class TimeFaces
{
public:
    // The point below a space station, for the Earth, and the one a minute later; degrees.
    struct Station
    {
        bool known;
        float latitude;
        float longitude;
        float nextLatitude;
        float nextLongitude;
    };

    // The direction of a bright comet on the Sun's orbit of 24 hours, turns from its highest place.
    struct BrightComet
    {
        bool known;
        float turn;
    };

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
        // setHijri(): month 0 without it; day 0 when it is not known.
        int hijriMonth;
        int hijriDay;
        int hijriLength;     // days in the month
        float hijriDayPart;  // how much of the Hijri day has passed, 0 to 1
        Station stations[Passes::StationCount];  // by Passes::StationId
        BrightComet brightComet;
        bool fieldLines;  // SpaceWeather::disturbed: the magnetic field's lines around the Suns
    };

    // Computed once a minute, not at each drawing. Not known from null or old elements.
    static void setStations( Station places[Passes::StationCount], const Passes::Station *const stations[Passes::StationCount], int64_t now );
    static BrightComet cometAt( const Comet *comet, int64_t now, double longitude );

    // The sky's part of `input`, whose time is already set. `now`: the same moment as Unix time.
    static void setSky( Input &input, const Corners::Input &corners, double latitude, double longitude, int equationOfTime, int64_t now );

    // The Hijri date at `now`, for the rings.
    static void setHijri( Input &input, const FaceTable &table, int64_t now );

    // Hands the page's time face to `drawPart` part by part, from the back, around the clock's centre;
    // nothing without a valid time or when ready() is false.
    static void draw( const FaceConfig::Page &page, int radius, const Input &input, AnalogClock::DrawPart drawPart, void *context );

    // False for the sun and star clock and the Hijri rings without a location.
    static bool ready( const FaceConfig::Page &page, const Input &input );

    // The part of the face that changes with the second (left, top, right, bottom around the clock's
    // centre) from the second before `second` to it; false when none does.
    static bool secondsBox( const FaceConfig::Page &page, int radius, int second, int box[4] );

    // The comet's part at `second`, with its path of the last second; false on a face without a comet.
    static bool cometBox( const FaceConfig::Page &page, int radius, float second, int box[4] );

    // The time in the face's own count, e.g. "Ezani 10:40"; empty on a face without one.
    static void dialTime( const FaceConfig::Page &page, const Input &input, char *out, int size );

    // The lines (x0, y0, x1, y1) of a Petal part, from its place: the rim up to `filled` (0 to 250) of its
    // length, then what is inside. Returns how many.
    enum PetalInside
    {
        PetalEmpty,
        PetalLeaf,  // a midrib and veins
        PetalBean   // one bent line, as on a coffee bean
    };
    static const int PetalRimLines = 16;
    static const int MaxPetalLines = 28;
    static int petalLines( int x1, int y1, int filled, int inside, float lines[MaxPetalLines][4] );

    // The seeds of a sunflower one by one from the middle: each 137.508 degrees further, on circles that give
    // every seed the same room. Begin with a Seed of zeros; false beyond `reach`.
    struct Seed
    {
        int count;
        float x;
        float y;
        float cosine;
        float sine;
    };
    static bool nextSeed( Seed &seed, float reach );
};
