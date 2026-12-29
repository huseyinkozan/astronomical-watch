"""Second round: the flower of life as SVG for Inkscape, rings of time, sunflower hands, merkaba.
tools/.venv/bin/python research/mockups/geometry/mock2.py"""
import subprocess
exec(open(__file__.replace('mock2.py', 'mock.py')).read().split('\nSHEETS = {')[0])
INK = 'xmlns="http://www.w3.org/2000/svg" xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape"'
rgb = lambda c: '#%02x%02x%02x' % tuple(c)

# --- The flower of life. Every petal is a path of its own with a name, in layers.
L = 80
SPOTS = [at(k / 6, L) for k in range(6)]
RING = [lerp(at(k / 6, 2 * L), at((k + 1) / 6, 2 * L), j / 2) for k in range(6) for j in range(2)]
def petalPath(a, b, part=1.0):  # the petal from a to b, up to `part` of its length
    pts = petal(a, b); one, two = pts[:16], pts[16:][::-1]  # both arcs from a to b
    def cut(arc):
        x = part * 15; i = min(14, int(x)); return arc[:i + 1] + [lerp(arc[i], arc[i + 1], x - i)]
    return 'M ' + ' L '.join(f'{x:.2f},{y:.2f}' for x, y in cut(one) + cut(two)[::-1]) + ' Z'
def arcPetal(a, b): return f'M {a[0]:.2f},{a[1]:.2f} A {L},{L} 0 0 1 {b[0]:.2f},{b[1]:.2f} A {L},{L} 0 0 1 {a[0]:.2f},{a[1]:.2f} Z'
def flowerSvg(name, hour=None, minute=0, top=''):
    out = [f'<svg {INK} width="{W}" height="{H}" viewBox="0 0 {W} {H}">']
    def layer(id, label, items): out.append(f'<g id="{id}" inkscape:groupmode="layer" inkscape:label="{label}">'); out.extend(items); out.append('</g>')
    empty = lambda id, a, b, c=(75, 75, 75): f'<path id="{id}" d="{arcPetal(a, b)}" fill="none" stroke="{rgb(c)}" stroke-width="1.5"/>'
    layer('screen', 'Ekran', [f'<rect id="panel" width="{W}" height="{H}" rx="110" fill="#000000"/>'])
    layer('circles', 'Cemberler', [f'<circle id="circle-{i}" cx="{x:.2f}" cy="{y:.2f}" r="{L}" fill="none" stroke="#3a3a3a" stroke-width="1"/>'
                                 for i, (x, y) in enumerate([(CX, CY)] + SPOTS)] + [f'<circle id="border" cx="{CX}" cy="{CY}" r="{2 * L + 9}" fill="none" stroke="#4b4b4b" stroke-width="1.5"/>'])
    every = [(CX, CY)] + SPOTS + RING; known = [{0, i} for i in range(1, 7)] + [{1 + i, 1 + (i + 1) % 6} for i in range(6)] + [{7 + i, 7 + (i + 1) % 12} for i in range(12)]
    between = [(a, b) for a, b in itertools.combinations(range(19), 2) if abs(math.dist(every[a], every[b]) - L) < 1 and {a, b} not in known]
    layer('between', 'Aradaki yapraklar', [empty(f'between-{a}-{b}', every[a], every[b], (50, 50, 50)) for a, b in between])
    layer('outer', 'Dis halka: dakika (12 x 5)', [empty(f'outer-{i * 5:02d}', RING[i], RING[(i + 1) % 12]) for i in range(12)])
    layer('inner', 'Ic halka: saat (6 x 2)', [empty(f'inner-{i * 2 or 12}', SPOTS[i], SPOTS[(i + 1) % 6]) for i in range(6)])
    layer('hand', 'Dikey yapraklar: akrep', [empty(f'hand-{i * 2 or 12}', (CX, CY), SPOTS[i]) for i in range(6)])
    if hour is not None:
        lit = lambda id, a, b, part, c: f'<path id="{id}" d="{petalPath(a, b, part)}" fill="{rgb(c)}"/>'
        items = []; h = hour + minute / 60
        for i in range(12):
            part = min(1, max(0, minute / 5 - i))
            if part: items.append(lit(f'lit-outer-{i * 5:02d}', RING[i], RING[(i + 1) % 12], part, WHITE if part < 1 else (165, 165, 165)))
        for i in range(6):
            part = min(1, max(0, h / 2 - i))
            if part: items.append(lit(f'lit-inner-{i * 2 or 12}', SPOTS[i], SPOTS[(i + 1) % 6], part, AMBER if part < 1 or hour == 12 else mix(AMBER, .6)))
        # The hand: one petal at an even hour, the two beside it at an odd one.
        for i in ({0, 1, 2, 3, 4, 5} if hour == 12 else {hour // 2 % 6, (hour + 1) // 2 % 6}): items.append(lit(f'lit-hand-{i * 2 or 12}', (CX, CY), SPOTS[i], 1, AMBER))
        layer('lit', 'Yanan yapraklar (ornek)', items)
    if top: layer('text', 'Yazi', [f'<text id="time" x="{CX}" y="62" font-family="JetBrains Mono" font-size="48" fill="#ffffff" text-anchor="middle">{top}</text>'])
    out.append('</svg>'); open(f'{HERE}/{name}.svg', 'w').write('\n'.join(out))
    return f'{HERE}/{name}.svg'
def fromSvg(path, top):
    png = path[:-4] + '.tmp.png'; clean = path[:-4] + '.tmp.svg'
    open(clean, 'w').write(''.join(l for l in open(path) if '<text' not in l))  # the text by PIL, with the watch's font
    subprocess.run(['rsvg-convert', '-w', str(W * K), clean, '-o', png], check=True)
    im = Image.new('RGB', (W * K, H * K)); p = Image.open(png); im.paste(p, (0, 0), p); os.remove(png); os.remove(clean)
    text(ImageDraw.Draw(im), CX, 45, top, px=48); return im
def flowerAt(hour, minute, top, name=None):
    file = flowerSvg(name or 'tmp', hour, minute, top); im = fromSvg(file, top)
    if not name: os.remove(file)
    return im

# --- Rings of time: one turn of a ring is one part of the ring next to it.
def rings(inwards):
    im, d = new(); s, m, h, day, month = 24, 19, 19, 29, 12
    units = [(12, month - 1, (day - 1) / 31, month, BLUE), (31, day - 1, h / 24, day, WHITE), (24, h, m / 60, h, AMBER), (60, m, s / 60, m, WHITE), (60, s, 0, s, WHITE)]
    radii = [180, 150, 120, 90, 60]
    for (count, now, part, number, colour), r in zip(units, radii if inwards else radii[::-1]):
        for i in range(count):
            gap = min(.12, 1.2 / (2 * math.pi * r / count))
            for w, light in ((11, .28), (7, .42), (3, .58)):  # a tube, lit along its middle
                end = i + 1 - gap if i < now else i + part if i == now else None
                if end is None or end <= i + gap: continue
                box = P([(CX - r - w, CY - r - w), (CX + r + w, CY + r + w)])
                d.arc(box, (i + gap) / count * 360 - 90, end / count * 360 - 90, fill=mix(AMBER if i == now else WHITE, light * (1.6 if i == now else 1)), width=round(2 * w * K))
            line(d, at(i / count, r - 11), at(i / count, r + 11), (0, 0, 0) if i <= now else (70, 70, 70), 1)
        disc(d, CX, CY, r + 12, edge=(80, 80, 80), w=1); disc(d, CX, CY, r - 12, edge=(80, 80, 80), w=1)
        x, y = at((now + part) / count, r); disc(d, x, y, 13, fill=colour, edge=(0, 0, 0), w=2); text(d, x, y, str(number), (0, 0, 0), 17)
    disc(d, CX, CY, 14, fill=AMBER)
    for k in range(12): line(d, at(k / 12, 18), at(k / 12, 24), AMBER, 2)
    text(d, CX, 30, CLOCK, px=36); text(d, CX, 477, '29 Ara', GREY); return im

# --- The sunflower's seeds draw the hands.
def seeds(hour, minute, step=6.0, hollow=True, idle=False):
    im, d = new(); size = step * .62; n = 0
    hands = [(minute / 60, 172, step * 1.05, WHITE), ((hour + minute / 60) / 12, 112, step * 1.5, AMBER)]
    while step * math.sqrt(n + .5) < 186:
        x, y = at(n * 137.50776 / 360, step * math.sqrt(n + .5)); n += 1; lit = None
        for turn, length, half, colour in hands:
            ux, uy = math.sin(turn * 2 * math.pi), -math.cos(turn * 2 * math.pi); along = (x - CX) * ux + (y - CY) * uy; off = abs((x - CX) * uy - (y - CY) * ux)
            if -12 <= along <= length and off <= half: lit = colour
        if lit: disc(d, x, y, size, fill=lit)
        elif idle: disc(d, x, y, .9, fill=(110, 110, 110))
        elif hollow: disc(d, x, y, size * .8, edge=mix((205, 150, 80), .3 + .25 * n * step * step / 34596), w=1)
    print('seeds', n); return im

# --- Metatron's cube and the merkaba.
METATRON = [(CX, CY)] + [at(k / 6, 72 * j) for j in (1, 2) for k in range(6)]
def scaffold(d, line_, ring):
    for a, b in itertools.combinations(METATRON, 2): line(d, a, b, line_, 1)
    for p in METATRON: disc(d, *p, 36, edge=ring, w=1)
def metatron():
    im, d = new(); scaffold(d, (48, 48, 48), (85, 85, 85)); outer = METATRON[7:]
    for tri, c in ((outer[0::2], AMBER), (outer[1::2], WHITE)): poly(d, tri, edge=c, w=3)
    poly(d, outer, edge=BLUE, w=2.5); text(d, CX, 40, 'Metatron', GREY); return im
def merkaba(hour, minute):  # two tetrahedra seen from a tip: one turns in an hour, one in twelve
    im, d = new(); scaffold(d, (26, 26, 26), (48, 48, 48))
    for turn, R, c in ((minute / 60, 172, WHITE), ((hour + minute / 60) / 12, 172, AMBER)):
        tips = [at(turn + k / 3, R) for k in range(3)]
        poly(d, tips, edge=mix(c, .75), w=2.5)
        for k, t in enumerate(tips): line(d, (CX, CY), t, c if k == 0 else mix(c, .35), 5 if k == 0 else 1.5)
        disc(d, *tips[0], 10, fill=c)
    disc(d, CX, CY, 5, fill=WHITE); text(d, CX, 30, f'{hour}:{minute:02d}', px=36); return im

# yasam-cicegi-bos.svg and -taslak.svg are the owner's to edit: made once, never again.
if not os.path.exists(f'{HERE}/yasam-cicegi-bos.svg'): flowerSvg('yasam-cicegi-bos')
SHEETS = {
    '5-yasam-cicegi': [(lambda: flowerAt(7, 19, '19:19'), '19:19'), (lambda: flowerAt(10, 45, '10:45'), '10:45'), (lambda: flowerAt(12, 60, '12:00'), '12:00, tamamı yanar')],
    '6-zaman-halkalari': [(lambda: rings(True), 'Dışta yıl, içte saniye'), (lambda: rings(False), 'Dışta saniye, içte yıl')],
    '7-aycicegi-kollari': [(lambda: seeds(7, 19), 'Sık tohum, 19:19'), (lambda: seeds(10, 10, 8.0), 'Seyrek tohum, 10:10'), (lambda: seeds(7, 19, idle=True), 'Hep açık ekran')],
    '8-merkaba': [(metatron, 'Metatron küpü'), (lambda: merkaba(19, 19), 'Merkaba, 19:19'), (lambda: merkaba(18, 0), 'Merkaba, 18:00')],
}
exec(open(__file__.replace('mock2.py', 'mock.py')).read().split("\nlabel = ")[1].join(['label = ', '']))
# Which solids fit Metatron's 13 points seen along a three-fold axis: the radii must be 0, 1 and 2.
for name, solid, axis in (('tetra', TETRA, (1, 1, 1)), ('cube', CUBE, (1, 1, 1)), ('octa', OCTA, (1, 1, 1)), ('icosa', ICOSA, (1, 1, 1)), ('dodeca', DODECA, (1, 1, 1))):
    v = turned(unit(solid), axis); r = sorted(set(np.round(np.hypot(v[:, 0], v[:, 1]), 3))); print(name, r)
