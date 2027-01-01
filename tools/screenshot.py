#!/usr/bin/env python3
"""Screenshots of the watch's active-mode pages, saved as PNG files.

The development build (CONFIG_WATCH_DEV_LOGGING) answers "S <page>" on the USB console: it
shows that page, redraws it and prints each pixel row as "SHOT <y> <x> <runs>", where each run
is "<RGB565 hex>*<count>" and runs are separated by commas. "A <style>" gives the always-on face in one of its styles,
drawn without LVGL, as rectangles ("SHOT RECT <x> <y> <width> <height> <0|1>", black or white) and
rows; it is shown here at full brightness, dimmer on the watch. Opening the port does not reset
the board; the tool waits for active mode (a PWR press).

The page numbers are Display.cpp's shot table (s_shots): the face, then each stacked page's part
opened from the launcher (numbers kept from the five side-by-side pages), the launcher (25), then
the parts added after it (the tools page: 26 torch, 27 counter, 28 random, 29 calculator,
30 unit converter, 31 spirit level; the observing page: 32 astrolabe, 33 polar alignment,
34 Milky Way window, 35 deep-sky finder, 36 eyepieces, 37 night photo, 38 nautical almanac,
39 aiming; 40 metronome, 41 emergency card; the settings page's 42 factory reset; 43 to 49 the cycle page, 50 tide; the calendar page: 51 calendars,
52 animals, 53 planetary hours, 54 old hours, 55 folk calendar; the weather page: 56 now, 57 hours, 58 days;
the sky page: 59 tonight; the weather page's 60 sea, 61 sea days; the sky page's 62 next pass of the space station, 63 its passes, 64 the Sun, 65 the magnetic field, 66 the earthquakes, 67 the asteroids, 68 the launches; the weather page's 69 radar, 70 the air quality; the planets page's 71 meteor showers; the information page's 72 radio).

Run inside the ESP-IDF environment, which provides pyserial:
    python tools/screenshot.py [--port /dev/ttyACM0] [--out docs/screenshots] [pages...]

The pages show a fixed scene (the "D" command: Istanbul, 2026-06-21 19:19 local time), so that
the published pictures stay the same and do not show the watch's location; --live keeps the
watch's own time and settings.

Without page numbers it takes every page, then the always-on face of every face page
(always-on-<page>.png) and every face page (face-<page>.png);
tools/make_gifs.py turns those into the animations of the README.

The other views of some parts (the torch's colours, the astrolabe's modes...) for the site's
preview: python tools/screenshot.py --views --out docs/screenshots/<en|tr>

Screenshots for the repository (before a push): the setup portal on, then off with a new
password, so that the published one is not in use:
    python tools/screenshot.py --send P --after P --after N
"""

import argparse
import os
import struct
import sys
import time
import zlib

import serial



FACE_PAGE = 0
# The 24 default faces (FaceConfig::defaults): the page's number by the name of its pictures, face-<name> and
# always-on-<name> (site/faces.js). "F <page>" shows one, "A <page>" draws its always-on face. 0 to 7 are the
# defaults up to v0.0.14; the README's animations show those (tools/make_gifs.py).
FACES = {'0': 0, '1': 1, '2': 12, '3': 5, '4': 15, '5': 13, '6': 19, '7': 18,
         'dial-one-hand': 2, 'dial-zodiac': 3, 'dial-constellations': 4, 'large': 6, 'two-lines': 7, 'words': 8, 'letters': 9,
         'binary': 10, 'base-16': 11, 'day-dial-ezani': 14, 'sand-star': 16, 'spiral': 17, 'rings': 20, 'flower': 21,
         'sunflower': 22, 'sunflower-rows': 23}
FACE_STYLES = list(FACES.values())
FACE_NAMES = list(FACES)
# Parts that ask the main task for their values once they show (the Milky Way window): the first
# picture only opens them, the second one, after the answer, is kept. The space station and the radio
# first show the values of the page's last opening: the wearer's own, not the scene's.
ASK_ON_SHOW = {34, 62, 72}
# A drag ("v", Display::simulateDrag) instead of a button.
SWIPE_LEFT = 'v 320 250 90 250 400 0'
# The other views of a part, for the site's preview (--views): the presses ("B <button>" on the
# opened page; several joined by ";") before each further picture, saved as <page>-<name>-2.png and so on, then the
# presses that bring the part back to its first view. They are captured as shown ("S <page> keep"),
# so that a keypad over the part stays. The torch's SOS views blink: left out; the scene's
# equipment has two eyepieces.
VIEWS = {
    # The scene's regatta start (a tap on the countdown's title).
    3: (['regatta'], ['regatta']),
    # The settings' lists: the screen timeout, then the raise sensitivity.
    14: (['open 0', 'cancel;open 3'], ['cancel']),
    26: (['torch', 'torch'], ['torch', 'torch', 'torch']),
    # Dice again steps the count of dice: two, three; then the coin and the number.
    28: (['dice', 'dice', 'coin', 'number'], ['dice', 'dice']),
    # fn steps the keypad: functions, inverse functions.
    29: (['keys f', 'keys f'], ['keys f']),
    # Then the keypad over a value (a distance) and over the level's input; C, C closes them.
    30: (['kind', 'kind', 'kind;kind;unit 0;keys 42.195'], ['keys CC', 'kind', 'kind']),
    31: (['level', 'level', 'input;keys 25'], ['keys CC', 'level']),
    32: (['mode', 'mode', 'mode', 'mode'], ['mode']),
    33: (['flip'], ['flip']),
    36: (['eyepiece'], ['eyepiece']),
    37: (['calc', 'calc'], ['calc']),
    38: (['body', 'body', 'body', 'body', 'body'], ['body']),
    39: (['aim'], ['aim']),
    43: (['legend', 'close;open-entry'], ['close']),
    # Sideways swipes: Tiangong's pass; the long wave, the broadcasts on air and the short wave bands, of the scene's seven screens.
    62: ([SWIPE_LEFT], [SWIPE_LEFT]),
    72: ([';'.join([SWIPE_LEFT] * 3), SWIPE_LEFT, SWIPE_LEFT + ';' + SWIPE_LEFT], [SWIPE_LEFT]),
}


def writePng(path, width, height, rows):
    """Minimal 8-bit RGB PNG writer, so that no imaging library is needed."""
    raw = b''.join(b'\x00' + bytes(rows[y]) for y in range(height))

    def chunk(kind, data):
        body = kind + data
        return struct.pack('>I', len(data)) + body + struct.pack('>I', zlib.crc32(body) & 0xFFFFFFFF)

    with open(path, 'wb') as output:
        output.write(b'\x89PNG\r\n\x1a\n')
        output.write(chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)))
        output.write(chunk(b'IDAT', zlib.compress(raw, 9)))
        output.write(chunk(b'IEND', b''))


def toRgb(runs):
    """Colour runs ("<RGB565 hex>*<count>,...") to RGB bytes."""
    out = bytearray()
    for run in runs.split(','):
        colour, count = run.split('*')
        value = int(colour, 16)
        red = (value >> 11) & 0x1F
        green = (value >> 5) & 0x3F
        blue = value & 0x1F
        out += bytes(((red * 255) // 31, (green * 255) // 63, (blue * 255) // 31)) * int(count)
    return out


class LineReader:
    """Reads lines in large chunks: pyserial's readline() reads one byte per call, too slow here."""

    def __init__(self, port):
        self.port = port
        self.pending = b''

    def readline(self):
        while b'\n' not in self.pending:
            data = self.port.read(max(1, self.port.in_waiting))
            if not data:
                return ''
            self.pending += data
        line, self.pending = self.pending.split(b'\n', 1)
        return line.decode(errors='replace').strip()


class NoScene(Exception):
    """The watch shows the wearer's own data, not the fixed scene: a restart ends the scene."""


live = False  # --live: the wearer's own data is wanted


def capture(port, reader, page, timeout=30, verbose=False, keep=False):
    """Asks for one page (-1: the always-on face; `keep`: the screen as shown, not the part opened
    again); returns (name, width, height, rows, missing row count) or None."""
    width = height = 0
    name = ''
    rows = None
    received = set()
    scene = False
    start = time.time()
    lastSent = 0
    # `timeout` is for the first answer (short when probing past the last page); the transfer
    # itself takes several seconds.
    while time.time() - start < (timeout if rows is None else 60):
        # A command sent while the watch is still starting is lost: repeat it until it answers.
        if rows is None and time.time() - lastSent > 2:
            port.write((f'S {page}' + (' keep' if keep else '') if page >= 0 else f'A {-page - 1}').encode() + b'\n')
            lastSent = time.time()
        line = reader.readline()
        parts = line.split()
        if len(parts) < 2 or parts[0] != 'SHOT':
            if verbose and line:
                print(f'    {line}')
            if 'Boot #' in line and not live:
                raise NoScene
            continue
        if parts[1] == 'SCENE':
            scene = parts[2:] == ['1']
            if not scene and not live:
                raise NoScene
            continue
        if parts[1] == 'BEGIN' and len(parts) == 6:
            width, height, name = int(parts[3]), int(parts[4]), parts[5]
            rows = [bytearray(width * 3) for _ in range(height)]
        elif parts[1] == 'RECT' and rows is not None and len(parts) == 7:
            x, y, w, h, white = (int(value) for value in parts[2:])
            for row in range(y, min(y + h, height)):
                rows[row][x * 3:(x + w) * 3] = (b'\xff\xff\xff' if white else b'\x00\x00\x00') * w
                received.add(row)
        elif parts[1] == 'END':
            if rows is None:
                return None
            if not scene and not live:  # no word of it, e.g. a build before v0.0.15
                raise NoScene
            return name, width, height, rows, height - len(received)
        elif rows is not None and len(parts) == 4:
            y, x = int(parts[1]), int(parts[2])
            try:
                pixels = toRgb(parts[3])
            except ValueError:
                continue
            if 0 <= y < height and 0 <= x and x * 3 + len(pixels) <= width * 3:
                rows[y][x * 3:x * 3 + len(pixels)] = pixels
                received.add(y)
    return None


def press(port, button, turned):
    if button.startswith('v '):
        if turned:
            # The drag is in the panel's axes, as the touch controller's: picture (x, y) is panel (y, 501 - x).
            fromX, fromY, toX, toY, moveMs, holdMs = (int(word) for word in button.split()[1:])
            button = f'v {fromY} {501 - fromX} {toY} {501 - toX} {moveMs} {holdMs}'
        port.write(f'{button}\n'.encode())
        time.sleep(1)
    else:
        port.write(f'B {button}\n'.encode())
        time.sleep(0.3)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('pages', nargs='*', type=int,
                        help='page numbers from 0, -1 - style for an always-on style (default: all)')
    parser.add_argument('--port', default='/dev/ttyACM0')
    parser.add_argument('--out', default='docs/screenshots')
    parser.add_argument('--verbose', action='store_true', help='show the watch log while waiting')
    parser.add_argument('--send', action='append', default=[],
                        help='development command to send first, e.g. P (setup portal on); repeatable')
    parser.add_argument('--after', action='append', default=[],
                        help='development command to send at the end, e.g. N (a new portal password, '
                             'so that published screenshots do not show the one in use); repeatable')
    parser.add_argument('--faces', action='store_true',
                        help='only the watch face, the always-on faces and the face pages')
    parser.add_argument('--views', action='store_true',
                        help="only the other views of the parts that have them (VIEWS), for the site; "
                             "with page numbers, of those pages")
    parser.add_argument('--language', type=int, choices=(0, 1),
                        help="0 English, 1 Turkish: sets the watch's language first (the watch restarts and keeps it)")
    parser.add_argument('--live', action='store_true',
                        help="the watch's own time and settings instead of the fixed scene")
    args = parser.parse_args()
    global live
    live = args.live
    if any(command.startswith('L') for command in args.send):
        parser.error('a change of language restarts the watch, which ends the fixed scene: use --language')
    commands = args.send if args.live else ['D'] + args.send

    os.makedirs(args.out, exist_ok=True)

    # Linux raises DTR and RTS when it opens the port. pyserial's defaults keep both raised; lowering
    # DTR while RTS is still high is the USB-Serial-JTAG reset request, which would restart the watch
    # and clear its RTC memory.
    # A sleeping watch has no port: wait for a PWR press.
    # The port can also vanish between the check and the open (the watch goes to sleep), so the
    # open is retried until it succeeds.
    port = None
    start = time.time()
    while port is None:
        if time.time() - start > 120:
            print('The watch did not appear within 2 min; nothing captured.')
            return 1
        if not os.path.exists(args.port):
            print('Waiting for the watch: press PWR.')
            while not os.path.exists(args.port) and time.time() - start < 120:
                time.sleep(0.2)
            time.sleep(0.5)
            continue
        try:
            port = serial.Serial(args.port, 115200, timeout=1)
        except serial.SerialException:
            time.sleep(0.5)
    reader = LineReader(port)
    if args.language is not None:
        # Before the scene, as the watch restarts for it.
        port.write(f'\nL {args.language}\n'.encode())
        start = time.time()
        active = False
        while not active and time.time() - start < 20:
            active = 'Active mode' in reader.readline()
        if not active:
            print('The watch did not start again in the language; nothing captured.')
            return 1
        time.sleep(3)
    if commands:
        # A watch kept on by USB power is already in active mode: try the scene first. Otherwise
        # wait for active mode (a PWR press), then send the commands. Without the scene the
        # pictures would show the watch's real time, location and portal password: stop instead.
        active = False
        if not args.live:
            # A line break first ends any partial line left in the watch's input.
            port.write(b'\nD\n')
            start = time.time()
            while not active and time.time() - start < 3:
                active = 'Fixed scene on' in reader.readline()
        if active:
            for command in args.send:
                port.write(f'{command}\n'.encode())
        else:
            print('Waiting for active mode: press PWR.')
            start = time.time()
            while not active and time.time() - start < 120:
                active = 'Active mode' in reader.readline()
            if not active:
                print('No active mode within 2 min; nothing captured.')
                return 1
            port.write(b'\n')
            for command in commands:
                port.write(f'{command}\n'.encode())
            if not args.live:
                start = time.time()
                scene = False
                while not scene and time.time() - start < 5:
                    scene = 'Fixed scene on' in reader.readline()
                if not scene:
                    print('The watch did not confirm the fixed scene; nothing captured.')
                    return 1
        time.sleep(4)
    failures = 0
    if args.views:
        # With page numbers, only their views.
        for target, (presses, restore) in VIEWS.items():
            if args.pages and target not in args.pages:
                continue
            first = capture(port, reader, target, verbose=args.verbose)
            if first is None:
                print(f'page {target}: no answer (is the watch in active mode?)')
                failures += 1
                break
            turned = first[1] > first[2]
            for k, buttons in enumerate(presses):
                for button in buttons.split(';'):
                    press(port, button, turned)
                time.sleep(1.5)
                result = capture(port, reader, target, verbose=args.verbose, keep=True)
                if result is None:
                    failures += 1
                    break
                name, width, height, rows, missing = result
                path = os.path.join(args.out, f'{target}-{name}-{k + 2}.png')
                writePng(path, width, height, rows)
                print(f'{name} view {k + 2}: {path}')
                failures += 1 if missing else 0
            for button in restore:
                press(port, button, turned)
            time.sleep(1)
        args.pages = [] if failures else args.pages
    if args.faces:
        args.pages = [FACE_PAGE] + [-1 - style for style in FACE_STYLES]
    page = 0
    everything = not args.pages and not args.views
    allPages = everything
    pages = list(args.pages)
    while not args.views:
        if allPages:
            target = page
        elif pages:
            target = pages.pop(0)
        else:
            break
        # Past the last page the watch answers nothing: then come the always-on styles (-1 - style).
        lastTry = allPages and target > 0
        result = capture(port, reader, target, timeout=8 if lastTry else 30, verbose=args.verbose)
        if result is not None and result[4]:  # a row lost on the way: once more
            result = capture(port, reader, target, verbose=args.verbose) or result
        if result is not None and target in ASK_ON_SHOW:
            time.sleep(1.5)
            result = capture(port, reader, target, verbose=args.verbose)
        if result is None:
            if lastTry:
                allPages = False
                pages = [-1 - style for style in FACE_STYLES]
                continue
            print(f'page {target}: no answer (is the watch in active mode?)')
            failures += 1
            break
        name, width, height, rows, missing = result
        if target < 0 and -1 - target in FACE_STYLES:
            name = f'always-on-{FACE_NAMES[FACE_STYLES.index(-1 - target)]}'
        path = os.path.join(args.out, f'{target}-{name}.png' if target >= 0 else f'{name}.png')
        writePng(path, width, height, rows)
        note = f', {missing} rows missing' if missing else ''
        print(f'{name}: {path}{note}')
        # The main task answers a page's requests (the planets' day, a Hijri month) between the
        # commands; without a pause the next part would show "--:--" until the next build.
        time.sleep(1.5)
        if missing:
            failures += 1
        page += 1
    # Every layout of the watch face too, for the animation in the README (tools/make_gifs.py).
    for picture, style in enumerate(FACE_STYLES if (everything or args.faces) and failures == 0 else []):
        port.write(f'F {style}\n'.encode())
        time.sleep(1)
        result = capture(port, reader, FACE_PAGE, verbose=args.verbose)
        if result is None:
            print(f'face style {style}: no answer')
            failures += 1
            break
        name, width, height, rows, missing = result
        path = os.path.join(args.out, f'face-{FACE_NAMES[picture]}.png')
        writePng(path, width, height, rows)
        print(f'face style {style}: {path}')
    for command in args.after:
        port.write(f'{command}\n'.encode())
    time.sleep(1)
    port.close()
    return 1 if failures else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except NoScene:
        sys.exit("STOPPED: the watch does not show the fixed scene but the wearer's own data. That picture was not saved; "
                 'look at the ones before it.')
