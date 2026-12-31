#pragma once

#include <cstddef>

#include "Astronomy.h"
#include "CsvReader.h"
#include "FmList.h"

// FMbassy's lists of FM transmitters (docs/internet.md): a file per country, or per state of the United States and Brazil. The
// first one gives the frequencies around the place with the stations' ids, the second one their names.
class FMbassy
{
public:
    // A country or a state as a number for the settings: its two or four letters ("tr", "usca") in base 27; 0: none.
    static int area( const char *letters );
    static bool isArea( int area );

    // The two files' addresses; false for no area. No place goes out, only the country.
    static bool transmittersUrl( int area, char *url, size_t size );
    static bool stationsUrl( int area, char *url, size_t size );

    // The frequencies found, before they have their names.
    struct Found
    {
        static const int IdSize = 12;
        char ids[FmList::MaxCount][IdSize];
        float km[FmList::MaxCount];
    };

    class Transmitters : public CsvReader
    {
    public:
        Transmitters( FmList &list, Found &found, const Astronomy::Observer &observer );
        // The file was one of transmitters.
        bool any() const;

    private:
        void onRow( const char ( *cells )[CellSize] ) override;
        FmList &m_list;
        Found &m_found;
        Astronomy::Observer m_observer;
        bool m_any = false;
    };

    class Stations : public CsvReader
    {
    public:
        Stations( FmList &list, const Found &found );
        bool any() const;

    private:
        void onRow( const char ( *cells )[CellSize] ) override;
        FmList &m_list;
        const Found &m_found;
        bool m_any = false;
    };

    // By the frequency, after both files.
    static void sort( FmList &list );

    // `text` in the watch's letters (ASCII and the Turkish ones): other Latin letters lose their marks, others are left out;
    // false when some were.
    static bool toWatchLetters( const char *text, char *out, size_t size );
};
