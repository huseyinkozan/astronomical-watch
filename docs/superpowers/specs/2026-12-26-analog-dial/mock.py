# Mock-ups of the analog dial options (marks, numerals, rings, hands, colours, zodiac) for the design talk.
#   tools/.venv/bin/python docs/superpowers/specs/2026-12-26-analog-dial/mock.py <bsc5.dat>
# bsc5.dat: the Yale Bright Star Catalogue, 5th ed. (public domain), http://tdc-www.harvard.edu/catalogs/bsc5.dat.gz
import math, os, sys
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.dirname(os.path.abspath(__file__))
D = 'docs/screenshots/tr/'
MONO = 'tools/fonts/JetBrainsMono-Regular.ttf'
ARABIC = '/usr/share/fonts/noto/NotoSansArabic-Regular.ttf'
SYMBOLS = '/usr/share/fonts/noto/NotoSansSymbols-Regular.ttf'
WHITE, LIGHT, DIM, AMBER = (255, 255, 255), (200, 200, 200), (90, 90, 90), (255, 176, 64)
S = 4  # supersampling
CX, CY, R = 205, 251, 140


def base():
    """The corner gauges of a published screenshot on black."""
    src = Image.open(D + 'face-0.png').convert('RGB')
    mask = Image.new('L', src.size, 255)
    ImageDraw.Draw(mask).rounded_rectangle((14, 14, 396, 488), radius=108, fill=0)
    out = Image.new('RGB', src.size, (0, 0, 0))
    out.paste(src, (0, 0), mask)
    return out


class Canvas:
    """Draws at S times the size, then shrinks onto the base."""

    def __init__(self, background=None, dial=None):
        self.img = Image.new('RGBA', (410 * S, 502 * S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.img)
        self.background, self.dialColour = background, dial

    def P(self, x, y):
        return (x * S, y * S)

    def line(self, x0, y0, x1, y1, w, c):
        self.d.line([self.P(x0, y0), self.P(x1, y1)], fill=c, width=max(1, round(w * S)))

    def circle(self, x, y, r, c, fill=True, w=1.5):
        box = [self.P(x - r, y - r), self.P(x + r, y + r)]
        if fill:
            self.d.ellipse(box, fill=c)
        else:
            self.d.ellipse(box, outline=c, width=max(1, round(w * S)))

    def poly(self, pts, c, fill=True, w=1.5):
        q = [self.P(x, y) for x, y in pts]
        if fill:
            self.d.polygon(q, fill=c)
        else:
            self.d.line(q + [q[0]], fill=c, width=max(1, round(w * S)), joint='curve')

    def text(self, x, y, s, size, c, path=MONO):
        self.d.text(self.P(x, y), s, font=ImageFont.truetype(path, size * S), fill=c, anchor='mm')

    def done(self, label):
        out = base()
        if self.background is not None:
            fill(out, self.background, None)
        if self.dialColour is not None:
            ImageDraw.Draw(out).ellipse((CX - R - 8, CY - R - 8, CX + R + 8, CY + R + 8), fill=(0, 0, 0))
            fill(out, self.dialColour, R + 8)
        small = self.img.resize((410, 502), Image.LANCZOS)
        out.paste(small, (0, 0), small)
        ImageDraw.Draw(out).text((205, 494), label, font=ImageFont.truetype(MONO, 13), fill=(120, 120, 120), anchor='ms')
        return out


def fill(img, colour, radius):
    """A background inside the outline, or inside the dial, tiled: every second pixel of every second row."""
    px = img.load()
    outline = Image.new('L', img.size, 0)
    ImageDraw.Draw(outline).rounded_rectangle((14, 14, 396, 488), radius=108, fill=255)
    inside = outline.load()
    for y in range(14, 488):
        for x in range(14, 396):
            if radius is not None and (x - CX) ** 2 + (y - CY) ** 2 > radius * radius:
                continue
            if not inside[x, y] or x % 2 or y % 2:
                continue
            if px[x, y] == (0, 0, 0):
                px[x, y] = colour


def polar(turns, r):
    a = turns * 2 * math.pi
    return CX + r * math.sin(a), CY - r * math.cos(a)


# --- Dial layers ----------------------------------------------------------------------------------

def ring(c, kind, colour=DIM):
    """The outer ring: ticks, dots, railway, a full or a double ring."""
    if kind == 'ticks':
        for i in range(60):
            if i % 5:
                c.line(*polar(i / 60, R * 0.94), *polar(i / 60, R), 1, colour)
    elif kind == 'dots':
        for i in range(60):
            if i % 5:
                c.circle(*polar(i / 60, R * 0.97), 1.3, colour)
    elif kind == 'railway':
        c.circle(CX, CY, R, colour, False, 1)
        c.circle(CX, CY, R * 0.93, colour, False, 1)
        for i in range(60):
            c.line(*polar(i / 60, R * 0.93), *polar(i / 60, R), 1, colour)
    elif kind == 'full':
        c.circle(CX, CY, R, colour, False, 2)
    elif kind == 'double':
        c.circle(CX, CY, R, colour, False, 2)
        c.circle(CX, CY, R * 0.95, colour, False, 1)


NUMERALS = {
    'latin': [str(h) for h in range(1, 13)],
    'arabic': ['١', '٢', '٣', '٤', '٥', '٦', '٧', '٨', '٩', '١٠', '١١', '١٢'],
    'roman': ['I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI', 'XII'],
}
POSITIONS = {'all': range(1, 13), 'quarters': (3, 6, 9, 12), 'twelve': (12,)}


def marks(c, shape, numerals=None, positions='all', colour=LIGHT, numeralColour=WHITE):
    """Hour marks on the outer band; with numerals, round and diamond marks frame them on the inner band."""
    hours = POSITIONS[positions]
    framed = numerals is not None and shape in ('circle', 'diamond')
    for h in range(1, 13):
        t = h / 12
        if h in hours:
            if numerals is not None:
                x, y = polar(t, R * 0.74)
                if shape == 'circle':
                    c.circle(x, y, 20, colour, False, 1.5)
                elif shape == 'diamond':
                    c.poly([(x, y - 25), (x + 25, y), (x, y + 25), (x - 25, y)], colour, False, 1.5)
                n = NUMERALS[numerals][h - 1]
                size = 22 if (numerals == 'roman' and len(n) > 2) or shape in ('circle', 'diamond') else 26
                c.text(x, y + (3 if numerals == 'arabic' else 0), n, size, numeralColour,
                       ARABIC if numerals == 'arabic' else MONO)
            if not framed:
                draw_mark(c, shape, t, colour, numerals is not None)
        elif shape and not framed:
            pass


def draw_mark(c, shape, t, colour, short=False):
    if shape == 'bold':
        c.line(*polar(t, R * 0.84), *polar(t, R), 5, colour)
    elif shape == 'thin':
        c.line(*polar(t, R * (0.88 if short else 0.80)), *polar(t, R), 2, colour)
    elif shape == 'dot':
        c.circle(*polar(t, R * 0.93), 4, colour)
    elif shape == 'circle':
        c.circle(*polar(t, R * 0.92), 6, colour)
    elif shape == 'diamond':
        x, y = polar(t, R * 0.91)
        a = t * 2 * math.pi
        ux, uy = math.sin(a), -math.cos(a)
        vx, vy = -uy, ux
        c.poly([(x + 9 * ux, y + 9 * uy), (x + 4.5 * vx, y + 4.5 * vy), (x - 9 * ux, y - 9 * uy), (x - 4.5 * vx, y - 4.5 * vy)], colour)
    elif shape == 'triangle':
        x, y = polar(t, R * 0.90)
        a = t * 2 * math.pi
        ux, uy = math.sin(a), -math.cos(a)
        vx, vy = -uy, ux
        c.poly([(x - 8 * ux, y - 8 * uy), (x + 9 * ux + 6 * vx, y + 9 * uy + 6 * vy), (x + 9 * ux - 6 * vx, y + 9 * uy - 6 * vy)], colour)


# --- Hands ----------------------------------------------------------------------------------------

def hand(c, turns, length, width, body, tip, colour):
    """A hand as a polygon along its direction: the body, then the tip."""
    a = turns * 2 * math.pi
    ux, uy = math.sin(a), -math.cos(a)
    vx, vy = -uy, ux
    L, w = length * R, width / 2

    def p(along, across):
        return (CX + along * ux + across * vx, CY + along * uy + across * vy)

    end = L
    if tip == 'arrow':
        end = L - 14
    if body == 'baton':
        pts = [p(-10, w), p(end, w), p(end, -w), p(-10, -w)]
    elif body == 'sword':
        # Widening from the centre, then to a point (convex).
        pts = [p(0, 0.5 * w), p(0.72 * end, 1.3 * w), p(end, 0), p(0.72 * end, -1.3 * w), p(0, -0.5 * w)]
    elif body == 'dauphine':
        pts = [p(-8, 0.4 * w), p(0.25 * end, 1.6 * w), p(end, 0), p(0.25 * end, -1.6 * w), p(-8, -0.4 * w)]
    elif body == 'leaf':
        pts = [p(-6, 0)]
        for k in range(1, 20):
            f = k / 20
            pts.append(p(f * end, 1.8 * w * math.sin(math.pi * f) ** 0.8))
        pts.append(p(end, 0))
        for k in range(19, 0, -1):
            f = k / 20
            pts.append(p(f * end, -1.8 * w * math.sin(math.pi * f) ** 0.8))
    elif body == 'pencil':
        pts = [p(-10, w), p(end - 2.2 * w, w), p(end, 0), p(end - 2.2 * w, -w), p(-10, -w)]
    c.poly(pts, colour)
    if tip == 'arrow':
        c.poly([p(end - 2, 3.2 * w), p(L, 0), p(end - 2, -3.2 * w)], colour)
        c.line(*p(end - 4, 0), *p(end + 2, 0), width, colour)


def hands(c, body='baton', tip='plain', hourColour=WHITE, minuteColour=WHITE, second=True):
    h, m, s = 10, 8, 37
    hand(c, (h + m / 60) / 12, 0.55, 8, body, tip, hourColour)
    hand(c, (m + s / 60) / 60, 0.85, 5, body, tip, minuteColour)
    if second:
        a = s / 60 * 2 * math.pi
        c.line(CX - 0.15 * R * math.sin(a), CY + 0.15 * R * math.cos(a), CX + 0.9 * R * math.sin(a), CY - 0.9 * R * math.cos(a), 2, AMBER)
    c.circle(CX, CY, 6, WHITE)
    if second:
        c.circle(CX, CY, 3, AMBER)


# --- Zodiac ---------------------------------------------------------------------------------------

ZODIAC = ['♈', '♉', '♊', '♋', '♌', '♍', '♎', '♏', '♐', '♑', '♒', '♓']
GREEK = {'Alp', 'Bet', 'Gam', 'Del', 'Eps', 'Zet', 'Eta', 'The', 'Iot', 'Kap', 'Lam', 'Mu', 'Nu', 'Xi', 'Omi', 'Pi',
         'Rho', 'Sig', 'Tau', 'Ups', 'Phi', 'Chi', 'Psi', 'Ome'}
# Our own stick figures, by Bayer letter or Flamsteed number.
FIGURES = [
    ('Ari', [('Gam', 'Bet'), ('Bet', 'Alp'), ('Alp', '41')]),
    ('Tau', [('Zet', 'Alp'), ('Alp', 'The'), ('The', 'Gam'), ('Gam', 'Del'), ('Del', 'Eps'), ('Eps', 'Bet')]),
    ('Gem', [('Alp', 'Bet'), ('Alp', 'Eps'), ('Eps', 'Mu'), ('Bet', 'Del'), ('Del', 'Zet'), ('Zet', 'Gam')]),
    ('Cnc', [('Iot', 'Gam'), ('Gam', 'Del'), ('Del', 'Alp'), ('Del', 'Bet')]),
    ('Leo', [('Alp', 'Eta'), ('Eta', 'Gam'), ('Gam', 'Zet'), ('Zet', 'Mu'), ('Mu', 'Eps'), ('Gam', 'Del'), ('Del', 'Bet'),
             ('Bet', 'The'), ('The', 'Alp')]),
    ('Vir', [('Bet', 'Eta'), ('Eta', 'Gam'), ('Gam', 'Del'), ('Del', 'Eps'), ('Gam', 'The'), ('The', 'Alp'), ('Del', 'Zet'),
             ('Zet', 'Alp')]),
    ('Lib', [('Alp', 'Bet'), ('Bet', 'Gam'), ('Gam', 'Alp'), ('Alp', 'Sig')]),
    ('Sco', [('Bet', 'Del'), ('Del', 'Pi'), ('Del', 'Sig'), ('Sig', 'Alp'), ('Alp', 'Tau'), ('Tau', 'Eps'), ('Eps', 'Mu'),
             ('Mu', 'Zet'), ('Zet', 'Eta'), ('Eta', 'The'), ('The', 'Iot'), ('Iot', 'Kap'), ('Kap', 'Lam')]),
    ('Sgr', [('Gam', 'Del'), ('Del', 'Eps'), ('Eps', 'Gam'), ('Del', 'Lam'), ('Lam', 'Phi'), ('Phi', 'Del'), ('Phi', 'Sig'),
             ('Sig', 'Tau'), ('Tau', 'Zet'), ('Zet', 'Phi'), ('Zet', 'Eps')]),
    ('Cap', [('Alp', 'Bet'), ('Bet', 'Psi'), ('Psi', 'Ome'), ('Ome', 'Zet'), ('Zet', 'Del'), ('Del', 'Gam'), ('Gam', 'Iot'),
             ('Iot', 'The'), ('The', 'Bet')]),
    ('Aqr', [('Bet', 'Alp'), ('Alp', 'Gam'), ('Gam', 'Zet'), ('Zet', 'Eta'), ('Alp', 'The'), ('The', 'Lam'), ('Lam', 'Del')]),
    ('Psc', [('Gam', 'The'), ('The', 'Iot'), ('Iot', 'Lam'), ('Lam', 'Kap'), ('Kap', 'Gam'), ('Iot', 'Ome'), ('Ome', 'Del'),
             ('Del', 'Eps'), ('Eps', 'Zet'), ('Zet', 'Alp'), ('Alp', 'Omi'), ('Omi', 'Eta')]),
]


def readStars(path):
    stars = {}
    with open(path, encoding='latin-1') as f:
        for row in f:
            if len(row) < 107 or not row[75:77].strip():
                continue
            cons = row[11:14]
            flam = row[4:7].strip()
            bayer = row[7:10].strip()
            ra = (int(row[75:77]) + int(row[77:79]) / 60 + float(row[79:83]) / 3600) * 15
            dec = int(row[84:86]) + int(row[86:88]) / 60 + int(row[88:90]) / 3600
            dec = -dec if row[83] == '-' else dec
            try:
                mag = float(row[102:107])
            except ValueError:
                continue
            for key in (bayer if bayer in GREEK else None, flam or None):
                if key:
                    k = (cons, key)
                    if k not in stars or stars[k][2] > mag:
                        stars[k] = (ra, dec, mag)
    return stars


def figure(c, stars, cons, lines, x, y, size, colour):
    """A constellation in a box of `size` around (x, y), north up, east left (as seen in the sky)."""
    names = sorted({n for pair in lines for n in pair})
    pts = {n: stars[(cons, n)] for n in names if (cons, n) in stars}
    first = next(iter(pts.values()))[0]
    # Across 0 h of right ascension (Pisces): every star on the side of the first one.
    pts = {n: (p[0] + 360 if p[0] - first < -180 else p[0] - 360 if p[0] - first > 180 else p[0], p[1], p[2])
           for n, p in pts.items()}
    ra0 = sum(p[0] for p in pts.values()) / len(pts)
    dec0 = sum(p[1] for p in pts.values()) / len(pts)
    proj = {n: (-(p[0] - ra0) * math.cos(math.radians(dec0)), -(p[1] - dec0), p[2]) for n, p in pts.items()}
    span = max(max(abs(v[0]) for v in proj.values()), max(abs(v[1]) for v in proj.values()))
    k = size / 2 / span
    for a, b in lines:
        if a in proj and b in proj:
            c.line(x + proj[a][0] * k, y + proj[a][1] * k, x + proj[b][0] * k, y + proj[b][1] * k, 1, (130, 130, 130))
    for n, v in proj.items():
        c.circle(x + v[0] * k, y + v[1] * k, max(1.2, 3.2 - 0.6 * v[2]), colour)


def zodiacDial(stars, order, kind):
    c = Canvas()
    ring(c, 'ticks')
    zodiacMarks(c, stars, order, kind)
    hands(c, 'leaf', 'plain')
    return c


def zodiacMarks(c, stars, order, kind, symbolSize=26, figureSize=44):
    for i in range(12):
        # Aries at 1 o'clock clockwise, or as the horoscope's wheel: Aries at 9 o'clock, counter-clockwise.
        t = (i + 1) / 12 if order == 'clockwise' else (9 - i) / 12
        x, y = polar(t, R * (0.74 if kind == 'figures' else 0.80))
        if kind == 'symbols':
            c.text(x, y + 2, ZODIAC[i], symbolSize, LIGHT, SYMBOLS)
        else:
            cons, lines = FIGURES[i]
            figure(c, stars, cons, lines, x, y, figureSize, LIGHT)


# --- Full arcs: the orbits as the dial ------------------------------------------------------------

def moon(c, x, y, r):
    """A waxing gibbous Moon: the dark disc, the lit half and the terminator's ellipse."""
    c.circle(x, y, r + 1.5, (0, 0, 0))
    c.circle(x, y, r, (48, 48, 56))
    lit = (230, 232, 240)
    c.d.pieslice([c.P(x - r, y - r), c.P(x + r, y + r)], -90, 90, fill=lit)
    c.d.ellipse([c.P(x - r * 0.45, y - r), c.P(x + r * 0.45, y + r)], fill=lit)


def orbits(aligned, moonDeg=230, label=None, dialLayer=None):
    """Full arcs with an analog clock of radius 100 and no marks: today's even dots, or the Moon's orbit with a dot
    at every minute, larger at the hours. The Moon, at `moonDeg`, lies over the dots. `dialLayer` draws marks inside the orbits."""
    global R
    keep, R = R, 100
    c = Canvas()
    sunUp, moonUp = (200, 330), (150, 300)  # degrees clockwise from 3 o'clock: the part above the horizon
    for r, up, colour, dim in ((150, sunUp, AMBER, (110, 80, 30)), (122, moonUp, (184, 196, 220), (70, 75, 90))):
        if aligned and r == 122:
            for i in range(60):
                t = i / 60
                deg = (t * 360 - 90) % 360
                lit = up[0] <= deg <= up[1]
                hour = i % 5 == 0
                c.circle(*polar(t, r), 3.2 if hour else 1.4, colour if lit else dim)
            continue
        n = int(2 * math.pi * r / 5)
        for k in range(n):
            deg = k * 360 / n
            lit = up[0] <= deg <= up[1]
            if not lit and k % 3:
                continue
            a = math.radians(deg)
            c.circle(CX + r * math.cos(a), CY + r * math.sin(a), 1.4, colour if lit else dim)
    a = math.radians(265)
    c.circle(CX + 150 * math.cos(a), CY + 150 * math.sin(a), 9, AMBER)
    a = math.radians(moonDeg)
    moon(c, CX + 122 * math.cos(a), CY + 122 * math.sin(a), 12.5)
    for deg, dot, colour in ((285, 4, (255, 240, 200)), (320, 3, (255, 110, 80)), (212, 5, (230, 200, 160)), (30, 4, (80, 70, 45))):
        a = math.radians(deg)
        c.circle(CX + 136 * math.cos(a), CY + 136 * math.sin(a), dot, colour)
    if dialLayer:
        dialLayer(c)
    hands(c, 'baton', 'plain')
    R = keep
    return c.done(label or ('bugün' if not aligned else 'saat + dakika noktaları'))


# --- Sheets ---------------------------------------------------------------------------------------

def sheet(images, name):
    out = Image.new('RGB', (410 * len(images) + 10 * (len(images) - 1), 502), (40, 40, 40))
    for i, im in enumerate(images):
        out.paste(im, (i * 420, 0))
    out.save(os.path.join(OUT, name))
    print(name)


def dial(label, ringKind=None, shape=None, numerals=None, positions='all', body='baton', tip='plain', **kw):
    c = Canvas(kw.pop('background', None), kw.pop('dial', None))
    if ringKind:
        ring(c, ringKind, kw.pop('ringColour', DIM))
    marks(c, shape, numerals, positions, kw.pop('markColour', LIGHT), kw.pop('numeralColour', WHITE))
    hands(c, body, tip, kw.pop('hourColour', WHITE), kw.pop('minuteColour', WHITE))
    return c.done(label)


def main():
    stars = readStars(sys.argv[1])
    sheet([
        dial('ince + kalın kısa', 'ticks', 'bold'),
        dial('demiryolu + Latin', 'railway', None, 'latin'),
        dial('çift halka + Roma 12-3-6-9', 'double', 'thin', 'roman', 'quarters'),
        dial('nokta + baklava içinde Latin', 'dots', 'diamond', 'latin'),
    ], 'marks-1.png')
    sheet([
        dial('yuvarlak içinde Arap', 'full', 'circle', 'arabic'),
        dial('küçük baklava, rakamsız', 'full', 'diamond'),
        dial('üçgen + nokta halkası', 'dots', 'triangle'),
        dial('yalnız 12 + ince uzun', 'ticks', 'thin', 'latin', 'twelve'),
    ], 'marks-2.png')
    sheet([
        dial('çubuk', 'ticks', 'bold', body='baton'),
        dial('kılıç', 'ticks', 'bold', body='sword'),
        dial('dauphine', 'ticks', 'bold', body='dauphine'),
        dial('yaprak', 'ticks', 'bold', body='leaf'),
        dial('kalem', 'ticks', 'bold', body='pencil'),
        dial('çubuk + ok', 'ticks', 'bold', body='baton', tip='arrow'),
    ], 'hands.png')
    sheet([
        dial('sayfa zemini mavi', 'ticks', 'bold', background=(0, 0, 255)),
        dial('kadran zemini yeşil', 'full', 'dot', 'latin', dial=(0, 200, 100)),
        dial('sayfa mavi, kadran kırmızı', 'full', 'bold', background=(0, 0, 255), dial=(220, 0, 0)),
        dial('renkli: amber işaret, camgöbeği akrep', 'railway', 'bold', markColour=AMBER, ringColour=(120, 90, 40),
             hourColour=(80, 220, 255)),
    ], 'colours.png')
    sheet([
        zodiacDial(stars, 'clockwise', 'symbols').done('burç simgeleri, Koç saat 1'),
        zodiacDial(stars, 'horoscope', 'symbols').done('burç simgeleri, burç çarkı sırası'),
        zodiacDial(stars, 'clockwise', 'figures').done('takımyıldızlar, Koç saat 1'),
        zodiacDial(stars, 'horoscope', 'figures').done('takımyıldızlar, burç çarkı sırası'),
    ], 'zodiac.png')
    sheet([orbits(False), orbits(True), orbits(True, 240)], 'orbits.png')
    # Full arcs with the planets and the marks together.
    def layer(*args):
        def draw(c):
            ring(c, args[0])
            marks(c, *args[1:])
        return draw
    sheet([
        orbits(False, label='kalın işaret + dakika', dialLayer=layer('ticks', 'bold')),
        orbits(False, label='Latin + nokta', dialLayer=layer('dots', 'dot', 'latin')),
        orbits(False, label='baklava içinde 12-3-6-9', dialLayer=layer('ticks', 'diamond', 'latin', 'quarters')),
        orbits(False, label='burç simgeleri', dialLayer=lambda c: zodiacMarks(c, stars, 'clockwise', 'symbols', 24)),
        orbits(False, label='takımyıldızlar', dialLayer=lambda c: zodiacMarks(c, stars, 'clockwise', 'figures', 0, 36)),
    ], 'orbits-marks.png')
    # The dithered background at four times its size, to see the pattern.
    im = dial('', 'ticks', 'bold', background=(0, 0, 255)).crop((40, 100, 140, 200)).resize((400, 400), Image.NEAREST)
    im.save(os.path.join(OUT, 'dither-zoom.png'))
    print('dither-zoom.png')


if __name__ == '__main__':
    main()
