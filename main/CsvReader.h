#pragma once

#include <cstdint>

#include "AnswerReader.h"

// Reads a table of comma-separated (or otherwise separated) values piece by piece, so that it is never in memory at once. The first row names the
// columns: a reader asks for the ones it needs by name. Plain C++ for the host tests.
class CsvReader : public AnswerReader
{
public:
    void feed( const char *text, int length ) override;
    // The last row may end without a line break.
    void finish();

protected:
    static const int CellSize = 48;  // a longer value is cut

    // `names`: the columns wanted; values come by their places in it.
    CsvReader( const char *const *names, int count, char separator = ',' );
    ~CsvReader() = default;

    // A row's values, "" where it has none.
    virtual void onRow( const char ( *cells )[CellSize] ) = 0;

    static const int MaxWanted = 9;

private:
    void endCell();
    void endRow();

    static const int MaxColumns = 40;
    const char *const *m_names;
    int m_count;
    char m_separator;
    int8_t m_wanted[MaxColumns];  // by column: the place in m_names, -1: passed over
    char m_cells[MaxWanted][CellSize] = {};
    char m_word[CellSize] = {};
    int m_length = 0;
    int m_column = 0;
    bool m_header = true;
    bool m_quoted = false;
    bool m_quoteSeen = false;  // inside quotes: the end, or the first of two that stand for one
};
