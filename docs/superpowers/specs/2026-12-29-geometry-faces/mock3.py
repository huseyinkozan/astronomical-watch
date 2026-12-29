"""Third round, after the owner's drawing (yasam-cicegi-hk.svg): tools/.venv/bin/python research/mockups/geometry/mock3.py"""
import os
FOLDER = os.path.dirname(os.path.abspath(__file__))
exec(open(f'{FOLDER}/mock2.py').read().split('\n# yasam-cicegi-bos')[0].replace("__file__.replace('mock2.py', 'mock.py')", f"'{FOLDER}/mock.py'"))

def flower3(hour, minute):
    """The petals towards a corner light up as the hour or the minute reaches it; a full round lights all."""
    im, d = new(); O = (CX, CY); spots = [O] + SPOTS + RING; full = minute == 0
    minutes = 60 if full else minute; hours = 12 if hour % 12 == 0 and full else hour % 12 + minute / 60
    disc(d, CX, CY, 2 * L + 9, edge=DIM, w=1.5)
    def cut(a, b, part): return [tuple(map(float, p.split(','))) for p in petalPath(a, b, part)[2:-2].split(' L ')]
    def draw(a, b, part, colour):
        if part > 0: poly(d, cut(a, b, min(1, part)), fill=colour)
        poly(d, petal(a, b), edge=(75, 75, 75), w=1.2)
    for i in range(1, 7):
        for j in range(12):
            if abs(math.dist(spots[i], RING[j]) - L) < 1: draw(spots[i], RING[j], 1 if minutes >= j * 5 else 0, WHITE)
    for j in range(12): draw(RING[j], RING[(j + 1) % 12], minutes / 5 - j, WHITE)
    for i in range(6): draw(O, SPOTS[i], 1 if hours >= i * 2 else 0, AMBER)
    for i in range(6): draw(SPOTS[i], SPOTS[(i + 1) % 6], hours / 2 - i, AMBER)
    text(d, CX, 45, f'{hour}:{minute:02d}', px=48); text(d, CX, 465, '29 Ara', GREY); return im

def rings3(inwards, fill, idle=False):
    im, d = new(); s, m, h, day, month = 24, 19, 19, 29, 12
    units = [(12, month - 1, (day - 1) / 31, month, BLUE), (31, day - 1, h / 24, day, WHITE), (24, h, m / 60, h, AMBER), (60, m, s / 60, m, WHITE), (60, s, 0, s, WHITE)]
    radii = [180, 150, 120, 90, 60]; tiles = Image.new('L', im.size); t = ImageDraw.Draw(tiles)
    for index, ((count, now, part, number, colour), r) in enumerate(zip(units, radii if inwards else radii[::-1])):
        if idle and index == 4: continue
        box = P([(CX - r - 9, CY - r - 9), (CX + r + 9, CY + r + 9)])
        for i in range(now + 1):
            gap = min(.12, 1.2 / (2 * math.pi * r / count)); end = i + 1 - gap if i < now else i + part
            if end <= i + gap: continue
            where = ((i + gap) / count * 360 - 90, end / count * 360 - 90)
            if i == now: d.arc(box, *where, fill=AMBER, width=18 * K)
            elif fill == 'flat': d.arc(box, *where, fill=(110, 110, 110), width=18 * K)
            else: t.arc(box, *where, fill=255, width=18 * K)
        for i in range(now, count): line(d, at(i / count, r - 10), at(i / count, r + 10), (70, 70, 70), 1)
        for q in (12, -12): disc(d, CX, CY, r + q, edge=(80, 80, 80), w=1)
    im = im.resize((W, H), Image.LANCZOS)
    if fill == 'tiles':
        a = np.array(im); on = np.array(tiles.resize((W, H))) > 128; ys, xs = np.mgrid[0:H, 0:W]
        a[on & (xs % 2 == 0) & (ys % 2 == 0)] = (255, 255, 255); im = Image.fromarray(a)
    im = im.resize((W * K, H * K), Image.NEAREST); d = ImageDraw.Draw(im)
    for index, ((count, now, part, number, colour), r) in enumerate(zip(units, radii if inwards else radii[::-1])):
        if idle and index == 4: continue
        x, y = at((now + part) / count, r); disc(d, x, y, 13, fill=colour, edge=(0, 0, 0), w=2); text(d, x, y, str(number), (0, 0, 0), 17)
    disc(d, CX, CY, 14, fill=AMBER)
    for k in range(12): line(d, at(k / 12, 18), at(k / 12, 24), AMBER, 2)
    text(d, CX, 30, CLOCK, px=36); text(d, CX, 477, '29 Ara', GREY); return im

def seeds3(hour, minute, top):
    im, d = new(); step = 6.0; size = step * .62; n = 0
    hands = {'minute': (minute / 60, 172, step * 1.05, WHITE), 'hour': ((hour + minute / 60) / 12, 112, step * 1.5, AMBER)}
    order = [hands['hour'], hands['minute']] if top == 'minute' else [hands['minute'], hands['hour']]
    while step * math.sqrt(n + .5) < 186:
        x, y = at(n * 137.50776 / 360, step * math.sqrt(n + .5)); n += 1; lit = None
        for turn, length, half, colour in order:
            ux, uy = math.sin(turn * 2 * math.pi), -math.cos(turn * 2 * math.pi)
            if -12 <= (x - CX) * ux + (y - CY) * uy <= length and abs((x - CX) * uy - (y - CY) * ux) <= half: lit = colour
        if lit: disc(d, x, y, size, fill=lit)
        else: disc(d, x, y, size * .8, edge=mix((205, 150, 80), .3 + .25 * n * step * step / 34596), w=1)
    return im

SHEETS = {
    '9-yasam-cicegi': [(lambda: flower3(19, 19), '19:19, çiziminiz'.replace('çiziminiz', 'çizimin')), (lambda: flower3(22, 45), '22:45'), (lambda: flower3(12, 0), '12:00')],
    '10-zaman-halkalari': [(lambda: rings3(False, 'flat'), 'Düz renk'), (lambda: rings3(False, 'tiles'), 'Seyrek nokta'), (lambda: rings3(False, 'tiles', True), 'Hep açık ekran')],
    '11-aycicegi-ust-uste': [(lambda: seeds3(1, 5, 'hour'), '13:05, yelkovan altta'), (lambda: seeds3(1, 5, 'minute'), '13:05, yelkovan üstte'), (lambda: seeds3(4, 24, 'hour'), '16:24, yelkovan altta'), (lambda: seeds3(0, 0, 'hour'), '12:00, yelkovan altta')],
}
exec('label = ' + open(f'{FOLDER}/mock.py').read().split('\nlabel = ')[1])
