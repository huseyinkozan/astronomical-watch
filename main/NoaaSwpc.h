#pragma once

#include "JsonReader.h"
#include "SpaceWeather.h"

// NOAA's Space Weather Prediction Center (docs/internet.md): the addresses and the readers of its answers, one of each per
// question. All that depends on the service is here and in NoaaSwpc.cpp. HTTPS only.
class NoaaSwpc
{
public:
    static const char *const KpUrl;
    static const char *const ScalesUrl;
    static const char *const FlaresUrl;
    static const char *const WindUrl;
    static const char *const RegionsUrl;

    // Kp measured and forecast, from a day before `now` on.
    class KpReader : public JsonReader
    {
    public:
        KpReader( SpaceWeather::Magnetic &magnetic, int64_t now );
        bool complete() const;

    private:
        void onValue( const char *object, const char *key, int index, const char *text ) override;
        void onObjectEnd( const char *object ) override;

        SpaceWeather::Magnetic &m_magnetic;
        int64_t m_from;
        int64_t m_time = 0;
        int m_tenths = -1;
        bool m_uneven = false;
    };

    class ScalesReader : public JsonReader
    {
    public:
        explicit ScalesReader( SpaceWeather::Magnetic &magnetic );

    private:
        void onValue( const char *object, const char *key, int index, const char *text ) override;
        void onObjectEnd( const char *object ) override;

        SpaceWeather::Magnetic &m_magnetic;
        // Of the day being read.
        uint8_t m_radio = SpaceWeather::Unknown;
        uint8_t m_particles = SpaceWeather::Unknown;
        uint8_t m_chance = SpaceWeather::Unknown;
    };

    // The strongest flare of the day before `now`.
    class FlaresReader : public JsonReader
    {
    public:
        FlaresReader( SpaceWeather::Sun &sun, int64_t now );

    private:
        void onValue( const char *object, const char *key, int index, const char *text ) override;
        void onObjectEnd( const char *object ) override;

        SpaceWeather::Sun &m_sun;
        int64_t m_now;
        int64_t m_time = 0;
        char m_class = '\0';
        uint16_t m_tenths = 0;
    };

    class WindReader : public JsonReader
    {
    public:
        explicit WindReader( SpaceWeather::Sun &sun );

    private:
        void onValue( const char *object, const char *key, int index, const char *text ) override;
        void onObjectEnd( const char *object ) override;

        SpaceWeather::Sun &m_sun;
    };

    // The spot groups of the newest day. The answer holds a month, the newest day first: enough() ends it early.
    class RegionsReader : public JsonReader
    {
    public:
        explicit RegionsReader( SpaceWeather::Sun &sun );
        bool complete() const;
        bool enough() const override;

    private:
        void onValue( const char *object, const char *key, int index, const char *text ) override;
        void onObjectEnd( const char *object ) override;

        SpaceWeather::Sun &m_sun;
        int64_t m_newest = 0;
        int64_t m_day = 0;
        int m_latitude = 0;
        int m_longitude = 0;
        int m_area = 0;
        int m_count = 0;
        bool m_older = false;
    };
};
