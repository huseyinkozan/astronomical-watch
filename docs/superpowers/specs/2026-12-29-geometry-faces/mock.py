"""Mock-ups of the geometry faces, 19:19 on 29 December: tools/.venv/bin/python research/mockups/geometry/mock.py"""
import datetime, itertools, math, os
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, '../../../docs/superpowers/specs/2026-12-25-time-faces/mock.py')
exec(open(SOURCE).read().split('\ndef starCells(')[0].replace("'../../../..'", "'../../..'"))
HOUR, MINUTE = 7, 19
CLOCK = '19:19'
PAST, ROSE, GOLD = (125, 125, 125), (235, 105, 140), (150, 100, 30)
def hourLook(i): return dict(fill=PAST) if i < HOUR else dict(fill=AMBER) if i == HOUR else dict(edge=DIM)
def partLook(i, size):  # i-th part of `size` minutes
    return dict(fill=GREY) if (i + 1) * size <= MINUTE else dict(fill=AMBER) if i * size <= MINUTE else dict(edge=DIM)
def path(d, pts, c, w=1.5): d.line(P(pts), fill=c, width=round(w * K), joint='curve')

def venusPlace(day):  # Venus and the Sun from the Earth, AU, days from J2000 (mean elements)
    def planet(L0, rate, a, e, peri):
        M = math.radians(L0 + rate * day / 36525 - peri); E = M
        for _ in range(6): E = M + e * math.sin(E)
        x, y = a * (math.cos(E) - e), a * math.sqrt(1 - e * e) * math.sin(E); p = math.radians(peri)
        return np.array([x * math.cos(p) - y * math.sin(p), x * math.sin(p) + y * math.cos(p)])
    earth = planet(100.4644, 35999.3724, 1.0, .01671, 102.937)
    return planet(181.9791, 58517.8157, .72333, .00677, 131.564) - earth, -earth
def venus():
    im, d = new(); S = 98; cy = 268
    now = (datetime.date(2026, 12, 29) - datetime.date(2000, 1, 1)).days
    xy = lambda v: (CX + v[0] * S, cy - v[1] * S)
    days = list(range(now - 2922, now + 1, 3))
    pts = [xy(venusPlace(t)[0]) for t in days]
    for i in range(len(pts) - 1):
        path(d, pts[i:i + 2], mix((255, 235, 190), .25 + .6 * (i / len(pts)) ** 2), 1.6)
    disc(d, CX, cy, S, edge=(60, 45, 20), w=1)
    dist = [(np.hypot(*venusPlace(t)[0]), t) for t in range(now - 2922, now + 1)]
    for i in range(1, len(dist) - 1):
        if dist[i][0] < dist[i - 1][0] and dist[i][0] <= dist[i + 1][0]:
            print('Venus nearest', datetime.date(2000, 1, 1) + datetime.timedelta(dist[i][1]), round(dist[i][0], 3))
    v, s = venusPlace(now)
    disc(d, CX, cy, 6, fill=BLUE); disc(d, *xy(s), 9, fill=AMBER); disc(d, *xy(v), 7, fill=WHITE)
    text(d, CX, 45, CLOCK, px=48); text(d, CX, 478, '29 Ara', GREY); return im

def petal(a, b):  # between two neighbours of the triangular lattice
    a, b = np.array(a), np.array(b); m, v = (a + b) / 2, b - a; n = np.array([-v[1], v[0]]) * math.sqrt(3) / 2
    out = []
    for s in (1, -1):
        c = m + s * n; p, q = (a, b) if s == 1 else (b, a)
        t0, t1 = math.atan2(*(p - c)[::-1]), math.atan2(*(q - c)[::-1]); t1 = t0 + (t1 - t0 + math.pi) % (2 * math.pi) - math.pi
        out += [tuple(c + np.hypot(*v) * np.array([math.cos(t), math.sin(t)])) for t in np.linspace(t0, t1, 16)]
    return out
def flower():
    im, d = new(); L = 80
    spots = [(CX, CY)] + [at(k / 6, L) for k in range(6)]
    ring = [lerp(at(k / 6, 2 * L), at((k + 1) / 6, 2 * L), j / 2) for k in range(6) for j in range(2)]
    everything = spots + ring
    for a, b in itertools.combinations(everything, 2):
        if abs(math.dist(a, b) - L) < 1: poly(d, petal(a, b), edge=(62, 62, 62), w=1)
    disc(d, CX, CY, 2 * L + 9, edge=DIM, w=1.5)
    for i in range(12): poly(d, petal(ring[i], ring[(i + 1) % 12]), **hourLook(i))
    for i in range(6): poly(d, petal(spots[1 + i], spots[1 + (i + 1) % 6]), **partLook(i, 10))
    text(d, CX, 45, CLOCK, px=48); text(d, CX, 465, '29 Ara', GREY); return im

def torusPoint(turn, around, R, r, tilt):
    a, p = turn * 2 * math.pi, around * 2 * math.pi; q = R + r * math.cos(p)
    v = np.array([q * math.sin(a), q * math.cos(a), r * math.sin(p)]); c, s = math.cos(tilt), math.sin(tilt)
    return CX + v[0], CY - (v[1] * c + v[2] * s), v[2] * c - v[1] * s  # x, y, towards the viewer
def torusTop():  # one winding an hour, twelve windings round the ring
    im, d = new(); now = HOUR + MINUTE / 60; N = 12 * 120
    q = lambda i: torusPoint(i / N, i / 120, 105, 62, 0)
    disc(d, CX, CY, 167, edge=(50, 50, 50)); disc(d, CX, CY, 43, edge=(50, 50, 50))
    for under in (True, False):
        for i in range(N):
            a, b = q(i), q(i + 1)
            if (a[2] + b[2] < 0) != under: continue
            t = i / 120; c = AMBER if HOUR <= t < now else mix(WHITE, .35 + .4 * t / now) if t < now else (70, 70, 70)
            path(d, [a[:2], b[:2]], mix(c, .5) if under else c, 1.5 if under or t >= now else 3)
    x, y, _ = torusPoint(now / 12, now, 105, 62, 0); disc(d, x, y, 8, fill=WHITE)
    for h in range(12): disc(d, *at(h / 12, 180), 3 if h % 3 == 0 else 1.8, fill=GREY)
    text(d, CX, CY, CLOCK, px=24); text(d, CX, 35, '29 Ara', GREY); return im
def torusSide():  # the ring's twelve parts are the hours, seen from the side
    im, d = new(); tilt = math.radians(52); quads = []; A, B = 48, 20
    for i in range(A):
        for j in range(B):
            c = [torusPoint((i + u) / A, (j + v) / B, 112, 62, tilt) for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))]
            quads.append((sum(p[2] for p in c), i // 4, j, [p[:2] for p in c]))
    for z, h, j, pts in sorted(quads):
        light = .45 + .55 * (z / 4 + 150) / 300
        filled = h == HOUR and ((j + .5) / B) < MINUTE / 60
        poly(d, pts, fill=mix(PAST, light) if h < HOUR else mix(AMBER, light) if filled else (0, 0, 0),
             edge=mix(WHITE, light * .45) if h < HOUR else mix(AMBER, .7) if h == HOUR else (62, 62, 62), w=1)
    text(d, CX, 45, CLOCK, px=48); text(d, CX, 460, '29 Ara', GREY); return im

def pointed(turn, r0, r1, half):  # a narrow petal with a tip
    side = [(half * math.sin(math.pi * (k / 20) ** .8) ** .8 if 0 < k < 20 else 0, r0 + (r1 - r0) * k / 20) for k in range(21)]
    return [at(turn - w, r) for w, r in side] + [at(turn + w, r) for w, r in side[-2:0:-1]]
def leaf(turn, r0, r1, half, notch=0):  # a petal pointing outwards
    out = []
    for k in range(41):
        u = k / 40; s = -1 if u < .5 else 1; t = 1 - abs(2 * u - 1)
        w = math.sin(math.pi * t ** 1.4) ** .75 if t < 1 else 0
        r = r0 + (r1 - r0) * t; out.append(at(turn + s * half * w, r - (notch * max(0, 1 - w * 1.6) if t > .6 else 0)))
    return out
def sunflower():  # a seed a minute: 720 in twelve hours
    im, d = new(); now = HOUR * 60 + MINUTE
    for i in range(12): poly(d, pointed((i + .5) / 12, 126, 192, .038), **(dict(fill=GOLD) if i < HOUR else dict(fill=AMBER) if i == HOUR else dict(edge=DIM)))
    for n in range(720):
        x, y = at(n * 137.50776 / 360, 4.65 * math.sqrt(n + .5))
        if n < HOUR * 60: disc(d, x, y, 2.9, fill=mix((205, 150, 80), .45 + .55 * n / 420))
        elif n < now: disc(d, x, y, 3.3, fill=AMBER)
        elif n == now: disc(d, x, y, 4.5, fill=WHITE)
        else: disc(d, x, y, 1.2, fill=(95, 95, 95))
    text(d, CX, 34, CLOCK, px=36); text(d, CX, 472, '29 Ara', GREY); return im
def blossom():  # five petals of twelve minutes, twelve sepals of an hour
    im, d = new()
    for i in range(12): poly(d, pointed((i + .5) / 12, 114, 182, .032), **hourLook(i))
    for i in range(5):
        full = leaf((i + .5) / 5, 24, 112, .088, 12); part = min(1, max(0, MINUTE / 12 - i))
        if part >= 1: poly(d, full, fill=mix(ROSE, .62))
        else:
            if part > 0: poly(d, leaf((i + .5) / 5, 24, 24 + 88 * part, .088 * part ** .5, 0), fill=ROSE)
            poly(d, full, edge=ROSE if part > 0 else DIM, w=2)
    for i in range(20): line(d, at(i / 20, 8), at(i / 20, 20), AMBER, 1.5); disc(d, *at(i / 20, 21), 2, fill=AMBER)
    text(d, CX, 38, CLOCK, px=40); text(d, CX, 468, '29 Ara', GREY); return im
def honeycomb():  # 1 + 6 + 12 cells: minutes, tens of minutes, hours at their places on a dial
    im, d = new(); s = 41
    hexagon = lambda x, y, r: [at((k + .5) / 6 , r, x, y) for k in range(6)]
    for h in range(12):
        x, y = at(h / 12, s * (2 * math.sqrt(3) if h % 2 == 0 else 3)); look = hourLook(h)
        poly(d, hexagon(x, y, s - 4), **look); text(d, x, y, str(h or 12), (0, 0, 0) if 'fill' in look else GREY, 24)
    for i in range(6): poly(d, hexagon(*at(i / 6, s * math.sqrt(3)), s - 4), **partLook(i, 10))
    poly(d, hexagon(CX, CY, s - 4), edge=WHITE, w=2); text(d, CX, CY, str(MINUTE % 10), WHITE, 36)
    text(d, CX, 38, CLOCK, px=40); text(d, CX, 468, '29 Ara', GREY); return im

PHI = (1 + math.sqrt(5)) / 2
SIGNS = list(itertools.product((-1, 1), repeat=3))
CUBE = SIGNS
OCTA = [tuple(s if k == j else 0 for k in range(3)) for j in range(3) for s in (-1, 1)]
TETRA = [(1, 1, 1), (1, -1, -1), (-1, 1, -1), (-1, -1, 1)]
ICOSA = [p for a in (-1, 1) for b in (-PHI, PHI) for p in ((0, a, b), (a, b, 0), (b, 0, a))]
DODECA = SIGNS + [p for a in (-1 / PHI, 1 / PHI) for b in (-PHI, PHI) for p in ((0, a, b), (a, b, 0), (b, 0, a))]
def unit(points): v = np.array(points, float); return v / np.linalg.norm(v[0])
def edges(v):
    pairs = [(np.linalg.norm(v[a] - v[b]), a, b) for a, b in itertools.combinations(range(len(v)), 2)]; low = min(pairs)[0]
    return [(a, b) for l, a, b in pairs if l < low * 1.01]
for name, solid, count in (('tetra', TETRA, 6), ('cube', CUBE, 12), ('octa', OCTA, 12), ('dodeca', DODECA, 30), ('icosa', ICOSA, 30)):
    assert len(edges(unit(solid))) == count, name
def turned(v, z):  # so that the direction z looks at the viewer
    z = np.array(z, float) / np.linalg.norm(z); x = np.cross((0, 1, 0), z); x /= np.linalg.norm(x); return v @ np.array([x, np.cross(z, x), z]).T
def dodecahedron():  # the front face is the hour, its five triangles twelve minutes each
    im, d = new(); normals = unit(ICOSA)[:, ::-1];  # the icosahedron turned to be its dual
    v = turned(unit(DODECA), normals[0]); n = turned(normals, normals[0])
    top = max((p for p in v if p[2] > .7), key=lambda p: p[1]); a = math.atan2(top[0], top[1]); c, s = math.cos(a), math.sin(a)
    spin = np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]]); v, n = v @ spin, n @ spin
    if max(v[:, 1][v[:, 2] > .7]) < .6: v, n = v @ np.diag([1, -1, 1]), n @ np.diag([1, -1, 1])
    at3 = lambda p: (CX + p[0] * 178 * 3.4 / (4 - p[2]), 262 - p[1] * 178 * 3.4 / (4 - p[2]))
    for front in (False, True):
        for a, b in edges(v):
            if (v[a][2] + v[b][2] > -.1) == front: line(d, at3(v[a]), at3(v[b]), GREY if front else (55, 55, 55), 2 if front else 1)
    around = sorted((f for f in n if .1 < f[2] < .9), key=lambda f: math.atan2(f[0], f[1]) % (2 * math.pi))
    for i, f in enumerate(around): text(d, *at3(f * .80), str((HOUR + i) % 12 + 1), GREY, 26)
    face = sorted((p for p in v if p[2] > .7), key=lambda p: round(math.atan2(p[0], p[1]) % (2 * math.pi), 3) % 6.283)
    middle = at3((0, 0, v[:, 2].max()))
    for i in range(5):
        a, b = at3(face[i]), at3(face[(i + 1) % 5]); part = min(1, max(0, MINUTE / 12 - i))
        if part > 0: poly(d, [middle, a, lerp(a, b, part)], fill=mix(AMBER, .55) if part >= 1 else AMBER)
        poly(d, [middle, a, b], edge=AMBER, w=2)
    disc(d, *middle, 25, fill=(0, 0, 0), edge=AMBER, w=2); text(d, *middle, '19', WHITE, 30)
    text(d, CX, 38, CLOCK, px=40); text(d, CX, 474, '29 Ara', GREY); return im
def net():  # the dodecahedron opened: two flowers of six pentagons
    im, d = new(); r = 41; ap = r * math.cos(math.pi / 5)
    for half, (cx, cy, flip) in enumerate(((CX - 34, 158, 0), (CX + 34, 345, .5))):
        spots = [(cx, cy, flip)] + [(*at(k / 5 + .1 + flip, 2 * ap, cx, cy), flip + .5) for k in range(5)]
        for k, (x, y, turn) in enumerate(spots):
            i = half * 6 + k; pts = [at(j / 5 + turn, r - 2, x, y) for j in range(5)]
            if i == HOUR:
                for j in range(5):
                    part = min(1, max(0, MINUTE / 12 - j))
                    if part: poly(d, [(x, y), pts[j], lerp(pts[j], pts[(j + 1) % 5], part)], fill=AMBER)
                poly(d, pts, edge=AMBER, w=2.5)
            else: poly(d, pts, **hourLook(i))
            text(d, x, y, str(i or 12), (0, 0, 0) if i < HOUR else WHITE if i == HOUR else GREY, 22)
    text(d, CX, 30, CLOCK, px=30); return im
def cube():  # three faces in sight of four hours each: the half day
    im, d = new(); R = 138; corner = [at(k / 6, R) for k in range(6)]; O = (CX, CY)
    faces = [(corner[5], corner[0], O), (corner[1], corner[2], O), (corner[3], corner[4], O)]
    i = 0
    for f, (a, b, o) in enumerate(faces):
        u, v = (b[0] - a[0], b[1] - a[1]), (o[0] - a[0], o[1] - a[1])
        spot = lambda s, t: (a[0] + u[0] * s + v[0] * t, a[1] + u[1] * s + v[1] * t)
        for s, t in ((0, 0), (.5, 0), (.5, .5), (0, .5)):
            pts = [spot(s + p, t + q) for p, q in ((.03, .03), (.47, .03), (.47, .47), (.03, .47))]
            look = hourLook(i); look = dict(fill=mix(PAST, (1.25, .95, .7)[f])) if i < HOUR else look
            poly(d, pts, **look); text(d, *spot(s + .25, t + .25), str(i + 12), (0, 0, 0) if i <= HOUR else GREY, 24); i += 1
        poly(d, [spot(0, 0), spot(1, 0), spot(1, 1), spot(0, 1)], edge=WHITE, w=2)
    outer = [at(k / 6, 182) for k in range(6)]
    for m in range(60):
        x, y = lerp(outer[m // 10], outer[(m // 10 + 1) % 6], m % 10 / 10)
        disc(d, x, y, 4.5 if m == MINUTE else 3 if m % 5 == 0 else 2, fill=WHITE if m == MINUTE else AMBER if m < MINUTE else DIM)
    text(d, CX, 34, CLOCK, px=36); text(d, CX, 472, '29 Ara', GREY); return im
def solids():  # each solid counts a unit by the parts it has
    im, d = new()
    parts = [(DODECA, 60, MINUTE, 'dk 19/60', AMBER), (CUBE, 24, 19, 'saat 19/24', WHITE), (ICOSA, 30, 29, 'g\u00fcn 29/30', GREY),
             (OCTA, 8, 5, 'ay 5/8', BLUE), (TETRA, 12, 12, 'ay 12/12', GREY)]
    parts[4] = (TETRA, 12, 12, 'y\u0131l 12/12', GREY)
    for i, (points, total, value, label, colour) in enumerate(parts):
        x, y = at(i / 5, 132, CX, 262); v = turned(unit(points), (.32, .42, 1)) * 48; e = edges(v)
        e.sort(key=lambda q: math.atan2(*(v[q[0]] + v[q[1]])[:2]) % (2 * math.pi)); lit = round(len(e) * value / total)
        for k, (a, b) in enumerate(e): line(d, (x + v[a][0], y - v[a][1]), (x + v[b][0], y - v[b][1]), colour if k < lit else (60, 60, 60), 2.2 if k < lit else 1)
        text(d, x, y + 60, label, GREY, 16)
    text(d, CX, 262, CLOCK, px=40); return im

SHEETS = {
    '1-gok-ve-cember': [(venus, 'A  Venüs gülü'), (flower, 'B  Yaşam çiçeği')],
    '2-torus': [(torusTop, 'C  Torus, üstten'), (torusSide, 'D  Torus, yandan')],
    '3-doga': [(sunflower, 'E  Ayçiçeği'), (blossom, 'F  Yaban gülü'), (honeycomb, 'G  Petek')],
    '4-platonik': [(dodecahedron, 'H  Dodekahedron'), (net, 'I  Açılmış dodekahedron'), (cube, 'J  Küp'), (solids, 'K  Beş cisim')],
}
label = ImageFont.truetype(os.path.join(ROOT, 'tools/fonts/JetBrainsMono-Regular.ttf'), 22)
for name, items in SHEETS.items():
    sheet = Image.new('RGB', (len(items) * 420 - 10, H + 44), (45, 45, 45))
    for i, (draw, title) in enumerate(items):
        picture = draw().resize((W, H), Image.LANCZOS)
        mask = Image.new('L', (W, H)); ImageDraw.Draw(mask).rounded_rectangle((0, 0, W - 1, H - 1), 110, fill=255)
        sheet.paste(picture, (i * 420, 44), mask); ImageDraw.Draw(sheet).text((i * 420 + W // 2, 22), title, font=label, fill=(230, 230, 230), anchor='mm')
    sheet.save(f'{HERE}/{name}.png')
