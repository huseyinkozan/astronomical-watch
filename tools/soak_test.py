#!/usr/bin/env python3
"""Walks through the whole watch by itself and looks for crashes, broken memory and memory that is not given back.

For the build of configs/checks (its header has the command), with the watch on USB:
    python tools/soak_test.py [--taps 600] [--updates 10] [--seed 1]

1. Every part, face and always-on face is shown, then again in the night mode's red.
2. Internet updates and the rain radar, one after the other.
3. Random taps, swipes and holds on random parts (the same ones for the same --seed).

The free memory is printed on the way. Random taps change settings, alarms and records, so the watch's saved data is
read first and written back at the end, also after an error or Ctrl+C. If that did not happen (the cable was pulled),
the copy stays and --restore <folder> writes it. The copy holds the Wi-Fi passwords: it is deleted once written back.
Run it in the ESP-IDF environment.
"""

import argparse
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time

import serial

# The settings, then the core dump, the internet data and the logs (partitions.csv, main/ExtraStore.cpp).
SAVED = [(0x9000, 0x6000), (0x820000, 0x28000)]
PARTS = 73  # s_shots in Display.cpp
# The factory reset's part is shown but not tapped.
NOT_TAPPED = [42]
FACES = 24
WIDTH, HEIGHT = 410, 502
BAD = re.compile(r'Guru Meditation|abort\(\)|assert failed|CORRUPT HEAP|Stack smashing|stack overflow|'
                 r'[Ww]atchdog (got|timeout)|WDT|task_wdt|BROKEN|Backtrace:|Brownout')


def esptool(port, *arguments):
    subprocess.run([sys.executable, '-m', 'esptool', '--chip', 'esp32s3', '-p', port, '-b', '460800', *arguments],
                   check=True, stdout=subprocess.DEVNULL)


def save(port, folder):
    for address, size in SAVED:
        esptool(port, 'read-flash', hex(address), hex(size), os.path.join(folder, f'{address:x}.bin'))


def restore(port, folder):
    files = []
    for address, size in SAVED:
        path = os.path.join(folder, f'{address:x}.bin')
        if os.path.getsize(path) != size:
            raise RuntimeError(f'{path} is not whole')
        files += [hex(address), path]
    esptool(port, 'write-flash', *files)
    shutil.rmtree(folder)
    print('The saved data is written back.')


class Watch:
    def __init__(self, name):
        self.name = name
        self.sent = []
        self.problems = 0
        self.starts = 0
        self.memory = []
        self.port = None
        self.open()

    def open(self):
        end = time.time() + 90
        while time.time() < end:
            try:
                self.port = serial.Serial(self.name, 115200, timeout=0.05)
                self.pending = b''
                return
            except (serial.SerialException, OSError):
                time.sleep(0.3)
        raise RuntimeError('The watch is not on USB')

    def send(self, command):
        self.sent = (self.sent + [command])[-15:]
        try:
            self.port.write((command + '\n').encode())
        except (serial.SerialException, OSError):
            self.open()

    def wait(self, seconds, until=None):
        """Reads the log for this long, or until a line holds the text; returns that line."""
        end = time.time() + seconds
        while time.time() < end:
            try:
                self.pending += self.port.read(max(1, self.port.in_waiting))
            except (serial.SerialException, OSError):
                self.open()
            while b'\n' in self.pending:
                line, self.pending = self.pending.split(b'\n', 1)
                line = line.decode(errors='replace').strip()
                if BAD.search(line):
                    self.problems += 1
                    print(f'PROBLEM {line[:300]}\n    after: {" | ".join(self.sent)}')
                if 'Boot #1,' in line:
                    self.starts += 1
                    print(f'The watch started again, after: {" | ".join(self.sent[-6:])}')
                    if until != 'Active mode':
                        self.wait(15, 'Active mode')
                        self.send('Y 4 1')
                        return None
                if until is not None and until in line:
                    return line
        return None

    def show(self, command, answer):
        """Shows a part or an always-on face without printing its picture."""
        self.send(f'{command} show')
        shown = self.wait(5, answer) is not None
        self.wait(0.4)
        return shown

    def measure(self, what):
        self.send('h')
        line = self.wait(10, 'MEMORY')
        if line is None:
            print(f'{what}: no answer')
            return
        numbers = [int(n) for n in re.findall(r'\d+', line)]
        self.memory.append((what, numbers))
        print(f'{what:24} internal {numbers[0]:7} least {numbers[1]:7} psram {numbers[3]:8} '
              f'stack left {numbers[4]:5} lvgl {numbers[5]:5}', flush=True)


def walk(watch):
    for turn in range(2):
        watch.send(f'I {turn}')  # the second time in the night mode's red
        missing = []
        for part in range(PARTS):
            if not watch.show(f'S {part}', 'Screenshot of'):
                missing.append(f'part {part}')
        for face in range(FACES):
            watch.send(f'F {face}')
            watch.wait(0.4)
            if not watch.show(f'A {face}', 'Always-on face:'):
                missing.append(f'always-on {face}')
        watch.measure(f'walk {turn + 1}')
        if missing:
            print('Not shown:', ', '.join(missing))
    watch.send('I 0')


def tap(watch, taps, seed):
    chance = random.Random(seed)
    parts = [part for part in range(PARTS) if part not in NOT_TAPPED]
    for i in range(taps):
        if i % 10 == 0:
            watch.send('Y 4 1')  # stays on with USB, whatever a tap has set
            watch.show(f'S {chance.choice(parts)}', 'Screenshot of')
        x, y = chance.randrange(WIDTH), chance.randrange(HEIGHT)
        kind = chance.random()
        if kind < 0.75:
            watch.send(f'v {x} {y} {x} {y} 1 60')
            watch.wait(0.25)
        elif kind < 0.95:
            watch.send(f'v {x} {y} {chance.randrange(WIDTH)} {chance.randrange(HEIGHT)} 150 20')
            watch.wait(0.5)
        else:
            watch.send(f'v {x} {y} {x} {y} 1 900')
            watch.wait(1.2)
        if i % 100 == 99:
            watch.measure(f'taps {i + 1}')


def update(watch, updates):
    for i in range(updates):
        watch.show('S 69', 'Screenshot of')
        watch.send('B radar')
        radar = watch.wait(40, 'Update ended')
        watch.wait(3)
        watch.show('S 17', 'Screenshot of')
        watch.send('u')
        whole = watch.wait(60, 'Update ended')
        watch.wait(3)
        watch.measure(f'update {i + 1}')
        if i == 0:
            print(f'    {radar}\n    {whole}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--port', default='/dev/ttyACM0')
    parser.add_argument('--taps', type=int, default=600)
    parser.add_argument('--updates', type=int, default=10)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--no-walk', action='store_true')
    parser.add_argument('--restore', help='only write this copy of the saved data back')
    args = parser.parse_args()
    if args.restore:
        restore(args.port, args.restore)
        return 0

    folder = tempfile.mkdtemp(prefix='watch-saved-')
    save(args.port, folder)
    print(f'The saved data is in {folder}')
    watch = None
    try:
        watch = Watch(args.port)
        watch.wait(15, 'Active mode')
        watch.send('Y 4 1')
        watch.send('Y 6 0')  # no night mode of its own
        watch.wait(3)
        watch.starts = 0
        watch.measure('start')
        if not args.no_walk:
            walk(watch)
        update(watch, args.updates)  # before the taps, which can change the networks
        tap(watch, args.taps, args.seed)
        print(f'{watch.problems} problems, {watch.starts} restarts')
    finally:
        if watch is not None:
            watch.port.close()
        restore(args.port, folder)
    return 1 if watch.problems else 0


if __name__ == '__main__':
    sys.exit(main())
