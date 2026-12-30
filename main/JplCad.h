#pragma once

#include "Asteroids.h"
#include "JsonReader.h"

// NASA JPL's close approaches (docs/internet.md): the address and the reader of its answer. All that depends on the
// service is here and in JplCad.cpp. HTTPS only.
class JplCad : public JsonReader
{
public:
    static const char *const Url;

    explicit JplCad( Asteroids &asteroids );

    // The answer arrived whole, also when it lists none.
    bool complete() const;

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    // The answer names its columns once, then gives rows of bare values.
    enum Column
    {
        Name,
        Time,
        Distance,
        Magnitude,
        TimeError,
        ColumnCount
    };

    Asteroids &m_asteroids;
    int m_columns[ColumnCount] = { -1, -1, -1, -1, -1 };
    int m_lastColumn = -1;
    bool m_none = false;
    // Of the row being read.
    Asteroids::Pass m_pass = {};
    double m_distance = 0;
    bool m_certain = true;
};
