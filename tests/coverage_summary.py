"""Prints gcovr's summary (COVERAGE=1 sh tests/run_host_tests.sh): the files of main/ that the host tests run least, and
those that they do not contain at all, with their lengths."""

import glob
import json
import os
import sys

with open(sys.argv[1]) as file:
    files = {f['filename']: f for f in json.load(file)['files']}
tested = [f for f in files.values() if f['filename'].endswith('.cpp')]
print('\nRun by the host tests, the least first:')
for f in sorted(tested, key=lambda f: f['line_percent'])[:15]:
    print(f"  {f['line_percent']:5.1f} % of {f['line_total']:5} lines  {f['filename']}")

absent = []
for name in glob.glob('main/*.cpp'):
    if name not in files:
        with open(name) as source:
            absent.append((sum(1 for _ in source), name))
absent.sort(reverse=True)
print('In no host test (all their lines, with comments), the longest first:')
for lines, name in absent[:15]:
    print(f'  {lines:5}  {name}')
covered = sum(f['line_covered'] for f in tested)
total = sum(f['line_total'] for f in tested)
print(f'{len(tested)} files in the host tests: {covered} of {total} code lines run ({100 * covered / total:.1f} %)')
print(f'{len(absent)} files in none: {sum(lines for lines, _ in absent)} lines (tools/static_check.py and tools/soak_test.py reach them)')
