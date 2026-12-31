#include "RadarPicture.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "Angles.h"

namespace {

// The width of a pixel at `latitude` (tenths of a degree) in km.
double pixelKm( int latitude, int zoom )
{
    return 40075.017 / 256 / ( 1 << zoom ) * cos( Angles::toRadians( latitude / 10.0 ) );
}

// RainViewer's colours: sand and see-through below about 0.2 mm/h, blue, then yellow, then red.
Radar::Cell cellOf( const uint8_t *pixel )
{
    const int red = pixel[0];
    const int green = pixel[1];
    const int blue = pixel[2];
    if ( pixel[3] < 150 ) {
        return Radar::Dry;
    }
    if ( pixel[3] < 255 ) {
        return Radar::Weak;
    }
    // The blues have no more red than 136; the strongest echoes are pink and white.
    if ( red > 150 ) {
        return green > 150 && blue < 100 ? Radar::Moderate : Radar::Heavy;
    }
    return Radar::Light;
}

uint8_t paeth( int left, int above, int corner )
{
    const int guess = left + above - corner;
    const int toLeft = std::abs( guess - left );
    const int toAbove = std::abs( guess - above );
    const int toCorner = std::abs( guess - corner );
    return static_cast<uint8_t>( toLeft <= toAbove && toLeft <= toCorner ? left : ( toAbove <= toCorner ? above : corner ) );
}

}  // namespace

int RadarPicture::zoomOf( int latitude )
{
    int zoom = 7;
    while ( zoom > 1 && pixelKm( latitude, zoom ) * ( Pixels / 2 - 1 ) < Radar::Radius ) {
        --zoom;
    }
    return zoom;
}

RadarPicture::RadarPicture( Kind kind, int latitude, uint8_t *cells, Rows &rows ) :
    m_kind( kind ), m_pixelsPerKm( static_cast<float>( 1 / pixelKm( latitude, zoomOf( latitude ) ) ) ), m_cells( cells ), m_rows( rows )
{
    memset( &m_rows, 0, sizeof( m_rows ) );
    if ( kind != Lightning ) {
        memset( m_cells, Radar::Dry, Radar::Size * Radar::Size );
    }
    m_good = latitude >= -LastLatitude && latitude <= LastLatitude;
}

int RadarPicture::sourceOf( int cell ) const
{
    return static_cast<int>( floorf( Pixels / 2 + ( cell - Radar::Radius ) * m_pixelsPerKm ) );
}

bool RadarPicture::complete() const
{
    return m_good && m_row == Pixels;
}

void RadarPicture::feed( const char *text, int length )
{
    static const uint8_t s_signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    static const uint8_t s_header[13] = { 0, 0, Pixels >> 8, Pixels & 0xFF, 0, 0, Pixels >> 8, Pixels & 0xFF, 8, 6, 0, 0, 0 };
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>( text );
    int i = 0;
    while ( i < length && m_good ) {
        if ( !m_inChunks ) {
            m_good = bytes[i++] == s_signature[m_position++];
            if ( m_position == 8 ) {
                m_inChunks = true;
                m_position = 0;
            }
            continue;
        }
        if ( m_position < 4 ) {
            m_chunkLength = m_chunkLength << 8 | bytes[i++];
            ++m_position;
            // A picture this small has no chunk of a megabyte.
            m_good = m_position < 4 || m_chunkLength < 1 << 20;
            continue;
        }
        if ( m_position < 8 ) {
            m_chunkType[m_position++ - 4] = static_cast<char>( bytes[i++] );
            continue;
        }
        const int done = m_position - 8;
        const int left = static_cast<int>( m_chunkLength ) - done;
        if ( left > 0 ) {
            const int part = left < length - i ? left : length - i;
            if ( memcmp( m_chunkType, "IDAT", 4 ) == 0 ) {
                onPacked( bytes + i, part );
            } else if ( memcmp( m_chunkType, "IHDR", 4 ) == 0 ) {
                for ( int k = 0; k < part && done + k < 13; ++k ) {
                    m_header[done + k] = bytes[i + k];
                }
                // Another size or kind of colours: "Zoom Level Not Supported" comes so.
                m_good = done + part < 13 || memcmp( m_header, s_header, 13 ) == 0;
            }
            m_position += part;
            i += part;
            continue;
        }
        // The checksum is passed over: the connection has its own.
        ++m_position;
        ++i;
        if ( m_position == static_cast<int>( m_chunkLength ) + 12 ) {
            m_position = 0;
            m_chunkLength = 0;
        }
    }
}

void RadarPicture::unpacked( const uint8_t *data, int length )
{
    for ( int i = 0; i < length && m_row < Pixels; ++i ) {
        if ( m_filter < 0 ) {
            m_filter = data[i];
            continue;
        }
        const int at = m_filled++;
        const int left = at >= PixelSize ? m_rows.pixels[at - PixelSize] : 0;
        const int above = m_rows.above[at];
        int guess = 0;
        if ( m_filter == 1 ) {
            guess = left;
        } else if ( m_filter == 2 ) {
            guess = above;
        } else if ( m_filter == 3 ) {
            guess = ( left + above ) / 2;
        } else if ( m_filter == 4 ) {
            guess = paeth( left, above, at >= PixelSize ? m_rows.above[at - PixelSize] : 0 );
        }
        m_rows.pixels[at] = static_cast<uint8_t>( data[i] + guess );
        if ( m_filled == RowSize ) {
            endRow();
        }
    }
}

void RadarPicture::endRow()
{
    while ( m_nextCell < Radar::Size && sourceOf( m_nextCell ) <= m_row ) {
        const int dy = m_nextCell - Radar::Radius;
        for ( int x = 0; x < Radar::Size; ++x ) {
            const int dx = x - Radar::Radius;
            if ( dx * dx + dy * dy <= Radar::Radius * Radar::Radius ) {
                const uint8_t *pixel = m_rows.pixels + sourceOf( x ) * PixelSize;
                uint8_t &cell = m_cells[m_nextCell * Radar::Size + x];
                if ( m_kind == Lightning ) {
                    cell = pixel[3] > 127 ? 1 : cell;
                } else {
                    cell = m_kind == Rain ? cellOf( pixel ) : ( pixel[3] > 0 ? Radar::NoRadar : Radar::Dry );
                }
            }
        }
        ++m_nextCell;
    }
    memcpy( m_rows.above, m_rows.pixels, RowSize );
    m_filter = -1;
    m_filled = 0;
    ++m_row;
}
