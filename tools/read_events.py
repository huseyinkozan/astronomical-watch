#!/usr/bin/env python3
"""Reads the watch's event log (main/EventLog.*) over USB and prints it in words; a copy goes to
test-logs/. The watch must be in active mode (press PWR); the port is opened without a reset.
--file reads a log downloaded from the setup portal instead (watch-events.txt).

    python tools/read_events.py [--port /dev/ttyACM0]

A crash leaves a core dump in flash (Boot entries show "core dump"); read it with
    idf.py -p /dev/ttyACM0 coredump-info
"""

import argparse
import datetime
import glob
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time

import serial

TYPES = {1: 'boot', 2: 'active end', 3: 'always-on end', 4: 'power off', 5: 'always-on status', 6: 'alarm', 7: 'internet update'}
# EventLog::AlarmEnd.
ALARM_ENDS = {1: 'stopped by a tap', 2: 'stopped by PWR', 3: 'ended after 60 s', 4: 'skipped, too late', 5: 'active mode ended', 6: 'stopped by BOOT'}
# Internet::Result.
UPDATE_RESULTS = {1: 'good', 2: 'no known network', 3: 'wrong password', 4: 'not joined', 5: 'no answer', 6: 'Wi-Fi failed'}
RESETS = ['unknown', 'power-on', 'external pin', 'software', 'PANIC', 'INTERRUPT WATCHDOG', 'TASK WATCHDOG',
          'WATCHDOG', 'deep sleep', 'BROWNOUT', 'SDIO', 'USB', 'JTAG', 'EFUSE', 'POWER GLITCH', 'CPU LOCKUP']
ACTIVE_ENDS = {1: 'display timeout', 2: 'PWR press', 3: 'touch held 60 s (stuck)', 4: 'PWR held'}
POWER_OFFS = {1: 'always-on off or no display', 2: 'no motion', 3: 'battery limit', 4: 'face failed', 5: 'PWR held'}
FLAGS = [(1, 'display'), (2, 'touch'), (4, 'portal'), (8, 'USB'), (16, 'CORE DUMP'), (32, 'no time'),
         (64, 'TOUCH RESET AGAIN'), (128, 'PWR PULL-UP ON')]
TOUCH_MODES = {0x00: 'active', 0x01: 'monitor', 0x03: 'sleep', 0xFF: 'no answer'}
# AXP2101 REG20 (power-on source) and REG21 (power-off source) bits.
PMU_ON = [(1, 'PWR key'), (2, 'IRQ pin'), (4, 'VBUS insert'), (8, 'battery charged'), (16, 'battery insert')]
PMU_OFF = [(1, 'PWR key hold'), (2, 'software'), (8, 'VSYS low'), (16, 'VBUS over voltage'),
           (32, 'DCDC under voltage'), (64, 'DCDC over voltage'), (128, 'over temperature')]


def words(fields):
    kind = int(fields['type'])
    code = int(fields['code'])
    flags = int(fields['flags'], 16)
    parts = [TYPES.get(kind, f'type {kind}')]
    if kind == 1:
        parts.append(RESETS[code] if code < len(RESETS) else f'reset {code}')
        parts.append(f'boot #{fields["wakes"]}')
        if 'pmu' in fields and fields['pmu'] != '0x00/0x00':
            on, off = (int(v, 16) for v in fields['pmu'].split('/'))
            sources = [name for bit, name in PMU_ON if on & bit] or [hex(on)]
            reasons = [name for bit, name in PMU_OFF if off & bit] or [hex(off)]
            parts.append(f'PMU on by {"+".join(sources)}, last off by {"+".join(reasons)}')
    elif kind == 2:
        parts.append(ACTIVE_ENDS.get(code, str(code)))
        parts.append(f'{fields["duration"]} s, {fields["touches"]} touches')
        start, end = (int(v, 16) for v in fields['touch'].split('/'))
        parts.append(f'touch controller {TOUCH_MODES.get(start, hex(start))} -> {TOUCH_MODES.get(end, hex(end))}')
        if int(fields['touches']) == 0 and int(fields['duration']) > 3:
            parts.append('NO TOUCHES')
    elif kind == 4:
        parts.append(POWER_OFFS.get(code, str(code)))
    elif kind == 6:
        parts.append('countdown' if code == 4 else f'alarm {code + 1}')
        parts.append(ALARM_ENDS.get(int(fields['touches']), fields['touches']))
        parts.append(f'{fields["duration"]} s')
    elif kind == 7:
        parts.append(UPDATE_RESULTS.get(code, str(code)))
        parts.append({'2': 'by hand', '3': 'radar'}.get(fields['touches'], 'by itself'))
        joined = int(fields['wakes'])
        parts.append(f'joined after {joined / 1000:.1f} s' if joined else 'not joined')
        parts.append(f'{int(fields["duration"]) / 1000:.1f} s in all')
    if kind in (3, 4, 5) and fields['duration'] != '0':
        parts.append(f'always-on {fields["duration"]} min, longest wake {fields["longest"]}')
    if fields.get('raise', '0/0') != '0/0':
        wakes, looks = fields['raise'].split('/')
        parts.append(f'motion wakes {wakes}, looks {looks}')
    names = [name for bit, name in FLAGS if flags & bit]
    parts.append(f'battery {fields["battery"]}')
    parts.append(f'heap min {fields["heapmin"]}, stack free main {fields["mainstack"]} LVGL {fields["lvglstack"]}')
    if names:
        parts.append('[' + ', '.join(names) + ']')
    return '; '.join(parts)


# NetworkLog::FoundBy.
FOUND_BY = ['', 'on its last channel', 'another one of the list on its channel', 'by a scan of all channels']


def show_crashes(lines):
    """The crashes (CrashNote), with the lines of code where the program's ELF file is still in a build directory."""
    rows = list(dict.fromkeys(line for line in lines if line.startswith('CRASH ')))
    if not rows:
        return
    print('\nCrashes')
    elves = {}
    for path in glob.glob('build*/*.elf') + glob.glob('build-elf/**/*.elf', recursive=True):
        with open(path, 'rb') as elf:
            elves[hashlib.sha256(elf.read()).hexdigest()] = path
    for row in rows:
        print(row[6:])
        text, _, reason = row.partition(' reason=')
        fields = dict(item.split('=', 1) for item in text.split() if '=' in item)
        path = next((elves[sha] for sha in elves if fields.get('elf') and sha.startswith(fields['elf'])), None)
        if 'at' not in fields:
            print('  no core dump of it')
        elif path is None or shutil.which('xtensa-esp32s3-elf-addr2line') is None:
            print('  the lines of code need the ELF file of this version and the esp-idf environment')
        else:
            addresses = [fields['at']] + fields.get('from', '').split(',')
            print(subprocess.run(['xtensa-esp32s3-elf-addr2line', '-pfiaC', '-e', path] + addresses,
                                 capture_output=True, text=True).stdout)


def show_network(lines):
    """How the updates found their network (NetworkLog): a line each, the tries in a row without one together, then sums."""
    # A request repeated before the watch answered prints the log again.
    rows = list(dict.fromkeys(line for line in lines if line.startswith('NETWORK ')))
    if not rows:
        return
    print('\nThe network of the updates')
    sums = {}
    for line in rows:
        match = re.match(r'NETWORK (\S+ \S+) to (\S+ \S+) (.*)', line)
        if not match:
            continue
        fields = dict(item.split('=', 1) for item in match.group(3).split())
        result, tries, scans, flags = int(fields['result']), int(fields['tries']), int(fields['all']), int(fields['flags'], 16)
        search, total = (int(fields[name][:-2]) / 1000 for name in ('search', 'total'))
        parts = [UPDATE_RESULTS.get(result, str(result))]
        if result == 2:
            parts.append(f'{tries} tries until {match.group(2)}, {scans} of all channels' if tries > 1 else 'one try')
            if fields['signal'] != '0':
                parts.append(f'too weak: network {fields["network"]}, {fields["signal"]} dBm at best')
        else:
            parts.append(f'network {fields["network"]} {FOUND_BY[int(fields["found"])]}, channel {fields["channel"]}, {fields["signal"]} dBm')
        parts.append(f'search {search:.1f} s, {total:.1f} s in all, battery {fields["battery"]}')
        notes = [name for bit, name in ((1, 'by hand'), (2, 'active or USB'), (4, 'overdue, weaker signal allowed')) if flags & bit]
        print(f'{match.group(1)}  {"; ".join(parts)}' + (f' [{", ".join(notes)}]' if notes else ''))
        kind = 'on USB or active' if flags & 2 else 'on battery, screen off'
        key = (kind, 'without a network' if result == 2 else UPDATE_RESULTS.get(result, str(result)))
        old = sums.get(key, (0, 0, 0))
        sums[key] = (old[0] + tries, old[1] + scans, old[2] + total)
    print('Sums')
    for (kind, result), (tries, scans, total) in sorted(sums.items()):
        print(f'  {kind}, {result}: {tries} tries, {scans} scans of all channels, {total:.0f} s ({total / tries:.2f} s each)')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--port', default='/dev/ttyACM0')
    parser.add_argument('--file', help="a log downloaded from the setup portal (watch-events.txt) instead of the watch")
    parser.add_argument('--clear-crashes', action='store_true', help='afterwards forget the crashes and the core dump on the watch')
    args = parser.parse_args()
    if args.file:
        with open(args.file, encoding='utf-8', errors='replace') as source:
            lines = [line.strip() for line in source if line.startswith(('EVENT ', 'NETWORK ', 'CRASH '))]
        show(lines)
        show_network(lines)
        show_crashes(lines)
        print(f'{len(lines)} entries from {args.file}')
        return 0

    print('Waiting for the watch: press PWR.')
    # Linux raises DTR and RTS when it opens the port. pyserial's defaults keep both raised; lowering
    # DTR while RTS is still high is the USB-Serial-JTAG reset request, which would restart the watch
    # and clear its RTC memory.
    port = None
    # The command is repeated until the watch answers: a release build logs no "Active mode" line
    # to wait for. A line break first ends any partial line in the watch's input. The port goes
    # away whenever the watch sleeps; it is opened again when it returns.
    lines = []
    network = []
    started = False
    start = time.time()
    last = 0
    while time.time() - start < 120:
        try:
            if port is None:
                port = serial.Serial(args.port, 115200, timeout=1)
            # The watch prints the log in about 3 s (the UART console): a request each second would queue several.
            if not started and time.time() - last > 5:
                port.write(b'\nE\n')
                last = time.time()
            line = port.readline().decode(errors='replace').strip()
        except (serial.SerialException, OSError):
            if port is not None:
                port.close()
                port = None
            time.sleep(0.2)
            continue
        if line.startswith(('NETWORK ', 'CRASH ')) and not started:
            network.append(line)
        if line == 'EVENTS BEGIN':
            started = True
        if line.startswith('EVENT '):
            lines.append(line)
        if line == 'EVENTS END':
            break
    else:
        print('The watch did not answer within 2 min.')
        return 1
    raise_lines = read_raise(port)
    os.makedirs('test-logs', exist_ok=True)
    path = os.path.join('test-logs', f'events-{datetime.datetime.now():%Y%m%d-%H%M%S}.log')
    with open(path, 'w') as log:
        for line in network + lines + raise_lines:
            log.write(line + '\n')
    show(lines)
    show_network(network)
    show_crashes(network)
    show_raise(raise_lines, datetime.datetime.now())
    if args.clear_crashes:
        port.write(b'\nE clear\n')
        end = time.time() + 5
        while time.time() < end:
            line = port.readline().decode(errors='replace').strip()
            if line.startswith('CRASHES CLEARED'):
                print(line)
                break
        else:
            print('The watch did not confirm that it forgot the crashes.')
    print(f'{len(lines)} entries. Raw log: {path}')
    return 0


def read_raise(port):
    """The last motion windows of Raise (RaiseWake::printWindows); none from older firmware."""
    lines = []
    try:
        port.write(b'\nr\n')
        end = time.time() + 8
        while time.time() < end:
            line = port.readline().decode(errors='replace').strip()
            if line.startswith('RAISE '):
                lines.append(line)
            if line == 'RAISE END':
                break
    except (serial.SerialException, OSError):
        pass
    return lines


def show_raise(lines, now):
    """The looks of Raise (a still wake inside the cone, with its angle to the look axis) and the PWR
    presses, with whether a look had lit the face and the two still wakes before the press.
    A "RAISE SAVED" block holds those saved at the last power-off with any, timed from that save."""
    if not lines:
        return
    base = now
    for line in lines:
        if line == 'RAISE END':
            continue
        if line.startswith('RAISE SAVED') or line.startswith('RAISE BEGIN'):
            fields = dict(item.split('=', 1) for item in line.split()[2:])
            if line.startswith('RAISE SAVED'):
                utc = int(fields['utc'])
                base = datetime.datetime.fromtimestamp(utc) if utc else None
                print('\nSaved at a power-off' + ('' if base else ' (no time: seconds before the save)'))
            else:
                base = now
                print('\nSince the last power-on')
            print(line)
            continue
        fields = dict(item.split('=', 1) for item in line.split()[1:] if '=' in item)
        ago = int(fields['ago'])
        at = f"{base - datetime.timedelta(seconds=ago):%Y-%m-%d %H:%M:%S}" if base else f'-{ago} s'
        if 'pwr' in fields:
            lit = 'lit by a look' if fields['pwr'] == 'lit' else 'NOT lit'
            print(f"{at}  PWR press, the face {lit}; before it: {still_text(fields['still'])}, "
                  f"{still_text(fields['still2'])}")
        elif 'look' in line.split():
            print(f"{at}  look: {fields['angle']} deg (reading at {fields['ms']} ms)")
        else:
            print(f"{at}  (older firmware) {line}")


def still_text(value):
    """A still wake before a PWR press, "angle/seconds before"; the seconds stop at 255 (the second
    wake) or 65535 (the last), and "255/cap" means none."""
    angle, age = (int(part) for part in value.split('/'))
    if angle == 255 and age in (255, 65535):
        return 'no still wake'
    where = 'no reading' if angle == 255 else f'{angle} deg'
    return f'still {where} {age} s before'


def show(lines):
    for line in lines:
        match = re.match(r'EVENT (\S+ \S+|no time) (.*)', line)
        if not match:
            continue
        fields = dict(item.split('=', 1) for item in match.group(2).split())
        print(f'{match.group(1)}  {words(fields)}')


if __name__ == '__main__':
    sys.exit(main())
