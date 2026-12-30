#pragma once

#include "JsonReader.h"
#include "Launches.h"

// The Space Devs' Launch Library 2 (docs/internet.md): the address and the reader of its answer. All that depends on the
// service is here and in LaunchLibrary.cpp. HTTPS only.
class LaunchLibrary : public JsonReader
{
public:
    static const char *const Url;

    explicit LaunchLibrary( Launches &launches );

    bool complete() const;

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    void startLaunch();

    Launches &m_launches;
    bool m_listed = false;
    // Of the launch being read.
    Launches::Launch m_launch = {};
    int m_status = 0;
    int m_precision = 0;
};
