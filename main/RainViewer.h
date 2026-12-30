#pragma once

#include <cstdint>

#include "JsonReader.h"
#include "Radar.h"

// RainViewer's rain radar (docs/internet.md): the addresses and the reader of its list of pictures; RadarPicture reads the
// pictures.
class RainViewer : public JsonReader
{
public:
    static const char *const Url;

    // The list has at least one picture.
    bool complete() const;

    // The last pictures, the newest is 0.
    int count() const;
    int64_t timeOfFrame( int back ) const;

    // The address of a picture around a place (tenths of a degree), and that of where radars see; the length, 0 when it does
    // not fit.
    int frameUrl( int back, int latitude, int longitude, char *url, int size ) const;
    int coverUrl( int latitude, int longitude, char *url, int size ) const;

private:
    static const int TextSize = 48;
    struct Frame
    {
        int64_t time;
        char path[TextSize];
    };

    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    char m_host[TextSize] = {};  // without "https://"
    Frame m_next = {};
    Frame m_frames[Radar::FrameCount] = {};  // the newest first
    int m_count = 0;
};
