#!/usr/bin/env python3
"""Turns a log of the guided test "raise" (tools/guided_test.py raise, test-logs/) into the test
data of tests/RaiseDetectTest.cpp: one line per accelerometer sample, "ms,x,y,z,step", where ms
is the watch's time, x y z the sensor's axes in mg and step the prompt the sample falls in:
look (a raise to look at the watch), still (a rest) or move (anything else, between the prompts
too). The data are accelerometer samples only.

    python tools/make_raise_reference.py test-logs/raise-<date>.log > tests/raise_left.csv
"""

import re
import sys


def kind(label):
    if 'look at the watch' in label:
        return 'look'
    if 'still' in label or 'Rest the forearm' in label:
        return 'still'
    return 'move'


def main():
    samples = []
    steps = []
    offset = None
    opened = None
    for line in open(sys.argv[1], errors='replace'):
        stamp = re.match(r'(\d\d):(\d\d):(\d\d\.\d+) ', line)
        if not stamp:
            continue
        host = int(stamp.group(1)) * 3600 + int(stamp.group(2)) * 60 + float(stamp.group(3))
        sample = re.match(r'\S+ ACC (\d+) (-?\d+) (-?\d+) (-?\d+)', line)
        if sample:
            ms = int(sample.group(1))
            samples.append((ms, sample.group(2), sample.group(3), sample.group(4)))
            if offset is None:
                offset = host - ms / 1000
            continue
        start = re.search(r'<step \d+ start: (.*)>', line)
        if start and offset is not None:
            opened = ((host - offset) * 1000, kind(start.group(1)))
        end = re.search(r'<step \d+ end>', line)
        if end and opened and offset is not None:
            steps.append((opened[0], (host - offset) * 1000, opened[1]))
            opened = None
    print('ms,x,y,z,step')
    for ms, x, y, z in samples:
        step = 'move'
        for first, last, name in steps:
            if first <= ms < last:
                step = name
                break
        print(f'{ms},{x},{y},{z},{step}')


if __name__ == '__main__':
    main()
