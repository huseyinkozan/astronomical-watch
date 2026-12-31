#include "EumetView.h"

#include <cmath>
#include <cstdio>

#include "Angles.h"
#include "Dates.h"
#include "RadarPicture.h"

namespace {

const double s_worldMetres = 40075016.686;  // around the equator, as the map services count
const int s_step = 300;
const int s_late = 900;  // a picture is there after 12 to 17 minutes
const double s_farthest = 65;  // degrees around the Earth's middle

}  // namespace

bool EumetView::sees( int latitude, int longitude )
{
    return cos( Angles::toRadians( latitude / 10.0 ) ) * cos( Angles::toRadians( longitude / 10.0 ) ) > cos( Angles::toRadians( s_farthest ) );
}

int EumetView::url( int back, int64_t now, int latitude, int longitude, char *url, int size )
{
    const int64_t time = ( now - s_late ) / s_step * s_step - back * s_step;
    int year = 0;
    int month = 0;
    int day = 0;
    Dates::civil( static_cast<int>( time / 86400 ), year, month, day );
    const int minute = static_cast<int>( time % 86400 / 60 );
    const double x = s_worldMetres * longitude / 3600;
    const double y = s_worldMetres / ( 2 * M_PI ) * asinh( tan( Angles::toRadians( latitude / 10.0 ) ) );
    const double half = s_worldMetres / 256 / ( 1 << RadarPicture::zoomOf( latitude ) ) * ( RadarPicture::Pixels / 2 );
    const int length = snprintf( url, size,
                                 "https://view.eumetsat.int/geoserver/wms?service=WMS&version=1.1.1&request=GetMap&layers=mtg_fd:li_afa&styles=&srs=EPSG:3857"
                                 "&bbox=%.0f,%.0f,%.0f,%.0f&width=%d&height=%d&format=image/png&transparent=true&time=%04d-%02d-%02dT%02d:%02d:00Z",
                                 x - half, y - half, x + half, y + half, RadarPicture::Pixels, RadarPicture::Pixels, year, month, day, minute / 60, minute % 60 );
    return length < size ? length : 0;
}
