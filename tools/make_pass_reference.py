#!/usr/bin/env python3
"""Makes tests/pass_reference.csv: the space station's places and its visible passes from the elements in
tests/celestrak_answer.json, by the sgp4 package and Skyfield (tools/setup_reference.sh):

    tools/.venv/bin/python tools/make_pass_reference.py

"P,<unix>,<x>,<y>,<z>": km, true equator and mean equinox. "V,<latitude>,<longitude>,<appears>,<highest>,<vanishes>,
<highest altitude>": passes over 10 degrees in the 7 days from START, the Sun below -6 degrees, the station in the Sun."""

import json
import os
from datetime import datetime, timezone

from sgp4.api import Satrec
from sgp4 import omm
from skyfield.api import EarthSatellite, load, load_file, wgs84

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
START = datetime(2026, 12, 30, 9, 0, tzinfo=timezone.utc)
PLACES = [(41.0, 29.0), (51.5, 0.0), (40.4, -3.7), (-33.9, 151.2), (1.3, 103.8), (59.3, 18.1), (35.7, 139.7), (-54.8, -68.3)]


def main():
    with open(os.path.join(ROOT, 'tests/celestrak_answer.json')) as file:
        fields = json.load(file)[0]
    satrec = Satrec()
    omm.initialize(satrec, fields)
    ts = load.timescale(builtin=True)
    satellite = EarthSatellite.from_satrec(satrec, ts)
    planets = load_file(os.path.join(ROOT, 'tools/.venv/skyfield-data/de421.bsp'))
    start = int(START.timestamp())
    rows = []
    for k in range(60):
        unix = start - 86400 + k * 13337
        jd = unix / 86400 + 2440587.5
        error, r, _ = satrec.sgp4(int(jd), jd - int(jd))
        assert error == 0
        rows.append('P,%d,%.3f,%.3f,%.3f' % (unix, *r))
    def at(unix):
        return ts.from_datetime(datetime.fromtimestamp(unix, timezone.utc))
    for latitude, longitude in PLACES:
        place = wgs84.latlon(latitude, longitude)
        times, events = satellite.find_events(place, at(start), at(start + 7 * 86400), altitude_degrees=10)
        times = [t.utc_datetime().timestamp() for t in times]
        for i in range(1, len(events) - 1):
            if list(events[i - 1:i + 2]) != [0, 1, 2]:
                continue
            seconds = list(range(int(times[i - 1]) + 1, int(times[i + 1]) + 1))
            t = ts.from_datetimes([datetime.fromtimestamp(s, timezone.utc) for s in seconds])
            sun = (planets['earth'] + place).at(t).observe(planets['sun']).apparent().altaz()[0].degrees
            altitude = (satellite - place).at(t).altaz()[0].degrees
            lit = satellite.at(t).is_sunlit(planets)
            seen = [k for k in range(len(seconds)) if lit[k] and sun[k] < -6]
            if not seen or seen[-1] - seen[0] < 30:
                continue
            top = max(seen, key=lambda k: altitude[k])
            rows.append('V,%.1f,%.1f,%d,%d,%d,%.1f' % (latitude, longitude, seconds[seen[0]], seconds[top], seconds[seen[-1]], altitude[top]))
    with open(os.path.join(ROOT, 'tests/pass_reference.csv'), 'w') as file:
        file.write('\n'.join(rows) + '\n')
    print(len(rows), 'rows')


main()
