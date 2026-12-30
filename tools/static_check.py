#!/usr/bin/env python3
"""clang-tidy over main/ with the compile options of build/ (made by idf.py build).

    python3 tools/static_check.py

It uses the Clang of ESP-IDF (idf_tools.py install esp-clang). Each finding is a place to read, not yet an error; the
kinds left out gave only noise here.
"""

import concurrent.futures
import glob
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile

CHECKS = ('-*,clang-analyzer-*,bugprone-*,-bugprone-easily-swappable-parameters,-bugprone-narrowing-conversions,'
          '-bugprone-implicit-widening-of-multiplication-result,-bugprone-reserved-identifier,-bugprone-macro-parentheses,'
          '-bugprone-incorrect-roundings,-bugprone-integer-division,-clang-analyzer-optin.performance.Padding,'
          '-clang-analyzer-security.FloatLoopCounter')
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def clangCommand(entry, systemFolders):
    """GCC's command of a file as Clang understands it: its definitions and include folders."""
    words = shlex.split(entry['command'])
    command = ['clang++', '--target=xtensa-esp32s3-elf', '-mcpu=esp32s3', '-nostdinc', '-nostdinc++', '-std=gnu++17',
               '-Wno-everything']
    for i in range(1, len(words)):
        if words[i].startswith(('-D', '-I')):
            command.append(words[i])
        elif words[i] in ('-isystem', '-include'):
            command += words[i:i + 2]
    for folder in systemFolders:
        command += ['-isystem', folder]
    return command + ['-c', entry['file']]


def main():
    tools = glob.glob(os.path.expanduser('~/.espressif/tools/esp-clang/*/*/bin/clang-tidy'))
    if not tools:
        print('No esp-clang: idf_tools.py install esp-clang')
        return 1
    with open(os.path.join(ROOT, 'build/compile_commands.json')) as file:
        entries = [e for e in json.load(file) if e['file'].startswith(ROOT + '/main/') and e['file'].endswith('.cpp')]
    # The folders that GCC adds by itself, with the options that choose the C library.
    words = shlex.split(entries[0]['command'])
    options = [word for word in words if word.startswith(('@', '-m', '-specs', '--specs'))]
    answer = subprocess.run([words[0], *options, '-E', '-x', 'c++', '-', '-v'], input='', capture_output=True, text=True,
                            cwd=entries[0]['directory'], env={**os.environ, 'LC_ALL': 'C'}).stderr
    folders = answer.split('search starts here:\n')[-1].split('End of search list')[0].split()

    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, 'compile_commands.json'), 'w') as file:
            json.dump([{'directory': e['directory'], 'file': e['file'], 'arguments': clangCommand(e, folders)}
                       for e in entries], file)

        def check(entry):
            result = subprocess.run([tools[-1], '-p', folder, '--quiet', f'-checks={CHECKS}', f'--header-filter={ROOT}/main/',
                                     entry['file']], capture_output=True, text=True)
            return result.stdout

        with concurrent.futures.ThreadPoolExecutor(8) as pool:
            text = ''.join(pool.map(check, entries))
    findings = sorted(set(re.findall(r'^.*(?:warning|error): .*$', text, re.M)))
    for finding in findings:
        print(finding.replace(ROOT + '/', ''))
    print(f'{len(entries)} files, {len(findings)} findings')
    return 0


if __name__ == '__main__':
    sys.exit(main())
