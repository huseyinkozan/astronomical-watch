#!/usr/bin/env python3
"""Sends forms to the watch's own setup portal over Wi-Fi: a real one, one too long, damaged ones, and a firmware
upload that goes silent (1 min).

With a development build on the watch (best that of configs/checks), on USB, from a Linux computer with Wi-Fi and
NetworkManager:
    python tools/portal_test.py [--seed 1] [--seconds 30]

The computer leaves its Wi-Fi network for about 3 min and returns to it. The forms change the watch's settings: its saved
data is read first and written back at the end (tools/soak_test.py has --restore if that fails). Run it in the ESP-IDF
environment.
"""

import argparse
import http.client
import json
import os
import random
import re
import subprocess
import sys
import tempfile
import threading
import time

import soak_test

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ADDRESS = '192.168.4.1'
CONNECTION = 'watch-portal-test'


def nmcli(*arguments, check=True):
    return subprocess.run(['nmcli', *arguments], check=check, capture_output=True, text=True).stdout


def request(method, path, body=None, timeout=20):
    connection = http.client.HTTPConnection(ADDRESS, timeout=timeout)
    try:
        connection.request(method, path, body)
        answer = connection.getresponse()
        return answer.status, answer.read()
    finally:
        connection.close()


def state():
    return json.loads(request('GET', '/api/state')[1])


def damage(form, chance):
    form = bytearray(form)
    for _ in range(chance.randint(1, 6)):
        at = chance.randrange(len(form))
        kind = chance.randrange(4)
        if kind == 0:
            form[at] = chance.randrange(1, 256)
        elif kind == 1:
            del form[at:at + chance.randrange(200)]
        elif kind == 2:
            start = chance.randrange(len(form))
            form[at:at] = form[start:start + chance.randrange(300)]
        else:
            form[at:at] = chance.choice([b'%22', b'%5C', b'99999999999', b'&', b'=', b'%', b'nan'])
    return bytes(form)


def silentUpload():
    """The beginning of an image, then nothing: the watch must give it up, not wait for ever."""
    with open(os.path.join(ROOT, 'build', 'astronomical_watch.bin'), 'rb') as file:
        beginning = file.read(20000)
    connection = http.client.HTTPConnection(ADDRESS, timeout=100)
    try:
        connection.putrequest('POST', '/api/update')
        connection.putheader('Content-Length', '2000000')
        connection.endheaders(beginning)
        start = time.time()
        return connection.getresponse().status, time.time() - start
    finally:
        connection.close()


def testForms(seed, seconds):
    """Returns the names of the failed checks."""
    failed = []

    def check(name, good):
        print(f'{"good  " if good else "FAILED"} {name}', flush=True)
        if not good:
            failed.append(name)

    with open(os.path.join(ROOT, 'tests', 'portal_save_form.txt')) as file:
        # Another language restarts the watch; the old time would set its clock back. "keep": the portal stays on.
        form = re.sub(r'&(language|time|rtt)=[^&]*', '', file.read()).encode() + b'&keep=1'
    check('real form', request('POST', '/api/save', form)[0] == 200)
    time.sleep(2)
    after = state()
    check('read back', after['cities'] == [['London', 'Europe/London']] and len(after['days']) == 2 and len(after['alarms']) == 2)
    check('too long a form refused', request('POST', '/api/save', form + b'&x=' + b'A' * 9000)[0] == 413)
    chance = random.Random(seed)
    end = time.time() + seconds
    count = 0
    while time.time() < end:
        status, _ = request('POST', chance.choice(['/api/save', '/api/card']), damage(form, chance) + b'&keep=1')
        count += 1
        if status != 200:
            check(f'damaged form {count}: {status}', False)
        if count % 10 == 0:
            state()  # must stay readable JSON
    check(f'{count} damaged forms, the settings still readable', len(state()) > 50)
    status, waited = silentUpload()
    check(f'silent upload given up after {waited:.0f} s', status == 500)
    check('the portal answers afterwards', len(state()) > 50)
    return failed


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--port', default='/dev/ttyACM0')
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--seconds', type=int, default=30, help='of damaged forms')
    args = parser.parse_args()

    wifi = [line.split(':') for line in nmcli('-t', '-f', 'DEVICE,TYPE', 'device').splitlines()]
    device = next((name for name, kind in wifi if kind == 'wifi'), None)
    if device is None:
        print('This computer has no Wi-Fi')
        return 1
    active = [line.split(':') for line in nmcli('-t', '-f', 'UUID,DEVICE', 'connection', 'show', '--active').splitlines()]
    before = next((uuid for uuid, name in active if name == device), None)

    folder = tempfile.mkdtemp(prefix='watch-saved-')
    soak_test.save(args.port, folder)
    print(f'The saved data is in {folder}')
    watch = None
    failed = ['did not end']
    try:
        # Reading the data restarted the watch, so the portal is off.
        watch = soak_test.Watch(args.port)
        watch.wait(15, 'Active mode')
        watch.send('Y 4 1')
        watch.wait(3)
        watch.starts = 0
        watch.measure('start')
        watch.send('P')
        password = watch.wait(10, 'Portal password: ').split()[-1]
        name = re.search(r'AstroWatch-\w+', watch.wait(10, 'Portal on: ')).group()
        nmcli('device', 'wifi', 'rescan', 'ifname', device, check=False)
        time.sleep(3)
        # Only the watch's address goes this way: the computer keeps its other routes and names.
        nmcli('connection', 'add', 'type', 'wifi', 'ifname', device, 'con-name', CONNECTION, 'ssid', name,
              'wifi-sec.key-mgmt', 'wpa-psk', 'wifi-sec.psk', password, 'ipv4.never-default', 'yes',
              'ipv4.ignore-auto-dns', 'yes', 'ipv4.routes', f'{ADDRESS}/32', 'ipv6.method', 'disabled',
              'connection.autoconnect', 'no')
        nmcli('--wait', '40', 'connection', 'up', CONNECTION)

        # The log is read meanwhile, for crashes.
        done = threading.Event()

        def readLog():
            while not done.is_set():
                watch.wait(0.5)

        reader = threading.Thread(target=readLog)
        reader.start()
        try:
            failed = testForms(args.seed, args.seconds)
        finally:
            done.set()
            reader.join()
        watch.measure('portal on')
        watch.send('P')
        if watch.wait(15, 'Portal off') is None:
            failed.append('the portal did not stop')
        watch.wait(2)
        watch.measure('portal off')
        print(f'{len(failed)} failed checks, {watch.problems} problems, {watch.starts} restarts')
    finally:
        nmcli('connection', 'delete', CONNECTION, check=False)
        if before is not None:
            nmcli('--wait', '30', 'connection', 'up', before, check=False)
        if watch is not None:
            watch.port.close()
        soak_test.restore(args.port, folder)
    return 1 if failed or watch.problems or watch.starts else 0


if __name__ == '__main__':
    sys.exit(main())
