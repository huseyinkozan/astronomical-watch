# Raise-to-wake mock-ups (2026-11-23), drawn over the watch's own screenshots (Turkish):
# A the settings page's two parts without "Development" and "BOOT counter" (portal only) and
# "Auto-off" (moved to the Motion page),
# B the new Motion page's settings part, C its test part waiting for a look, D a look found.
#     tools/.venv/bin/python docs/superpowers/specs/2026-11-23-raise-wake/mock.py
import math, os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..', '..', '..')
SHOTS = os.path.join(ROOT, 'docs', 'screenshots', 'tr')
FONT = os.path.join(ROOT, 'tools', 'fonts', 'JetBrainsMono-Regular.ttf')
F26 = ImageFont.truetype(FONT, 26)
F18 = ImageFont.truetype(FONT, 18)
F16 = ImageFont.truetype(FONT, 16)
W, H = 410, 502
WHITE = (255, 255, 255); GREY = (160, 160, 160); DIM = (70, 70, 70); OUTLINE = (110, 110, 110)
GREEN = (60, 210, 90); AMBER = (255, 170, 40)
ROW_CENTRES = [96, 204, 312, 420]


def base(title):
    # The settings screenshot with its rows and header text cleared; the gauges and marks stay.
    im = Image.open(os.path.join(SHOTS, '14-settings.png')).convert('RGB')
    d = ImageDraw.Draw(im)
    d.rectangle([44, 42, 366, 472], fill=(0, 0, 0))
    d.rectangle([150, 4, 260, 28], fill=(0, 0, 0))
    d.text((W / 2, 17), title, font=F26, fill=WHITE, anchor='mm')
    return im, d


def row(d, centre, name, value):
    d.rounded_rectangle([47, centre - 48, 363, centre + 48], radius=14, outline=OUTLINE, width=2)
    d.text((72, centre), name, font=F26, fill=WHITE, anchor='lm')
    d.text((338, centre), value, font=F26, fill=WHITE, anchor='rm')


def save(im, name):
    im.save(os.path.join(HERE, name))


# A: the settings page.
im, d = base('Ayar')
for centre, (name, value) in zip(ROW_CENTRES, [('Ekran', '10 sn'), ('Bekleme', 'Açık'), ("USB'de", 'Süreli')]):
    row(d, centre, name, value)
a1 = im
im, d = base('Ayar')
for centre, (name, value) in zip(ROW_CENTRES, [('Gece modu', 'Kapalı'), ('Dil', 'Türkçe')]):
    row(d, centre, name, value)
a2 = im
sheet = Image.new('RGB', (2 * W + 10, H), (255, 255, 255))
sheet.paste(a1, (0, 0)); sheet.paste(a2, (W + 10, 0))
save(sheet, 'A-settings.png')

# B: the Motion page's settings.
im, d = base('Hareket')
for centre, (name, value) in zip(ROW_CENTRES, [('Kaldırınca', 'Orta'), ('Bilek', 'Sol'), ('Oto kapanma', '20 dk')]):
    row(d, centre, name, value)
save(im, 'B-motion-settings.png')


def test_part(found):
    # The title button steps the sensitivity, as the tools' titles step their modes. The dial:
    # the screen-up direction at the '+', the look cone (25 degrees around a point 30 degrees
    # toward the face, up on the dial) as a ring, the 45-degree limit dashed; the dot is the
    # watch's present attitude, 2 px per degree.
    im, d = base('Hareket')
    d.rounded_rectangle([105, 50, 305, 94], radius=12, outline=OUTLINE, width=2)
    d.text((W / 2, 72), 'Hassasiyet: Orta', font=F18, fill=WHITE, anchor='mm')
    cx, cy, k = W / 2, 250, 2.0
    lx, ly = cx, cy - 30 * k
    colour = GREEN if found else OUTLINE
    d.ellipse([lx - 25 * k, ly - 25 * k, lx + 25 * k, ly + 25 * k], outline=colour, width=3)
    for i in range(0, 360, 12):
        a = math.radians(i)
        r = 45 * k
        d.line([(lx + r * math.cos(a), ly + r * math.sin(a)), (lx + r * math.cos(a + 0.1), ly + r * math.sin(a + 0.1))],
               fill=DIM, width=2)
    d.text((cx, cy), '+', font=F18, fill=DIM, anchor='mm')
    if found:
        px, py = lx + 4 * k, ly + 6 * k
    else:
        px, py = cx - 20 * k, cy + 40 * k   # the arm by the side: far outside
    d.ellipse([px - 8, py - 8, px + 8, py + 8], fill=WHITE)
    if found:
        d.text((W / 2, 385), 'Algılandı (3)', font=F26, fill=GREEN, anchor='mm')
    else:
        d.text((W / 2, 385), 'Bileğini kaldır, bak', font=F26, fill=WHITE, anchor='mm')
    d.text((W / 2, 418), 'beyaz nokta: saatin duruşu', font=F16, fill=DIM, anchor='mm')
    return im


save(test_part(False), 'C-motion-test.png')
save(test_part(True), 'D-motion-found.png')
sheet = Image.new('RGB', (3 * W + 20, H), (255, 255, 255))
for i, name in enumerate(['B-motion-settings.png', 'C-motion-test.png', 'D-motion-found.png']):
    sheet.paste(Image.open(os.path.join(HERE, name)), (i * (W + 10), 0))
save(sheet, 'BCD-motion.png')
