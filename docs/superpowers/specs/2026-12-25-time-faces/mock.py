"""Mock-ups of the new time faces, 410 x 502; run with tools/.venv/bin/python."""
import math, os
from PIL import Image, ImageDraw, ImageFont
K = 3; W, H = 410, 502; CX, CY = 205, 255
OUT = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(OUT, '../../../..')
WHITE, GREY, DIM, AMBER, BLUE = (255,255,255), (150,150,150), (75,75,75), (255,176,64), (120,170,255)
def font(px): return ImageFont.truetype(os.path.join(ROOT, 'tools/fonts/JetBrainsMono-Regular.ttf'), px * K)
def new():
    im = Image.new('RGB', (W * K, H * K)); return im, ImageDraw.Draw(im)
def mix(c, a): return tuple(int(v * a) for v in c)
def P(pts): return [(x * K, y * K) for x, y in pts]
def line(d, a, b, c, w=1): d.line(P([a, b]), fill=c, width=round(w * K))
def poly(d, pts, fill=None, edge=None, w=1.5):
    if fill: d.polygon(P(pts), fill=fill)
    if edge: d.line(P(list(pts) + [pts[0], pts[1]]), fill=edge, width=round(w * K), joint='curve')
def disc(d, x, y, r, fill=None, edge=None, w=1.5):
    d.ellipse(P([(x - r, y - r), (x + r, y + r)]), fill=fill, outline=edge, width=round(w * K))
def text(d, x, y, s, c=WHITE, px=26): d.text((x * K, y * K), s, font=font(px), fill=c, anchor='mm')
def at(turn, r, cx=CX, cy=CY):  # clockwise from the top
    a = turn * 2 * math.pi; return cx + r * math.sin(a), cy - r * math.cos(a)
def lerp(a, b, t): return a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
def save(im, name): im = im.resize((W, H), Image.LANCZOS); im.save(f'{OUT}/{name}.png'); return im
def inward(pts, px):
    x, y = sum(p[0] for p in pts) / 3, sum(p[1] for p in pts) / 3
    r = math.hypot(pts[0][0] - x, pts[0][1] - y); return [lerp(p, (x, y), px / r) for p in pts]

def starCells(R):
    r = R / math.sqrt(3); cells = []
    for tip in range(6):
        a = at(tip / 6, R); b = at(tip / 6 - 1 / 12, r); c = at(tip / 6 + 1 / 12, r)
        ab, ac, bc = lerp(a, b, .5), lerp(a, c, .5), lerp(b, c, .5)
        cells += [(a, ab, ac), (ab, b, bc), (ab, bc, ac), (ac, bc, c)]
    middle = lambda t: (sum(p[0] for p in t) / 3 - CX, sum(p[1] for p in t) / 3)
    row = lambda t: round(max(p[1] for p in t))
    # From the bottom row up; in a row the outer ones first, right then left: noon fills the lower half.
    cells.sort(key=lambda t: (-row(t), -round(abs(middle(t)[0])), -middle(t)[0]))
    return cells
def clip(pts, y):  # the part of a convex polygon below the level y
    out = []
    for i, p in enumerate(pts):
        q = pts[(i + 1) % len(pts)]
        if p[1] >= y: out.append(p)
        if (p[1] >= y) != (q[1] >= y): out.append(lerp(p, q, (y - p[1]) / (q[1] - p[1])))
    return out
def area(p): return abs(sum(p[i][0] * p[i - 1][1] - p[i - 1][0] * p[i][1] for i in range(len(p)))) / 2
def level(pts, f):  # the height at which the fraction f of the area is filled
    lo, hi = min(p[1] for p in pts), max(p[1] for p in pts); full = area(pts)
    for _ in range(40):
        y = (lo + hi) / 2; c = clip(pts, y)
        if len(c) > 2 and area(c) > f * full: lo = y
        else: hi = y
    return (lo + hi) / 2
def star(d, h, m, sand):
    for i, t in enumerate(starCells(192)):
        t = inward(t, 6)
        if i < h: poly(d, t, fill=GREY)
        elif i > h: poly(d, t, edge=DIM)
        else:
            if sand:
                c = clip(t, level(t, m / 60))
                if len(c) > 2: poly(d, c, fill=AMBER)
            poly(d, t, edge=AMBER, w=2.5); current = t
    return current

def hourglass(h=19, m=19, name='hourglass'):  # the glass alone, the hours as twelve circles
    im, d = new(); hh, hw = 92, 60; f = m / 60; passed = h % 12 or 12
    glass = lambda y: 4 + (hw - 4) * abs(y - CY) / hh
    ty = CY - hh * math.sqrt(1 - f); by = CY + hh * math.sqrt(1 - f)
    poly(d, [(CX - glass(ty), ty), (CX + glass(ty), ty), (CX, CY)], fill=AMBER)
    poly(d, [(CX - glass(by), by), (CX + glass(by), by), (CX + hw, CY + hh), (CX - hw, CY + hh)], fill=AMBER)
    line(d, (CX, CY), (CX, by), AMBER, 2.5)
    for s in (-1, 1):
        d.line(P([(CX + s * hw, CY - hh), (CX + s * 4, CY), (CX + s * hw, CY + hh)]), fill=WHITE, width=round(3 * K), joint='curve')
        line(d, (CX - hw - 10, CY + s * hh), (CX + hw + 10, CY + s * hh), WHITE, 6)
    for i in range(1, 13):
        x, y = at(i / 12, 168)
        if i <= passed: disc(d, x, y, 13, fill=WHITE if i == passed else GREY)
        else: disc(d, x, y, 13, edge=GREY, w=2)
    text(d, CX, 30, f'{h:02d}:{m:02d}'); text(d, CX, 480, '21 Haz', GREY); return save(im, name)

def sandstar(h=19, m=19, name='sandstar'):  # no glass: the hexagon holds the hour's sand
    im, d = new(); t = star(d, h, m, True); f = m / 60
    hexagon = [at(i / 6 + 1 / 12, 96) for i in range(6)]
    c = clip(hexagon, level(hexagon, 1 - f))
    if len(c) > 2: poly(d, c, fill=AMBER)
    poly(d, hexagon, edge=WHITE, w=2)
    x, y = sum(p[0] for p in t) / 3, sum(p[1] for p in t) / 3  # grains on their way to the hour
    q = math.hypot(x - CX, y - CY)
    for r in range(100, int(q) - 4, 7): disc(d, *lerp((CX, CY), (x, y), r / q), 1.8, fill=AMBER)
    text(d, CX, 30, f'{h:02d}:{m:02d}'); text(d, CX, 480, '21 Haz', GREY); return save(im, name)

def comet(d, turn, r, size, tail):
    for k in range(40, -1, -1):
        q = 1 - k / 40; disc(d, *at(turn - tail * k / 40, r), size * (.25 + .75 * q), fill=mix(WHITE, q * q))
def balls(d, s, r=30, size=4):  # a ball each 5 s: it goes round against the clock and settles beside the last
    n, part = divmod(s / 5, 1); n = int(n)
    for i in range(12): disc(d, *at((i + .5) / 12, r), size if i < n else 1.2, fill=WHITE if i < n else DIM)
    goal = (n + .5) / 12; disc(d, *at(1 - part * (1 - goal), r), size, fill=WHITE)

def spiral(h=19, m=19, s=24, day=21, name='spiral'):
    im, d = new(); now = h + m / 60
    rad = lambda t: 126 + 44 * (t - now) / 12  # one turn is 12 hours: the angles of a common clock
    for i in range(h - 13, h + 16):
        far = i + .5 - now; alpha = max(0, min(1, 1 - (abs(far) - 7) / (6 if far < 0 else 8.5)))
        if alpha <= .05: continue
        pts = [at((i + .05 + .9 * k / 8) / 12, rad(i + .05 + .9 * k / 8) + 10) for k in range(9)]
        pts += [at((i + .05 + .9 * k / 8) / 12, rad(i + .05 + .9 * k / 8) - 10) for k in range(8, -1, -1)]
        if i < h: poly(d, pts, fill=mix(GREY, alpha))
        else: poly(d, pts, edge=mix(AMBER if i == h else GREY, alpha), w=2.5 if i == h else 1.5)
        if i == h:
            e = .9 * m / 60; n = [i + .05 + e * k / 8 for k in range(9)]
            poly(d, [at(t / 12, rad(t) + 10) for t in n] + [at(t / 12, rad(t) - 10) for t in n[::-1]], fill=AMBER)
    if s is not None: comet(d, s / 60, 64, 4.5, .3)
    # Midnight: the upright line that parts two days, on the turn where it lies.
    mid = 24 if 24 - now < now else 0; left = day if mid else day - 1
    line(d, (CX, CY - rad(mid) + 16), (CX, 52), WHITE, 3)
    text(d, CX - 48, 62, f'{left}', WHITE if mid else GREY); text(d, CX + 48, 62, f'{left + 1}', GREY if mid else WHITE)
    text(d, CX, CY, f'{h:02d}:{m:02d}', WHITE, 34); text(d, CX, 30, 'Haziran', GREY, 18); return save(im, name)

def tower(h=19, m=19, s=24, way='balls', name='tower-balls'):
    im, d = new(); q = h % 12; r0 = 42
    def wedge(i, a, b, ro, ri):
        n = [i + a + (b - a) * k / 10 for k in range(11)]
        return [at(t / 12, ro) for t in n] + [at(t / 12, ri) for t in n[::-1]]
    for i in range(12):  # each step a little higher, so nearer to the eye: larger and lighter
        ro = 104 + 2.6 * i; up = .45 + .55 * i / 11
        if i < q: poly(d, wedge(i, .02, .98, ro, r0), fill=mix((165, 165, 165), up))
        elif i == q: poly(d, wedge(i, .02, .98, ro, r0), fill=AMBER)
        poly(d, wedge(i, .02, .98, ro, r0), edge=mix(GREY, up), w=1.5)
        if i <= q: line(d, at((i + .06) / 12, r0), at((i + .06) / 12, ro), (0, 0, 0), 2.5)  # the riser's shadow
    line(d, at(0, r0), at(0, 134), WHITE, 3.5)  # from the last step to the next floor
    disc(d, CX, CY, r0, edge=GREY, w=1.5)
    if way == 'comet': comet(d, s / 60, 146, 4.5, .2)
    elif way == 'balls': balls(d, s)
    for i in range(60):  # a torch each minute on the tower's wall
        big = i % 5 == 0; n = 11 if big else 7; w = 5 if big else 3.2; t = i / 60; lit = i < m or i == 0
        x, y = at(t, 164); ux, uy = at(t, 1, 0, 0)
        pts = [(x + ux * n * a - uy * w * b, y + uy * n * a + ux * w * b) for a, b in ((-.5, 0), (-.25, .8), (.15, .9), (.5, .45), (1, 0), (.5, -.45), (.15, -.9), (-.25, -.8))]
        if lit: poly(d, pts, fill=AMBER)
        else: disc(d, x, y, 2.6 if big else 1.6, fill=GREY if big else DIM)
    text(d, CX, 30, f'{h:02d}:{m:02d}'); text(d, CX, 480, '21 Haz', GREY)
    return save(im, name)

X0, X1 = 25, 385
def cell(d, x, w, y, hh, state, alpha=1):
    box = [(x + 1, y), (x + w - 1, y), (x + w - 1, y + hh), (x + 1, y + hh)]
    if state < 0: poly(d, box, fill=mix(GREY, alpha))
    elif state == 0: poly(d, box, fill=AMBER)
    else: poly(d, box, edge=mix(GREY, alpha * .7), w=1.2)
def endless(d, y, hh, w, reach):  # now in the middle, fading to both sides
    for k in range(-reach, reach + 1): cell(d, CX - w / 2 + k * w, w, y, hh, k, 1 - abs(k) / (reach + 1))
    return CX - w / 2, CX + w / 2
def parts(d, y, hh, count, index, every, tail=6):
    w = (X1 - X0) / count
    for i in range(count): cell(d, X0 + i * w, w, y, hh + (tail if i % every == 0 else 0), i - index)
    return X0 + index * w, X0 + (index + 1) * w
def opening(d, edges, y0, y1):
    line(d, (edges[0], y0), (X0, y1), AMBER, 1.5); line(d, (edges[1], y0), (X1, y1), AMBER, 1.5)
def number(d, edges, y, s, px):  # right above its cell, over the opening lines
    x = min(max(sum(edges) / 2, X0 + 20), X1 - 20); f = font(px); w = f.getlength(s) / K / 2 + 3
    d.rectangle(P([(x - w, y - px * .45), (x + w, y + px * .42)]), fill=(0, 0, 0)); text(d, x, y, s, WHITE, px)

def division(h=19, m=19, s=24):
    im, d = new(); hh = 46
    e = endless(d, 112, hh, 24, 7); number(d, e, 88, f'{h:02d}', 38)
    for k in (-4, 4): text(d, CX + k * 24, 97, f'{(h + k) % 24}', GREY, 18)
    opening(d, e, 112 + hh + 3, 237); e = parts(d, 240, hh, 60, m, 5); number(d, e, 216, f'{m:02d}', 38)
    opening(d, e, 240 + hh + 3, 365); e = parts(d, 368, hh, 60, s, 5); number(d, e, 344, f'{s:02d}', 38)
    text(d, CX, 30, '21 Haz', GREY); return save(im, 'division')

def calendar(h=19, m=19, s=24):
    im, d = new(); hh = 24; step = 74; y = 56
    e = endless(d, y, hh, 40, 4); number(d, e, y - 17, '2026', 26)
    for count, index, label, every in ((12, 5, 'Haz', 3), (30, 20, '21', 7), (24, h, f'{h:02d}', 6), (60, m, f'{m:02d}', 5), (60, s, f'{s:02d}', 5)):
        opening(d, e, y + hh + 2, y + step - 3); y += step
        e = parts(d, y, hh, count, index, every, 5); number(d, e, y - 17, label, 26)
    return save(im, 'calendar')

def seal(h=19, m=19):
    im, d = new(); R = 172; r = R / math.sqrt(3)
    v = [at(i / 12, R if i % 2 == 0 else r) for i in range(12)]  # the star's 12 corners stand at the 12 hours
    for i in range(6):
        for step in (2, ): line(d, v[2 * i], v[(2 * i + 4) % 12], (45,45,45), 1.5)
    for i in range(60):
        k, t = divmod(i, 5)
        if t: disc(d, *lerp(v[k], v[(k + 1) % 12], t / 5), 4 if i <= m else 2.2, fill=AMBER if i <= m else GREY)
    for i in range(12):
        q = h % 12
        if i == q: disc(d, *v[i], 14, fill=WHITE)
        else: disc(d, *v[i], 8, fill=(0,0,0)); disc(d, *v[i], 8, edge=AMBER if i * 5 <= m else GREY, w=2)
    text(d, CX, CY - 12, f'{h:02d}:{m:02d}', WHITE, 40); text(d, CX, CY + 24, '21 Haz', GREY); return save(im, 'seal')

def day24():
    im, d = new(); now, rise, sett = 19 + 19 / 60, 5 + 32 / 60, 20 + 39 / 60
    turn = lambda t: (t - 12) / 24
    arc = lambda r, a, b, c, w: d.line(P([at(turn(a + (b - a) * k / 90), r) for k in range(91)]), fill=c, width=round(w * K))
    arc(118, rise, sett, AMBER, 12); arc(118, sett, rise + 24, (50,70,120), 12)
    for i in range(24):
        line(d, at(i / 24, 132), at(i / 24, 140 if i % 6 else 144), GREY, 2)
        if i % 2 == 0: text(d, *at(turn(i), 95), str(i), GREY, 18)
    for i in range(24):  # the ezani ring: 12 at sunset
        n = i % 12 or 12; text(d, *at(turn(sett + i), 164), str(n), AMBER if n == 12 else WHITE, 18)
    line(d, at(turn(now) + .5, 14), at(turn(now), 140), WHITE, 5); disc(d, CX, CY, 7, fill=WHITE)
    text(d, CX, 30, '19:19'); text(d, CX, 480, 'Ezani 10:40', AMBER); return save(im, 'day24')

def sundial():
    im, d = new(); fx, fy = CX, 350; lat = math.radians(41)
    def p(hour, r):
        q = math.radians((hour - 12) * 15); a = math.atan2(math.sin(lat) * math.sin(q), math.cos(q))
        return fx + r * math.sin(a), fy - r * math.cos(a)
    for i in range(5, 20):
        line(d, p(i, 28), p(i, 172), GREY if i % 3 == 0 else DIM, 2 if i % 3 == 0 else 1.2)
        if 6 <= i <= 18: text(d, *p(i, 188), str(i), WHITE if i % 3 == 0 else GREY, 18)
    now = 9 + 4 / 60; a, b = p(now - .14, 160), p(now + .14, 160)
    poly(d, [(fx - 5, fy), a, b, (fx + 5, fy)], fill=AMBER); disc(d, fx, fy, 7, fill=AMBER)
    text(d, CX, 30, '10:10'); text(d, CX, 60, '21 Haz', GREY); text(d, CX, 480, 'Güneş 09:04', AMBER); return save(im, 'sundial')

def nocturnal():
    im, d = new(); lst = 16.62; now = 23 + 40 / 60; ha0 = lst - 165.7 / 15
    star = lambda ra, dec: at(-(lst - ra / 15) / 24, (90 - dec) * 3.4)
    for i in range(24):
        q = -(ha0 + i - now) / 24
        line(d, at(q, 160), at(q, 166), GREY, 2)
        if i % 2 == 0: text(d, *at(q, 180), str(i), GREY, 18)
    dip = [star(*s) for s in ((165.93,61.75),(165.46,56.38),(178.46,53.69),(183.86,57.03),(193.51,55.96),(200.98,54.93),(206.89,49.31))]
    cas = [star(*s) for s in ((2.29,59.15),(10.13,56.54),(14.18,60.72),(21.45,60.24),(28.6,63.67))]
    q = -ha0 / 24; line(d, (CX, CY), at(q, 158), AMBER, 2)
    for a, b in ((0,1),(1,2),(2,3),(3,0),(3,4),(4,5),(5,6)): line(d, dip[a], dip[b], BLUE, 1.5)
    for a in range(4): line(d, cas[a], cas[a + 1], DIM, 1.5)
    for s in dip: disc(d, *s, 5, fill=WHITE)
    for s in cas: disc(d, *s, 3.5, fill=GREY)
    disc(d, CX, CY, 5, fill=AMBER); text(d, CX, 30, '23:40'); text(d, CX, 480, '21 Haz', GREY); return save(im, 'nocturnal')

def sheet(name, ims):
    o = Image.new('RGB', (len(ims) * 420 - 10, H), (60,60,60))
    for i, im in enumerate(ims): o.paste(im, (i * 420, 0))
    o.save(f'{OUT}/{name}.png')
def film(name, draw):  # 15 seconds, 5 pictures a second
    frames = [draw(20 + k / 5) for k in range(75)]
    frames[0].save(f'{OUT}/{name}.gif', save_all=True, append_images=frames[1:], duration=200, loop=0)
import sys
jobs = {
    'spiral': lambda: film('spiral', lambda s: spiral(s=s)),
    'balls': lambda: film('tower-balls', lambda s: tower(s=s)),
    'comet': lambda: film('tower-comet', lambda s: tower(s=s, way='comet', name='tower-comet')),
    'sheets': lambda: (sheet('hourglass', [hourglass(), hourglass(8, 45, 'hourglass-morning'), sandstar(), sandstar(8, 45, 'sandstar-morning')]),
                       sheet('turning', [spiral(), tower(way='comet', name='tower')]),
                       sheet('division', [division(), calendar()]), sheet('sky', [sundial(), nocturnal(), day24()])),
}
for name in sys.argv[1:] or list(jobs): jobs[name]()
