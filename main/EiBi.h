#pragma once

#include <cstddef>
#include <cstdint>

#include "Astronomy.h"
#include "CsvReader.h"
#include "ShortList.h"

// EiBi's list of the short wave broadcasts of a season (docs/internet.md): one file for the world, of which only the broadcasts
// to the place's part of the world are kept.
class EiBi : public CsvReader
{
public:
    // The broadcasters' seasons, a number that grows: from the last Sunday of March and of October.
    static int season( int64_t now );
    // No place goes out.
    static void url( int season, char *url, size_t size );

    EiBi( ShortList &list, const Astronomy::Observer &observer );
    // The file was one of broadcasts.
    bool any() const;

    // "Mo-Fr", "Sa,Su", "1245"... as bits, Monday first; "" all; 0: single days and what is not regular.
    static uint8_t days( const char *text );

private:
    void onRow( const char ( *cells )[CellSize] ) override;
    int nameOf( const char *text );

    ShortList &m_list;
    Astronomy::Observer m_observer;
    bool m_any = false;
};
