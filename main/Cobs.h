#pragma once

#include "Comet.h"
#include "JsonReader.h"

// COBS, the comet observers' database at the Crni Vrh observatory (docs/internet.md): the address and the reader of its
// planner's answer. All that depends on the service is here and in Cobs.cpp. HTTPS only.
class Cobs : public JsonReader
{
public:
    // Of the comets that stand high enough in the coming night of a place (tenths of a degree); 0: `url` is too small.
    static int url( int latitude, int longitude, char *url, int size );

    // Keeps the brightest; the moment and the place are left to the caller.
    explicit Cobs( Comet &comet );

    // The answer arrived whole, also when it lists none.
    bool complete() const;

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    void startComet();

    Comet &m_comet;
    bool m_planned = false;
    // Of the comet being read.
    Comet m_read = {};
    double m_magnitude = 0;
    double m_rightAscension = 0;
    double m_declination = 0;
};
