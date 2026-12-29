"""Fourth round: what fills a lit petal. tools/.venv/bin/python research/mockups/geometry/mock4.py"""
import os
FOLDER = os.path.dirname(os.path.abspath(__file__))
exec(open(f'{FOLDER}/mock3.py').read().split('\nSHEETS = {')[0].replace("os.path.abspath(__file__)", f"'{FOLDER}/x'"))
def leaf4(d, a, b, part, colour, way, count=5):
    """A petal from a to b, 80 px long and 21 wide, in the pattern `way`."""
    a, b = np.array(a, float), np.array(b, float); u = (b - a) / L; v = np.array([-u[1], u[0]])
    half = lambda s: math.sqrt(L * L - (s - L / 2) ** 2) - L * math.sqrt(3) / 2
    spot = lambda s, t: tuple(a + u * s + v * t); end = L * min(1, part)
    rim = [s for s in np.linspace(0, end, 24)]
    for sign in (1, -1): path(d, [spot(s, sign * max(0, half(s))) for s in rim], colour, 1.8)
    if way == 'outline': return
    line(d, spot(4, 0), spot(max(4, end - (4 if part >= 1 else 0)), 0), colour, 1.5)
    for k in range(count):
        s0 = 9 + k * (L - 24) / (count - 1)
        for sign in (1, -1):
            s, t = s0, 0  # a vein leaves the middle at 40 degrees towards the tip
            while t < half(s) - 1.5 and s < end: s += .5 * math.cos(math.radians(40)); t += .5 * math.sin(math.radians(40))
            if s0 < end: line(d, spot(s0, 0), spot(s, sign * t), colour, 1.2)
def flower4(hour, minute, way, count=5):
    im, d = new(); O = (CX, CY); spots = [O] + SPOTS + RING; full = minute == 0
    minutes = 60 if full else minute; hours = 12 if hour % 12 == 0 and full else hour % 12 + minute / 60
    disc(d, CX, CY, 2 * L + 9, edge=DIM, w=1.5); lit = []
    def draw(a, b, part, colour):
        poly(d, petal(a, b), edge=(62, 62, 62), w=1)
        if part > 0: lit.append((a, b, min(1, part), colour))
    for i in range(1, 7):
        for j in range(12):
            if abs(math.dist(spots[i], RING[j]) - L) < 1: draw(spots[i], RING[j], 1 if minutes >= j * 5 else 0, WHITE)
    for j in range(12): draw(RING[j], RING[(j + 1) % 12], minutes / 5 - j, WHITE)
    for i in range(6): draw(O, SPOTS[i], 1 if hours >= i * 2 else 0, AMBER)
    for i in range(6): draw(SPOTS[i], SPOTS[(i + 1) % 6], hours / 2 - i, AMBER)
    if way == 'veins':
        for a, b, part, c in lit: leaf4(d, a, b, part, c, way, count)
        im = im.resize((W, H), Image.LANCZOS)
    else:
        im = im.resize((W, H), Image.LANCZOS); layer, e = new()
        for a, b, part, c in lit: poly(e, [tuple(map(float, p.split(','))) for p in petalPath(a, b, part)[2:-2].split(' L ')], fill=c)
        p, q = np.array(im), np.array(layer.resize((W, H), Image.LANCZOS)); ys, xs = np.mgrid[0:H, 0:W]
        on = (q.max(2) > 128) & (xs % 2 == 0) & (ys % 2 == 0); p[on] = q[on]; im = Image.fromarray(p); d = None
        im = im.resize((W * K, H * K), Image.NEAREST); d = ImageDraw.Draw(im)
        for a, b, part, c in lit: leaf4(d, a, b, part, c, 'outline')
        im = im.resize((W, H), Image.LANCZOS)
    a = np.array(im).astype(float) / 255; print(way, count, f'{hour}:{minute:02d}', 'light %.1f %% of the panel' % ((a ** 2.2).mean() * 100))
    im = im.resize((W * K, H * K), Image.NEAREST); text(ImageDraw.Draw(im), CX, 45, f'{hour}:{minute:02d}'); return im
def solid(h, m):
    im = flower3(h, m); a = np.array(im.resize((W, H), Image.LANCZOS)) / 255; print('solid', h, m, 'light %.1f %%' % ((a ** 2.2).mean() * 100)); return im
solid(19, 19); solid(12, 0)
SHEETS = {'12-yaprak-dolgusu': [(lambda: flower4(19, 19, 'veins'), 'Damar, 19:19'), (lambda: flower4(12, 0, 'veins'), 'Damar, 12:00'), (lambda: flower4(19, 19, 'tiles'), 'Seyrek nokta, 19:19'), (lambda: flower4(12, 0, 'tiles'), 'Seyrek nokta, 12:00')]}
exec('label = ' + open(f'{FOLDER}/mock.py').read().split('\nlabel = ')[1])
