"""Mock-ups of the third round (2026-12-26): the Earth inside the Sun's day. Needs Natural Earth's
ne_110m_land.geojson (tools/make_land_mask.py names its address): tools/.venv/bin/python mock3.py <geojson>"""
import json
import math
import os
import sys
import numpy
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mock.py')).read().split('\ndef sheet(')[0])
LAT, LON = 41, 29
ORBIT = 147


def landMap():
    """Land by quarter degree: rows from the north."""
    image = Image.new('L', (1440, 720))
    draw = ImageDraw.Draw(image)
    for feature in json.load(open(sys.argv[1], encoding='utf-8'))['features']:
        geometry = feature['geometry']
        for polygon in geometry['coordinates'] if geometry['type'] == 'MultiPolygon' else [geometry['coordinates']]:
            draw.polygon([((x + 180) * 4, (90 - y) * 4) for x, y in polygon[0]], fill=255)
    return numpy.array(image) > 0


LAND = landMap()


def dayHalf(declination):
    """Half the day's length in hours at the wearer's place."""
    c = -math.tan(math.radians(LAT)) * math.tan(math.radians(declination)) - 0.0145 / math.cos(math.radians(LAT)) / math.cos(math.radians(declination))
    return math.degrees(math.acos(max(-1, min(1, c)))) / 15


def latitudes(kind, q):
    """The latitude at the part q (0 to 1) of the Earth's radius."""
    if kind == 'world':
        return 90 - q * 150  # the whole world down to 60 S, equal steps
    return numpy.degrees(numpy.arccos(numpy.minimum(q, 1)))  # the northern half as from far above


def face(kind, solar, declination, idle=False, clock=None):
    """The Sun at the solar time `solar`; the wearer's meridian points up, to the Sun's place at noon."""
    im, d = new()
    half = dayHalf(declination)
    sun = (solar - 12) / 24
    for i in range(120):
        turn = i / 120
        off = abs((turn + 0.5) % 1 - 0.5) * 24
        if abs((turn - sun + 0.5) % 1 - 0.5) > 23 / ORBIT / 2 / math.pi and (off <= half or i % 2 == 0):
            disc(d, *at(turn, ORBIT), 2 if off <= half else 1.2, fill=AMBER if off <= half else mix(AMBER, .5))
    for s in (-1, 1):
        line(d, at(s * half / 24, ORBIT - 9), at(s * half / 24, ORBIT + 9), AMBER, 3)
    for h in range(24):
        turn = (h - 13.07) / 24  # noon by the watch's time
        up = abs((turn + 0.5) % 1 - 0.5) * 24 <= half
        if h % 3 == 0: text(d, *at(turn, 178), str(h), WHITE if up else GREY, 20)
        else: disc(d, *at(turn, 171), 1.2, fill=DIM)
    x, y = at(sun, ORBIT)
    if abs((sun + 0.5) % 1 - 0.5) * 24 <= half:
        disc(d, x, y, 12, fill=AMBER)
        for a in range(12): line(d, at(a / 12, 15, x, y), at(a / 12, 19, x, y), AMBER, 2)
    else: disc(d, x, y, 12, fill=(0, 0, 0)); disc(d, x, y, 12, edge=AMBER, w=3)
    if clock: text(d, CX, 25, clock)
    im = im.resize((W, H), Image.LANCZOS)
    # The Earth pixel by pixel.
    R = 108
    px = numpy.array(im)
    ys, xs = numpy.mgrid[0:H, 0:W]
    dx, dy = xs - CX, ys - CY
    q = numpy.hypot(dx, dy) / R
    turn = numpy.arctan2(dx, -dy) / 2 / math.pi  # clockwise from the top
    lat = latitudes(kind, q)
    # From above the north pole the east runs counter-clockwise.
    lon = (LON - turn * 360 + 180) % 360 - 180
    hour = numpy.radians((turn - sun) * 360)
    height = numpy.sin(numpy.radians(lat)) * math.sin(math.radians(declination)) + numpy.cos(numpy.radians(lat)) * math.cos(math.radians(declination)) * numpy.cos(hour)
    land = LAND[numpy.clip(((90 - lat) * 4).astype(int), 0, 719), numpy.clip(((lon + 180) * 4).astype(int), 0, 1439)]
    on = q < 1
    light = on & (height > -0.0145)
    if idle:
        dot = (xs % 2 == 0) & (ys % 2 == 0)
        px[on & land & light & dot] = (255, 255, 255)
        px[on & land & ~light & (xs % 4 == 0) & (ys % 4 == 0)] = (255, 255, 255)
    else:
        px[on & ~land & light] = (18, 52, 110)
        px[on & land & light] = (120, 190, 110)
        px[on & ~land & ~light] = (0, 0, 0)
        px[on & land & ~light] = (40, 58, 40)
    im = Image.fromarray(px)
    over = ImageDraw.Draw(im)
    over.ellipse((CX - R, CY - R, CX + R, CY + R), outline=(90, 110, 150) if not idle else (255, 255, 255))
    here = (90 - LAT) / 150 * R if kind == 'world' else math.cos(math.radians(LAT)) * R
    over.ellipse((CX - 5, CY - here - 5, CX + 5, CY - here + 5), fill=(255, 70, 60), outline=(255, 255, 255))
    return im


pictures = [face('world', 13.3, 23.3, clock='14:20'), face('world', 21.6, 23.3), face('world', 9, -23.4),
            face('north', 13.3, 23.3), face('north', 21.6, 23.3), face('world', 13.3, 23.3, idle=True)]
sheet = Image.new('RGB', (3 * (W + 10) - 10, 2 * (H + 10) - 10), (60, 60, 60))
for i, picture in enumerate(pictures):
    sheet.paste(picture, (i % 3 * (W + 10), i // 3 * (H + 10)))
sheet.save(f'{OUT}/round3-earth.png')
