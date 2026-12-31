#pragma once

#include "JsonReader.h"
#include "Passes.h"
#include "Satellite.h"

// CelesTrak's orbital elements of the space stations (docs/internet.md): the address and the reader of the answer. All that
// depends on the service is here and in CelesTrak.cpp.
class CelesTrak : public JsonReader
{
public:
    static const char *const Urls[Passes::StationCount];

    explicit CelesTrak( Satellite::Elements &elements );

    // The whole answer arrived with every element.
    bool complete() const;

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    Satellite::Elements &m_elements;
    int m_received = 0;  // a bit per element
};
