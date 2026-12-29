#include "JsonReader.h"

#include <cstring>

void JsonReader::feed( const char *text, int length )
{
    for ( int i = 0; i < length; ++i ) {
        const char c = text[i];
        if ( m_inString && !m_escaped && c == '"' ) {
            m_inString = false;
            continue;
        }
        if ( !m_inString ) {
            switch ( c ) {
            case '"':
                m_inString = true;
                m_hasWord = true;
                continue;
            case ':':
                memcpy( m_key, m_word, sizeof( m_key ) );
                m_length = 0;
                m_word[0] = '\0';
                m_hasWord = false;
                continue;
            case '{':
            case '[':
                open( c == '[' );
                continue;
            case ',':
                endValue();
                if ( m_depth > 0 && m_depth <= MaxLevels && m_levels[m_depth - 1].index >= 0 ) {
                    ++m_levels[m_depth - 1].index;
                }
                continue;
            case '}':
            case ']':
                endValue();
                close();
                continue;
            case ' ':
            case '\n':
            case '\r':
            case '\t':
                continue;
            default:
                m_hasWord = true;
                break;
            }
        }
        m_escaped = m_inString && !m_escaped && c == '\\';
        if ( m_length < WordSize - 1 ) {
            m_word[m_length++] = c;
            m_word[m_length] = '\0';
        }
    }
}

void JsonReader::open( bool array )
{
    if ( m_depth < MaxLevels ) {
        Level &level = m_levels[m_depth];
        const bool inArray = m_depth > 0 && m_levels[m_depth - 1].index >= 0;
        memcpy( level.name, inArray ? m_levels[m_depth - 1].name : m_key, sizeof( level.name ) );
        level.index = array ? 0 : -1;
    }
    ++m_depth;
}

void JsonReader::close()
{
    if ( m_depth == 0 ) {
        return;
    }
    if ( m_depth <= MaxLevels && m_levels[m_depth - 1].index < 0 ) {
        onObjectEnd( m_levels[m_depth - 1].name );
    }
    m_ended = --m_depth == 0;
}

void JsonReader::endValue()
{
    if ( m_hasWord && m_depth > 0 && m_depth <= MaxLevels ) {
        const Level &level = m_levels[m_depth - 1];
        if ( level.index < 0 ) {
            onValue( level.name, m_key, -1, m_word );
        } else {
            onValue( m_depth > 1 ? m_levels[m_depth - 2].name : "", level.name, level.index, m_word );
        }
    }
    m_length = 0;
    m_word[0] = '\0';
    m_hasWord = false;
}

bool JsonReader::ended() const
{
    return m_ended;
}
