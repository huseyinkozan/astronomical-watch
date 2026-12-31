// Damaged answers for every reader of data that comes from outside: the internet services, the radar's picture, the
// setup portal's forms, the saved face pages and alarms. Only the sanitizers judge (SANITIZE=1 sh tests/run_host_tests.sh).
//     fuzz_test <seed> <seconds>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include <zlib.h>

#include "Alarms.h"
#include "CelesTrak.h"
#include "Cobs.h"
#include "Emsc.h"
#include "EiBi.h"
#include "Radio.h"
#include "FMbassy.h"
#include "FaceConfig.h"
#include "JplCad.h"
#include "LaunchLibrary.h"
#include "NoaaSwpc.h"
#include "OpenMeteo.h"
#include "PortalForm.h"
#include "RadarPicture.h"
#include "RainViewer.h"
#include "SevenTimer.h"

static const int64_t s_now = 1798629060;
static std::mt19937 s_random;

static int below( size_t limit )
{
    return static_cast<int>( s_random() % limit );
}

static std::string load( const char *name )
{
    std::string text;
    FILE *file = fopen( name, "rb" );
    if ( file == nullptr ) {
        printf( "Cannot open %s\n", name );
        exit( 1 );
    }
    char part[4096];
    size_t length = 0;
    while ( ( length = fread( part, 1, sizeof( part ), file ) ) > 0 ) {
        text.append( part, length );
    }
    fclose( file );
    return text;
}

static void damageOnce( std::string &text, bool json )
{
    static const char *s_values[] = { "1e308", "-1e308", "99999999999999999999", "-2147483649", "null", "\"\"", "-1",
                                      "1e10", "\"9999-99-99T99:99\"", "NaN" };
    const size_t at = below( text.size() );
    switch ( below( 8 ) ) {
    case 0:
        text[at] = static_cast<char>( below( 256 ) );
        break;
    case 1:
        text.erase( at, below( 200 ) );
        break;
    case 2:
        text.insert( at, text.substr( below( text.size() ), below( 2000 ) ) );
        break;
    case 3:
        text.insert( at, std::string( below( 5000 ), json ? "[{\"9,:]}"[below( 8 )] : static_cast<char>( below( 256 ) ) ) );
        break;
    case 4:
        text.resize( at );
        break;
    case 5: {
        // Another value after a colon.
        const size_t colon = json ? text.find( ':', at ) : std::string::npos;
        const size_t end = colon != std::string::npos ? text.find_first_of( ",}]", colon ) : std::string::npos;
        if ( end != std::string::npos ) {
            text.replace( colon + 1, end - colon - 1, s_values[below( 10 )] );
        }
        break;
    }
    case 6:
        text.insert( at, std::string( below( 300 ), 'A' ) );
        break;
    default:
        text[at] = static_cast<char>( text[at] ^ ( 1 << below( 8 ) ) );
        break;
    }
}

static std::string damaged( std::string text, bool json )
{
    const int count = 1 + below( 8 );
    for ( int i = 0; i < count && !text.empty(); ++i ) {
        damageOnce( text, json );
    }
    return text;
}

// In parts of any length, each in a block of its own size, so that a read past it is noticed.
template <class Reader> static void feed( Reader &reader, const std::string &text )
{
    size_t at = 0;
    while ( at < text.size() ) {
        size_t length = 1 + below( 256 );
        if ( length > text.size() - at ) {
            length = text.size() - at;
        }
        std::unique_ptr<char[]> part( new char[length] );
        memcpy( part.get(), text.data() + at, length );
        reader.feed( part.get(), static_cast<int>( length ) );
        at += length;
    }
}

static void readAnswer( int service, const std::string &text )
{
    switch ( service ) {
    case 0: {
        Weather weather = {};
        OpenMeteo reader( weather );
        feed( reader, text );
        if ( reader.complete() ) {
            weather.hourAt( s_now );
            weather.dayAt( s_now / 86400, s_now );
        }
        break;
    }
    case 1: {
        Sea sea = {};
        OpenMeteoSea reader( sea );
        feed( reader, text );
        if ( reader.complete() ) {
            sea.stepAt( s_now );
            sea.dayOf( s_now / 86400, 180 );
        }
        break;
    }
    case 2: {
        Seeing seeing = {};
        SevenTimer reader( seeing );
        feed( reader, text );
        break;
    }
    case 3: {
        Satellite::Elements elements = {};
        CelesTrak reader( elements );
        feed( reader, text );
        break;
    }
    case 4: {
        SpaceWeather::Magnetic magnetic = {};
        NoaaSwpc::KpReader reader( magnetic, s_now );
        feed( reader, text );
        break;
    }
    case 5: {
        SpaceWeather::Magnetic magnetic = {};
        NoaaSwpc::ScalesReader reader( magnetic );
        feed( reader, text );
        break;
    }
    case 6: {
        SpaceWeather::Sun sun = {};
        NoaaSwpc::FlaresReader reader( sun, s_now );
        feed( reader, text );
        break;
    }
    case 7: {
        SpaceWeather::Sun sun = {};
        NoaaSwpc::WindReader reader( sun );
        feed( reader, text );
        break;
    }
    case 8: {
        SpaceWeather::Sun sun = {};
        NoaaSwpc::RegionsReader reader( sun );
        feed( reader, text );
        break;
    }
    case 9: {
        Quakes quakes = {};
        Emsc reader( quakes, s_now );
        feed( reader, text );
        break;
    }
    case 10: {
        Asteroids asteroids = {};
        JplCad reader( asteroids );
        feed( reader, text );
        break;
    }
    case 11: {
        Comet comet = {};
        Cobs reader( comet );
        feed( reader, text );
        break;
    }
    case 12: {
        Launches launches = {};
        LaunchLibrary reader( launches );
        feed( reader, text );
        break;
    }
    case 14: {
        Air air = {};
        OpenMeteoAir reader( air );
        feed( reader, text );
        if ( reader.complete() ) {
            air.hourAt( s_now );
            air.dayOf( s_now / 86400, 180 );
        }
        break;
    }
    case 15: {
        TideLevels tide = {};
        OpenMeteoTide reader( tide );
        feed( reader, text );
        if ( reader.complete() ) {
            int lowest = 0;
            int highest = 0;
            tide.range( lowest, highest );
            const int64_t time = s_now + below( 12 * 86400 ) - 2 * 86400;
            if ( tide.at( time ).valid ) {
                tide.centimetresAt( time );
            }
        }
        break;
    }
    default: {
        RainViewer reader;
        feed( reader, text );
        char url[160];
        if ( reader.complete() ) {
            reader.frameUrl( reader.count() - 1, 410, 290, url, sizeof( url ) );
        }
        break;
    }
    }
}

// The watch unpacks with the ROM's tinfl (Internet.cpp).
class Picture : public RadarPicture
{
public:
    Picture( Kind kind, int latitude, uint8_t *cells, Rows &rows ) : RadarPicture( kind, latitude, cells, rows )
    {
        inflateInit( &m_stream );
    }

    ~Picture()
    {
        inflateEnd( &m_stream );
    }

protected:
    void onPacked( const uint8_t *data, int length ) override
    {
        uint8_t out[4096];
        m_stream.next_in = const_cast<uint8_t *>( data );
        m_stream.avail_in = static_cast<unsigned>( length );
        do {
            m_stream.next_out = out;
            m_stream.avail_out = sizeof( out );
            const int result = m_over ? Z_STREAM_END : inflate( &m_stream, 0 );
            m_over = result != Z_OK && result != Z_BUF_ERROR;
            unpacked( out, static_cast<int>( sizeof( out ) - m_stream.avail_out ) );
        } while ( !m_over && m_stream.avail_out == 0 );
    }

private:
    z_stream m_stream = {};
    bool m_over = false;
};

static void addNumber( std::string &out, uint32_t value )
{
    for ( int shift = 24; shift >= 0; shift -= 8 ) {
        out += static_cast<char>( value >> shift );
    }
}

static void addChunk( std::string &out, const char *type, const std::string &data )
{
    const std::string body = type + data;
    addNumber( out, static_cast<uint32_t>( data.size() ) );
    out += body;
    addNumber( out, static_cast<uint32_t>( crc32( 0, reinterpret_cast<const Bytef *>( body.data() ), static_cast<uInt>( body.size() ) ) ) );
}

// A 512 x 512 picture as the service sends it, RGBA, with noise in it and every row filter.
static std::string makePicture()
{
    std::string rows;
    for ( int y = 0; y < 512; ++y ) {
        rows += static_cast<char>( y % 5 );
        for ( int x = 0; x < 512 * 4; ++x ) {
            rows += static_cast<char>( ( x / 64 + y / 16 ) % 3 == 0 ? below( 256 ) : 0 );
        }
    }
    std::vector<Bytef> packed( compressBound( rows.size() ) );
    uLongf length = packed.size();
    compress( packed.data(), &length, reinterpret_cast<const Bytef *>( rows.data() ), rows.size() );
    std::string header;
    addNumber( header, 512 );
    addNumber( header, 512 );
    header += std::string( "\x08\x06\x00\x00\x00", 5 );
    std::string png = "\x89PNG\r\n\x1a\n";
    addChunk( png, "IHDR", header );
    addChunk( png, "IDAT", std::string( reinterpret_cast<const char *>( packed.data() ), length ) );
    addChunk( png, "IEND", "" );
    return png;
}

static bool readPicture( const std::string &png, int latitude )
{
    static Radar s_radar;
    static RadarPicture::Rows s_rows;
    const RadarPicture::Kind kind = static_cast<RadarPicture::Kind>( below( 3 ) );
    Picture picture( kind, latitude, kind == RadarPicture::Lightning ? s_radar.flashes : s_radar.rain[0], s_rows );
    feed( picture, png );
    s_radar.latitude = static_cast<int16_t>( latitude );
    s_radar.longitude = static_cast<int16_t>( below( 3601 ) - 1800 );
    s_radar.drawLines();
    s_radar.nearest( 0, latitude / 10.0, s_radar.longitude / 10.0 );
    s_radar.nearestFlash( latitude / 10.0, s_radar.longitude / 10.0 );
    Radar::Strike strikes[Radar::MostStrikes];
    s_radar.strikes( strikes );
    return picture.complete();
}

static void readForms( const std::string &save )
{
    static PortalForm::Received s_received;
    static char s_text[FaceConfig::EncodedSize];
    std::string body = damaged( save, false ).c_str();
    PortalForm::read( &body[0], 0, s_received );
    if ( s_received.facesValid ) {
        FaceConfig::encode( s_received.faces, s_text, sizeof( s_text ) );
    }
    EmergencyCard card = {};
    PortalForm::readCard( damaged( "name=Ay%C5%9Fe&blood=A+Rh%2B&allergies=x&medication=&contact=y&phone=%2B90&note=z", false ).c_str(), card );
    WifiNetworks stored = {};
    stored.add( "Home", "a password" );
    WifiNetworks networks = {};
    PortalForm::readNetworks( damaged( "n0=Home&p0=&n1=Phone&p1=12345678&n2=%C5%9E&p2=", false ).c_str(), stored, networks );
}

static void readFm( const std::string &transmitters, const std::string &stations )
{
    static FmList s_list;
    static FMbassy::Found s_found;
    s_list = {};
    s_found = {};
    FMbassy::Transmitters first( s_list, s_found, { 41.0, 29.0 } );
    first.feed( transmitters.data(), static_cast<int>( transmitters.size() ) );
    first.finish();
    FMbassy::Stations second( s_list, s_found );
    second.feed( stations.data(), static_cast<int>( stations.size() ) );
    second.finish();
    FMbassy::sort( s_list );
}

static void readShort( const std::string &schedule )
{
    static ShortList s_list;
    EiBi reader( s_list, { 41.0, 29.0 } );
    reader.feed( schedule.data(), static_cast<int>( schedule.size() ) );
    reader.finish();
    uint16_t rows[20];
    Radio::shortWave( below( 1000000 ) * 600LL, below( 2 ) == 0, s_list, rows, 20 );
}

int main( int argc, char **argv )
{
    const int seed = argc > 1 ? atoi( argv[1] ) : 1;
    const int seconds = argc > 2 ? atoi( argv[2] ) : 10;
    s_random.seed( static_cast<unsigned>( seed ) );
    static const char *s_files[] = { "open_meteo", "open_meteo_sea", "seven_timer", "celestrak", "swpc_kp", "swpc_scales",
                                     "swpc_flares", "swpc_wind", "swpc_regions", "emsc", "jpl_cad", "cobs", "launch_library",
                                     "rainviewer", "open_meteo_air", "open_meteo_tide" };
    const int fileCount = sizeof( s_files ) / sizeof( s_files[0] );
    std::string answers[fileCount];
    for ( int i = 0; i < fileCount; ++i ) {
        answers[i] = load( ( std::string( "tests/" ) + s_files[i] + "_answer.json" ).c_str() );
    }
    const std::string png = makePicture();
    // Not at a random place: near the poles the reader refuses every picture.
    if ( !readPicture( png, 410 ) ) {
        printf( "The undamaged picture is not read\n" );
        return 1;
    }
    static FaceConfig::Pages s_pages;
    static char s_text[FaceConfig::EncodedSize];
    FaceConfig::defaults( s_pages );
    FaceConfig::encode( s_pages, s_text, sizeof( s_text ) );
    const std::string pages = s_text;
    Alarms::Definition alarm = {};
    char alarmText[32] = {};
    Alarms::encode( alarm, alarmText, sizeof( alarmText ) );

    const std::string transmitters = load( "tests/fmbassy_fm.csv" );
    const std::string stations = load( "tests/fmbassy_stations.csv" );
    const std::string schedule = load( "tests/eibi_b26.csv" );
    const std::string save = load( "tests/portal_save_form.txt" );

    long count = 0;
    const time_t end = time( nullptr ) + seconds;
    while ( time( nullptr ) < end ) {
        for ( int i = 0; i < fileCount; ++i ) {
            readAnswer( i, damaged( answers[i], true ) );
        }
        // Slow by its length: seldom.
        if ( below( 8 ) == 0 ) {
            readFm( damaged( transmitters, false ), damaged( stations, false ) );
            readShort( damaged( schedule, false ) );
            ++count;
        }
        if ( FaceConfig::decode( damaged( pages, false ).c_str(), s_pages ) ) {
            FaceConfig::encode( s_pages, s_text, sizeof( s_text ) );
        }
        if ( Alarms::decode( damaged( alarmText, false ).c_str(), alarm ) ) {
            char again[32];
            Alarms::encode( alarm, again, sizeof( again ) );
        }
        readForms( save );
        count += fileCount + 5;
        if ( below( 4 ) == 0 ) {
            readPicture( damaged( png, false ), below( 1801 ) - 900 );
            ++count;
        }
    }
    printf( "Fuzz: seed %d, %ld damaged inputs\n", seed, count );
    return 0;
}
