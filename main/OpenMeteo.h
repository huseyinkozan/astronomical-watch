#pragma once

#include <cstdint>

#include "Air.h"
#include "JsonReader.h"
#include "Sea.h"
#include "TideLevels.h"
#include "Weather.h"

// Open-Meteo (docs/internet.md): its questions, and the readers of its answers. All that depends on the
// service is here and in OpenMeteo.cpp: the address, the names of the values, their units and the weather codes. When it
// changes its form, or another service takes its place, nothing else changes. Names it does not know are passed over.
class OpenMeteo : public JsonReader
{
public:
    // The question for the forecast at `latitude`, `longitude` (tenths of a degree) with the days of the zone
    // `zoneName` (empty: the place's own); returns its length, 0 when it does not fit.
    static int forecastUrl( int latitude, int longitude, const char *zoneName, char *url, int size );
    // Only the zone's UTC offset now, without a place.
    static int offsetUrl( const char *zoneName, char *url, int size );

    explicit OpenMeteo( Weather &weather );

    // The whole answer arrived with what the pages need: the times, temperatures and weather of every hour
    // and day. Another value may be missing (Weather::Unknown).
    bool complete() const;

    // The asked zone's offset; false when missing, impossible or cut.
    bool offsetMinutes( int &minutes ) const;

private:
    static const int FieldCount = 16;

    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    Weather &m_weather;
    bool m_hasOffset = false;
    int m_offsetSeconds = 0;
    int64_t m_firstDayTime = 0;
    uint8_t m_received[FieldCount] = {};  // how many values each field brought
};

// Its sea forecast, another address with an answer of the same form.
class OpenMeteoSea : public JsonReader
{
public:
    static int url( int latitude, int longitude, char *url, int size );

    explicit OpenMeteoSea( Sea &sea );

    // The whole answer arrived with evenly spaced times. Where there is no sea all its values are null: Sea::exists
    // stays false.
    bool complete() const;

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    Sea &m_sea;
    bool m_uneven = false;
};

// Its air quality forecast (the models of Copernicus, CAMS), likewise.
class OpenMeteoAir : public JsonReader
{
public:
    static int url( int latitude, int longitude, char *url, int size );

    explicit OpenMeteoAir( Air &air );

    // The whole answer arrived with evenly spaced times and the quality index of at least one hour.
    bool complete() const;

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    Air &m_air;
    bool m_uneven = false;
    bool m_hasIndex = false;
};

// The height of the sea with its tide, likewise.
class OpenMeteoTide : public JsonReader
{
public:
    static int url( int latitude, int longitude, char *url, int size );

    explicit OpenMeteoTide( TideLevels &tide );

    // The whole answer arrived with evenly spaced times; fills in the waters. On land, and on some coasts, all its values
    // are null: then there are none.
    bool complete();

private:
    void onValue( const char *object, const char *key, int index, const char *text ) override;
    void onObjectEnd( const char *object ) override;

    TideLevels &m_tide;
    int64_t m_firstHour = 0;
    int m_count = 0;
    bool m_uneven = false;
    int16_t m_hours[TideLevels::HourCount];
};
