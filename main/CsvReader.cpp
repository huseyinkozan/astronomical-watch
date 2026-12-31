#include "CsvReader.h"

#include <cstring>

CsvReader::CsvReader( const char *const *names, int count, char separator )
    : m_names( names ), m_count( count < MaxWanted ? count : MaxWanted ), m_separator( separator )
{
    memset( m_wanted, -1, sizeof( m_wanted ) );
}

void CsvReader::feed( const char *text, int length )
{
    for ( int i = 0; i < length; ++i ) {
        const char c = text[i];
        if ( m_quoted ) {
            if ( c == '"' && !m_quoteSeen ) {
                m_quoteSeen = true;
                continue;
            }
            if ( m_quoteSeen && c != '"' ) {
                m_quoted = false;
            }
            m_quoteSeen = false;
        } else if ( c == '"' && m_length == 0 && m_separator == ',' ) {
            m_quoted = true;
            continue;
        }
        if ( !m_quoted && c == m_separator ) {
            endCell();
        } else if ( !m_quoted && c == '\n' ) {
            endRow();
        } else if ( c != '\r' && m_length < CellSize - 1 ) {
            m_word[m_length++] = c;
        }
    }
}

void CsvReader::finish()
{
    if ( m_column > 0 || m_length > 0 ) {
        endRow();
    }
}

void CsvReader::endCell()
{
    m_word[m_length] = '\0';
    if ( m_column < MaxColumns ) {
        if ( m_header ) {
            // EiBi writes a column's width after its name.
            m_word[strcspn( m_word, ":" )] = '\0';
            for ( int i = 0; i < m_count; ++i ) {
                if ( strcmp( m_word, m_names[i] ) == 0 ) {
                    m_wanted[m_column] = static_cast<int8_t>( i );
                }
            }
        } else if ( m_wanted[m_column] >= 0 ) {
            memcpy( m_cells[m_wanted[m_column]], m_word, m_length + 1 );
        }
        ++m_column;
    }
    m_length = 0;
}

void CsvReader::endRow()
{
    endCell();
    if ( !m_header ) {
        onRow( m_cells );
    }
    m_header = false;
    m_quoted = false;
    m_quoteSeen = false;
    m_column = 0;
    memset( m_cells, 0, sizeof( m_cells ) );
}
