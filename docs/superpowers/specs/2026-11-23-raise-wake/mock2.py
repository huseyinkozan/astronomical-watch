# Raise-to-wake mock-ups, second round (2026-11-23, the owner's review): the settings page keeps
# only the settings changed during the day, five smaller rows in one part, a switch for on/off,
# a two-part selector for the wrist, a chevron where a tap opens a list (E); the list with the
# present value marked and a Cancel button (F). Language, On USB, Auto-off, Development and the
# BOOT counter move to the portal; the motion test part takes the second settings part's place.
#     tools/.venv/bin/python docs/superpowers/specs/2026-11-23-raise-wake/mock2.py
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..', '..', '..')
SHOTS = os.path.join(ROOT, 'docs', 'screenshots', 'tr')
FONT = os.path.join(ROOT, 'tools', 'fonts', 'JetBrainsMono-Regular.ttf')
F26 = ImageFont.truetype(FONT, 26)
F18 = ImageFont.truetype(FONT, 18)
W, H = 410, 502
WHITE = (255, 255, 255); GREY = (160, 160, 160); DIM = (70, 70, 70); OUTLINE = (110, 110, 110)
GREEN = (60, 210, 90); AMBER = (255, 170, 40); BLACK = (0, 0, 0)


def base(title):
    im = Image.open(os.path.join(SHOTS, '14-settings.png')).convert('RGB')
    d = ImageDraw.Draw(im)
    d.rectangle([44, 42, 366, 472], fill=BLACK)
    d.rectangle([150, 4, 260, 28], fill=BLACK)
    d.text((W / 2, 17), title, font=F26, fill=WHITE, anchor='mm')
    return im, d


def box(d, top, height, colour=OUTLINE):
    d.rounded_rectangle([47, top, 363, top + height], radius=12, outline=colour, width=2)


def value_row(d, top, height, name, value):
    box(d, top, height)
    c = top + height / 2
    d.text((70, c), name, font=F26, fill=WHITE, anchor='lm')
    d.text((318, c), value, font=F26, fill=WHITE, anchor='rm')
    # A chevron drawn with lines: the watch font has no such character.
    d.line([(336, c - 9), (345, c), (336, c + 9)], fill=GREY, width=3)


def switch_row(d, top, height, name, on):
    box(d, top, height)
    c = top + height / 2
    d.text((70, c), name, font=F26, fill=WHITE, anchor='lm')
    x0, x1 = 282, 342
    d.rounded_rectangle([x0, c - 16, x1, c + 16], radius=16, fill=GREEN if on else (60, 60, 60))
    kx = x1 - 16 if on else x0 + 16
    d.ellipse([kx - 12, c - 12, kx + 12, c + 12], fill=WHITE)


def segment_row(d, top, height, name, options, chosen):
    box(d, top, height)
    c = top + height / 2
    d.text((70, c), name, font=F26, fill=WHITE, anchor='lm')
    x0, w = 218, 62
    d.rounded_rectangle([x0, c - 18, x0 + 2 * w, c + 18], radius=10, outline=GREY, width=2)
    for i, option in enumerate(options):
        if i == chosen:
            d.rounded_rectangle([x0 + i * w, c - 18, x0 + (i + 1) * w, c + 18], radius=10, fill=WHITE)
        d.text((x0 + i * w + w / 2, c), option, font=F26, fill=BLACK if i == chosen else GREY, anchor='mm')


# E: the settings part, five rows of 66 px.
im, d = base('Ayar')
top, height, gap = 52, 66, 8
value_row(d, top, height, 'Ekran', '10 sn')
switch_row(d, top + (height + gap), height, 'Bekleme', True)
switch_row(d, top + 2 * (height + gap), height, 'Gece modu', True)
value_row(d, top + 3 * (height + gap), height, 'Bakınca', 'Kapalı')
segment_row(d, top + 4 * (height + gap), height, 'Bilek', ['Sol', 'Sağ'], 0)
im.save(os.path.join(HERE, 'E-settings.png'))

# F: the list opened from "Ekran": the present value marked, a tap chooses and saves, Cancel (or
# the back chevron, or BOOT) closes without a change.
im, d = base('Ekran')
top, height, gap = 50, 52, 7
for i, value in enumerate(['5 sn', '10 sn', '20 sn', '30 sn', '60 sn']):
    y = top + i * (height + gap)
    chosen = value == '10 sn'
    box(d, y, height, WHITE if chosen else OUTLINE)
    d.text((W / 2, y + height / 2), value, font=F26, fill=WHITE, anchor='mm')
    if chosen:
        cy = y + height / 2
        d.line([(80, cy), (88, cy + 8), (102, cy - 8)], fill=GREEN, width=4)
y = top + 5 * (height + gap) + 6
d.rounded_rectangle([120, y, 290, y + height], radius=12, outline=AMBER, width=2)
d.text((W / 2, y + height / 2), 'İptal', font=F26, fill=AMBER, anchor='mm')
im.save(os.path.join(HERE, 'F-list.png'))

# G: the motion test part, now the settings page's second part (its name at the top).
test = Image.open(os.path.join(HERE, 'C-motion-test.png')).convert('RGB')
td = ImageDraw.Draw(test)
td.rectangle([150, 4, 260, 28], fill=BLACK)
td.text((W / 2, 17), 'Ayar', font=F26, fill=WHITE, anchor='mm')
test.save(os.path.join(HERE, 'G-motion-test.png'))

sheet = Image.new('RGB', (3 * W + 20, H), (255, 255, 255))
for i, name in enumerate(['E-settings.png', 'F-list.png', 'G-motion-test.png']):
    sheet.paste(Image.open(os.path.join(HERE, name)), (i * (W + 10), 0))
sheet.save(os.path.join(HERE, 'EFC-settings.png'))
