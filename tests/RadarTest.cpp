// Host test of main/Radar.cpp, RadarPicture.cpp and RainViewer.cpp. Build and run: sh tests/run_host_tests.sh
// rainviewer_answer.json: the service's list of 2026-12-30, 15:59 UTC. The pictures are made here, with each of PNG's row
// filters; onPacked() gets their bytes unpacked already (on the watch the ROM unpacks them).

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "EumetView.h"
#include "Radar.h"
#include "RadarPicture.h"
#include "RainViewer.h"

static int s_checks = 0;
static int s_failures = 0;

static void check( const char *name, long long value, long long expected )
{
    ++s_checks;
    if ( value != expected ) {
        printf( "FAIL %s: %lld, expected %lld\n", name, value, expected );
        ++s_failures;
    }
}

class PlainPicture : public RadarPicture
{
public:
    PlainPicture( Kind kind, int latitude, uint8_t *cells ) : RadarPicture( kind, latitude, cells, m_ownRows ) {}

private:
    void onPacked( const uint8_t *data, int length ) override { unpacked( data, length ); }

    Rows m_ownRows;
};

static const int s_pixels = RadarPicture::Pixels;

static void addChunk( std::vector<uint8_t> &file, const char *type, const uint8_t *data, size_t length )
{
    for ( int shift = 24; shift >= 0; shift -= 8 ) {
        file.push_back( static_cast<uint8_t>( length >> shift ) );
    }
    file.insert( file.end(), type, type + 4 );
    file.insert( file.end(), data, data + length );
    file.insert( file.end(), 4, 0 );
}

// The file of a picture, row `y` by filter y % 5, its data in chunks of 10000 bytes.
static std::vector<uint8_t> makeFile( const std::vector<uint8_t> &image, uint8_t colourType = 6 )
{
    const int rowSize = s_pixels * 4;
    std::vector<uint8_t> rows;
    for ( int y = 0; y < s_pixels; ++y ) {
        const int filter = y % 5;
        rows.push_back( static_cast<uint8_t>( filter ) );
        for ( int i = 0; i < rowSize; ++i ) {
            const int left = i >= 4 ? image[y * rowSize + i - 4] : 0;
            const int above = y > 0 ? image[( y - 1 ) * rowSize + i] : 0;
            const int corner = i >= 4 && y > 0 ? image[( y - 1 ) * rowSize + i - 4] : 0;
            const int guess = left + above - corner;
            const int a = abs( guess - left );
            const int b = abs( guess - above );
            const int c = abs( guess - corner );
            const int guesses[5] = { 0, left, above, ( left + above ) / 2, a <= b && a <= c ? left : ( b <= c ? above : corner ) };
            rows.push_back( static_cast<uint8_t>( image[y * rowSize + i] - guesses[filter] ) );
        }
    }
    static const uint8_t s_signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    std::vector<uint8_t> file( s_signature, s_signature + 8 );
    const uint8_t header[13] = { 0, 0, 2, 0, 0, 0, 2, 0, 8, colourType, 0, 0, 0 };
    addChunk( file, "IHDR", header, 13 );
    addChunk( file, "tEXt", header, 13 );
    for ( size_t at = 0; at < rows.size(); at += 10000 ) {
        addChunk( file, "IDAT", rows.data() + at, rows.size() - at < 10000 ? rows.size() - at : 10000 );
    }
    addChunk( file, "IEND", nullptr, 0 );
    return file;
}

static void setPixel( std::vector<uint8_t> &image, int x, int y, uint32_t rgba )
{
    for ( int i = 0; i < 4; ++i ) {
        image[( y * s_pixels + x ) * 4 + i] = static_cast<uint8_t>( rgba >> ( 24 - 8 * i ) );
    }
}

static void feed( PlainPicture &picture, const std::vector<uint8_t> &file, size_t length, int piece )
{
    for ( size_t at = 0; at < length; at += piece ) {
        const size_t part = length - at < static_cast<size_t>( piece ) ? length - at : piece;
        picture.feed( reinterpret_cast<const char *>( file.data() + at ), static_cast<int>( part ) );
    }
}

int main( int argc, char **argv )
{
    if ( argc < 2 ) {
        printf( "usage: radar_test <answer>\n" );
        return 1;
    }
    static char text[4096];
    FILE *answer = fopen( argv[1], "r" );
    const int length = answer != nullptr ? static_cast<int>( fread( text, 1, sizeof( text ), answer ) ) : 0;
    if ( answer != nullptr ) {
        fclose( answer );
    }

    // The list.
    static const int s_pieces[3] = { 256, 7, 100000 };
    for ( int i = 0; i < 3; ++i ) {
        RainViewer list;
        check( "no list yet", list.complete(), 0 );
        for ( int at = 0; at < length; at += s_pieces[i] ) {
            list.feed( text + at, length - at < s_pieces[i] ? length - at : s_pieces[i] );
        }
        check( "list complete", list.complete(), 1 );
        check( "pictures", list.count(), Radar::FrameCount );
        check( "ten minutes apart", list.timeOfFrame( 0 ) - list.timeOfFrame( 6 ), 3600 );
        char url[160];
        check( "picture's address", list.frameUrl( 0, 410, 290, url, sizeof( url ) ) > 0, 1 );
        check( "host", strncmp( url, "http://tilecache.rainviewer.com/v2/radar/", 41 ), 0 );
        check( "place", strstr( url, "/512/7/41.0/29.0/2/0_0.png" ) != nullptr, 1 );
        check( "address too long", list.frameUrl( 0, 410, 290, url, 40 ), 0 );
        check( "cover's address", list.coverUrl( -338, -705, url, sizeof( url ) ) > 0, 1 );
        check( "cover", strcmp( url, "http://tilecache.rainviewer.com/v2/coverage/0/512/7/-33.8/-70.5/0/0_0.png" ), 0 );
    }

    check( "zoom at the equator", RadarPicture::zoomOf( 0 ), 7 );
    check( "zoom at 60 N", RadarPicture::zoomOf( 600 ), 7 );
    check( "zoom at 65 N", RadarPicture::zoomOf( 650 ), 6 );
    check( "zoom at 77 S", RadarPicture::zoomOf( -770 ), 5 );

    // A picture: the service's colours in the middle, noise around it for the filters.
    Radar *radar = new Radar();
    radar->latitude = 410;
    radar->longitude = 290;
    std::vector<uint8_t> image( s_pixels * s_pixels * 4 );
    srand( 1 );
    for ( int y = 0; y < s_pixels; ++y ) {
        for ( int x = 0; x < s_pixels; ++x ) {
            const bool light = x >= 300 && x < 320 && y >= 200 && y < 220;
            setPixel( image, x, y, light ? 0x0091CAFF : ( x < 60 ? static_cast<uint32_t>( rand() ) & 0xFFFFFF00 : 0 ) );
        }
    }
    setPixel( image, 256, 256, 0xFFEE00FF );
    setPixel( image, 257, 256, 0xFF4400FF );
    setPixel( image, 258, 256, 0xDED097BE );
    setPixel( image, 259, 256, 0xFFAAFFFF );
    const std::vector<uint8_t> file = makeFile( image );
    static const int s_sizes[3] = { 256, 1000, 13 };
    for ( int i = 0; i < 3; ++i ) {
        PlainPicture picture( RadarPicture::Rain, 410, radar->rain[0] );
        feed( picture, file, file.size(), s_sizes[i] );
        check( "picture complete", picture.complete(), 1 );
        // 0.92 km a pixel: the middle's neighbour east is 1.08 pixels away.
        const uint8_t *middle = radar->rain[0] + Radar::Radius * Radar::Size + Radar::Radius;
        check( "yellow", middle[0], Radar::Moderate );
        check( "red", middle[1], Radar::Heavy );
        check( "sand", middle[2], Radar::Weak );
        check( "pink", middle[3], Radar::Heavy );
        check( "dry", middle[4], Radar::Dry );
        const Radar::Nearest nearest = radar->nearest( 0, 41.0, 29.0 );
        check( "rain near", nearest.any, 1 );
        // 44 pixels east and 36 north of the middle.
        check( "its distance", nearest.km >= 51 && nearest.km <= 54, 1 );
        check( "its direction", nearest.direction, 1 );
        check( "covered", nearest.covered, 1 );
    }
    {
        PlainPicture picture( RadarPicture::Rain, 410, radar->rain[1] );
        feed( picture, file, file.size() / 2, 256 );
        check( "half a picture", picture.complete(), 0 );
        PlainPicture other( RadarPicture::Rain, 410, radar->rain[1] );
        const std::vector<uint8_t> palette = makeFile( image, 3 );
        feed( other, palette, palette.size(), 256 );
        check( "another kind of picture", other.complete(), 0 );
        check( "no rain", radar->nearest( 1, 41.0, 29.0 ).any, 0 );
    }
    {
        // No radar east of the middle.
        for ( int y = 0; y < s_pixels; ++y ) {
            for ( int x = 0; x < s_pixels; ++x ) {
                setPixel( image, x, y, x > 280 || x == 240 ? 0x000000FF : 0 );  // 240: a seam
            }
        }
        const std::vector<uint8_t> cover = makeFile( image );
        PlainPicture picture( RadarPicture::Cover, 410, radar->cover );
        feed( picture, cover, cover.size(), 256 );
        check( "cover complete", picture.complete(), 1 );
        check( "seen in the middle", radar->nearest( 0, 41.0, 29.0 ).covered, 1 );
        check( "not seen in the east", radar->nearest( 0, 41.0, 30.0 ).covered, 0 );
        check( "a seam is seen", radar->isUnseen( Radar::Radius - 15, Radar::Radius ) || radar->isUnseen( Radar::Radius - 14, Radar::Radius ), 0 );
        check( "shown so", radar->cellAt( 1, Radar::Radius + 90, Radar::Radius ), Radar::NoRadar );
        check( "rain over it", radar->cellAt( 0, Radar::Radius + 48, Radar::Radius - 42 ), Radar::Light );
    }

    {
        PlainPicture picture( RadarPicture::Rain, 900, radar->rain[1] );
        feed( picture, file, file.size(), 256 );
        check( "none at the pole", picture.complete(), 0 );
    }

    {
        // Lightning: two pictures add up; the address holds the same square.
        const int count = s_pixels * s_pixels * 4;
        std::vector<uint8_t> first( count );
        std::vector<uint8_t> second( count );
        setPixel( first, 256 + 100, 256, 0xFEF9BDFF );
        setPixel( first, 256 + 101, 256, 0xFEF9BDFF );
        setPixel( second, 256, 256 - 50, 0xFEF9BDFF );
        setPixel( second, 256, 256 - 51, 0xFEF9BDFF );
        setPixel( second, 256, 256 - 120, 0xFEF9BD40 );
        const std::vector<uint8_t> *const images[2] = { &first, &second };
        for ( int i = 0; i < 2; ++i ) {
            PlainPicture picture( RadarPicture::Lightning, 410, radar->flashes );
            const std::vector<uint8_t> flashes = makeFile( *images[i] );
            feed( picture, flashes, flashes.size(), 500 );
            check( "lightning complete", picture.complete(), 1 );
        }
        Radar::Strike strikes[Radar::MostStrikes];
        check( "two strikes", radar->strikes( strikes ), 2 );
        check( "the northern one", strikes[0].x == Radar::Radius && abs( strikes[0].y - ( Radar::Radius - 46 ) ) <= 1, 1 );
        const Radar::Nearest nearest = radar->nearestFlash( 41.0, 29.0 );
        check( "lightning near", nearest.any && nearest.km >= 45 && nearest.km <= 48 && nearest.direction == 0, 1 );
        memset( radar->flashes, 1, sizeof( radar->flashes ) );
        check( "everywhere", radar->strikes( strikes ), Radar::MostStrikes );
        check( "here", radar->nearestFlash( 41.0, 29.0 ).km, 0 );
        memset( radar->flashes, 0, sizeof( radar->flashes ) );
        check( "none", radar->nearestFlash( 41.0, 29.0 ).any || radar->strikes( strikes ) != 0, 0 );

        check( "seen from Istanbul, Helsinki and Cape Town", EumetView::sees( 410, 290 ) && EumetView::sees( 602, 249 ) && EumetView::sees( -339, 184 ), 1 );
        check( "not from New York, Tokyo and Reykjavik", EumetView::sees( 407, -740 ) || EumetView::sees( 357, 1397 ) || EumetView::sees( 641, -219 ), 0 );
        char url[320];
        check( "an address", EumetView::url( 1, 1798728207, 410, 290, url, sizeof( url ) ) > 0, 1 );  // 2026-12-31 14:43:27 UTC
        check( "its time", strstr( url, "time=2026-12-31T14:20:00Z" ) != nullptr, 1 );
        check( "its square", strstr( url, "bbox=2915179,4699256,3541351,5325428" ) != nullptr, 1 );
        check( "no room", EumetView::url( 0, 1798728207, 410, 290, url, 100 ), 0 );
    }

    // Places and the map.
    float x = 0;
    float y = 0;
    radar->positionOf( 42.0, 29.0, x, y );
    check( "a degree north", y > 37 && y < 40, 1 );  // 111 km, a little more as the map stretches
    radar->positionOf( 41.0, 30.0, x, y );
    check( "a degree east", x > 233 && x < 235, 1 );
    radar->longitude = -1799;
    radar->positionOf( 41.0, 179.9, x, y );
    check( "over 180 degrees", x > 130 && x < 140, 1 );

    // The Bosphorus' ends lie on the coast: rows of the picture at 41.22 N (its mouth) near 29.1 E.
    radar->longitude = 290;
    radar->drawLines();
    int coast = 0;
    radar->positionOf( 41.22, 29.1, x, y );
    for ( int dy = -6; dy <= 6; ++dy ) {
        for ( int dx = -6; dx <= 6; ++dx ) {
            coast += radar->lines[( static_cast<int>( y ) + dy ) * Radar::Size + static_cast<int>( x ) + dx] == Radar::Coast;
        }
    }
    check( "coast at the Bosphorus", coast > 5, 1 );
    radar->latitude = 500;
    radar->longitude = 100;
    radar->drawLines();
    int coasts = 0;
    int borders = 0;
    for ( int i = 0; i < Radar::Size * Radar::Size; ++i ) {
        coasts += radar->lines[i] == Radar::Coast;
        borders += radar->lines[i] == Radar::Border;
    }
    check( "no coast in the middle of Germany", coasts, 0 );
    check( "few borders there", borders < 200, 1 );

    radar->latitude = 410;
    radar->longitude = 290;
    radar->makeScene( 1782058740 );
    check( "scene's pictures", radar->count, Radar::FrameCount );
    check( "scene's last one", radar->times[6], 1782058200 );
    check( "scene's rain", radar->nearest( 6, 41.0082, 28.9784 ).any, 1 );
    delete radar;

    printf( "Radar: %d checks, %d failures\n", s_checks, s_failures );
    return s_failures == 0 ? 0 : 1;
}
