#pragma once

#include <cstdint>

#include "AnswerReader.h"
#include "Radar.h"

// Reads a radar picture (RainViewer, and EUMETSAT's lightning: PNG, 512 x 512, 8 bits each of red, green, blue and opacity) piece by piece into the
// cells of a Radar, row by row, so that the megabyte it unpacks to is never in memory. The unpacking itself is the
// derived class's: the ESP32's ROM has it, the host tests do without.
class RadarPicture : public AnswerReader
{
public:
    static const int Pixels = 512;

    enum Kind
    {
        Rain,
        Cover,     // opaque where no radar sees
        Lightning  // opaque where it flashed; adds to the cells, which begin as 0
    };

    // The service's map ends there (tenths of a degree); nearer to the pole a kilometre has no end of pixels.
    static const int LastLatitude = 850;

    // The service's zoom for a latitude in tenths of a degree: the finest that holds the whole circle, at most 7.
    static int zoomOf( int latitude );

    // The row being read and the one above it: too large for a task's stack.
    static const int PixelSize = 4;
    static const int RowSize = Pixels * PixelSize;
    struct Rows
    {
        uint8_t pixels[RowSize];
        uint8_t above[RowSize];
    };

    // `cells`: Radar::Size squared.
    RadarPicture( Kind kind, int latitude, uint8_t *cells, Rows &rows );

    void feed( const char *text, int length ) override;

    // The whole picture arrived.
    bool complete() const;

protected:
    ~RadarPicture() = default;

    // Packed bytes (zlib); the derived class gives what they unpack to to unpacked().
    virtual void onPacked( const uint8_t *data, int length ) = 0;
    void unpacked( const uint8_t *data, int length );

private:
    void endRow();
    // The picture's row or column of a cell's.
    int sourceOf( int cell ) const;

    Kind m_kind;
    float m_pixelsPerKm;
    uint8_t *m_cells;
    // The file's parts: a signature of 8 bytes, then chunks: length, type, data, 4 bytes of checksum.
    int m_position = 0;  // in the signature or the chunk
    bool m_inChunks = false;
    uint32_t m_chunkLength = 0;
    char m_chunkType[4] = {};
    uint8_t m_header[13] = {};
    bool m_good = true;
    // The rows: a byte that names the filter, then the pixels.
    int m_filter = -1;
    int m_filled = 0;
    int m_row = 0;
    int m_nextCell = 0;  // the next row of cells
    Rows &m_rows;
};
