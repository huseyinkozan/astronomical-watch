#!/usr/bin/env python3
"""Guided hardware test: tells the tester what to do and checks the serial log.

Each step shows an instruction and waits until an expected log line (or a USB
disconnect/reconnect) appears. Missed steps time out and the test continues.
The full log, with host timestamps, is saved under test-logs/.

Run inside the ESP-IDF environment, which provides pyserial:
    python tools/guided_test.py off [--port /dev/ttyACM0]
"""

import argparse
import datetime
import os
import re
import sys
import threading
import time

import serial

USB_CONNECTED = '<usb connected>'
USB_DISCONNECTED = '<usb disconnected>'

ACT_STYLE = '\033[1;38;5;208m'   # bold orange: the tester must do something
WAIT_STYLE = '\033[1;36m'     # bold cyan: hands off
GREEN = '\033[32m'
RED = '\033[31m'
DIM = '\033[2m'
RESET = '\033[0m'

ACT = 'act'
WAIT = 'wait'
QUIET = 'quiet'
SEND_TIME = 'send_time'
ASK = 'ask'
SEND = 'send'
TIMED = 'timed'

RTC_LINE = re.compile(r'RTC (\d{4})-(\d\d)-(\d\d) (\d\d):(\d\d):(\d\d) UTC')

# A step is (kind, instruction, regular expression, timeout in seconds).
# kind ACT rings the terminal bell and waits without a time limit, at the tester's pace; an empty
# instruction keeps waiting without a new prompt.
# kind QUIET (shown as CHECK) passes when the pattern does NOT appear within the timeout.
# kind SEND_TIME sends the host's UTC time to the watch, then waits for the pattern.
# kind ASK asks the tester a yes/no question (a visual check) and logs the answer.
# kind SEND sends the development command in the pattern field (e.g. 'X 40 22') and goes on.
# kind TIMED asks for a movement for `timeout` seconds (a bell at the start and the end, a
# countdown) and logs '<step N start: ...>' and '<step N end>'; it fails when the pattern appears.
# Every 'RTC ... UTC' line, logged at the RTC's second tick, gets the RTC - host difference.

# The owner's language for the instructions of the tests 'raise' and 'nomotion', shown instead of the English
# ones (reading both at once is hard).
TURKISH = {
    'The board is being reset.': 'Saat yeniden başlatılıyor.',
    'Is the watch on the wrist you wear it on, as usual, with USB plugged in, and are you sitting at the '
    'desk? (Each movement starts and ends with a bell; a countdown shows.)':
        'Saat her zaman taktığın bileğinde, her zamanki gibi takılı mı, USB kablosu bağlı mı ve masada '
        'oturuyor musun? (Her hareket bir zille başlar ve bir zille biter; geri sayım görünür.)',
    'Sit, the arm hanging by your side, relaxed and still.': 'Otur, kolun yanında serbestçe sarksın, kıpırdatma.',
    'Raise the wrist and look at the watch; hold it there.': 'Bileğini kaldır ve saate bak; öyle tut.',
    'Lower the arm to your side again.': 'Kolunu yeniden yanına indir.',
    'Rest the forearm on the desk, the watch up, still.': 'Ön kolunu masaya koy, saat yukarı baksın, kıpırdatma.',
    'From the desk: lift the wrist and look at the watch.': 'Masadan bileğini kaldır ve saate bak.',
    'Put the forearm back on the desk.': 'Ön kolunu yeniden masaya koy.',
    'Type on the keyboard and use the mouse as usual.': 'Her zamanki gibi klavyede yaz ve fareyi kullan.',
    'Stand up and walk on the spot (or a few steps back and forth), arms swinging.':
        'Ayağa kalk ve yerinde (ya da birkaç adım gidip gelerek) yürü, kolların sallansın.',
    'Walking: raise the wrist and look at the watch.': 'Yürürken bileğini kaldır ve saate bak.',
    'Lower the arm and keep walking.': 'Kolunu indir ve yürümeye devam et.',
    'Stand still, the arm by your side.': 'Kıpırdamadan ayakta dur, kolun yanında.',
    'Sit down. Drink from a cup or touch your face or hair (not a look), then rest.':
        'Otur. Bardaktan iç ya da yüzüne veya saçına dokun (saate bakma), sonra dinlen.',
    'Turn the wrist palm up and palm down a few times, without looking.':
        'Saate bakmadan bileğini birkaç kez avuç yukarı, avuç aşağı çevir.',
    'Take the watch off and put it on the desk, screen up.': 'Saati çıkar ve ekranı yukarı bakacak şekilde masaya koy.',
    'Done, thank you.': 'Bitti, teşekkürler.',
    'Is the watch on the wrist you wear it on, with USB plugged in? (Each movement starts and ends with a '
    'bell; a countdown shows.)':
        'Saat her zaman taktığın bileğinde mi, USB kablosu bağlı mı? (Her hareket bir zille başlar ve bir '
        'zille biter; geri sayım görünür.)',
    'Turn the wrist slowly, without looking.': 'Saate bakmadan bileğini yavaşça çevir.',
    'Unplug the USB cable from the watch now; the movements follow.':
        'USB kablosunu şimdi saatten çıkar; ardından hareketler gelecek.',
    'Wait still, the arm by your side.': 'Kolun yanında, kıpırdamadan bekle.',
    'Plug the USB cable in again and press PWR for about 1 s.':
        'USB kablosunu yeniden tak ve PWR tuşuna yaklaşık 1 sn bas.',
    'The watch is asleep or off. Press PWR for about 1 s.': 'Saat uykuda ya da kapalı. PWR tuşuna yaklaşık 1 sn bas.',
}


def raiseSteps():
    """The guided test 'raise' (raise-to-wake design, docs/hardware.md "QMI8658"): labelled
    movements with the watch on the wrist; the watch logs its accelerometer ("a 1")."""
    fail = r'Guru Meditation|abort\(\)|Accelerometer log off'
    steps = [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (ASK, 'Is the watch on the wrist you wear it on, as usual, with USB plugged in, and are you '
         'sitting at the desk? (Each movement starts and ends with a bell; a countdown shows.)', '', 0),
        (SEND, '', 'a 1', 0),
        (WAIT, '', r'Accelerometer log on: ESP_OK', 5),
    ]
    steps.append((TIMED, 'Sit, the arm hanging by your side, relaxed and still.', fail, 10))
    for _ in range(5):
        steps.append((TIMED, 'Raise the wrist and look at the watch; hold it there.', fail, 4))
        steps.append((TIMED, 'Lower the arm to your side again.', fail, 5))
    steps.append((TIMED, 'Rest the forearm on the desk, the watch up, still.', fail, 10))
    for _ in range(4):
        steps.append((TIMED, 'From the desk: lift the wrist and look at the watch.', fail, 4))
        steps.append((TIMED, 'Put the forearm back on the desk.', fail, 5))
    steps.append((TIMED, 'Type on the keyboard and use the mouse as usual.', fail, 30))
    steps.append((TIMED, 'Stand up and walk on the spot (or a few steps back and forth), arms swinging.', fail, 30))
    for _ in range(3):
        steps.append((TIMED, 'Walking: raise the wrist and look at the watch.', fail, 4))
        steps.append((TIMED, 'Lower the arm and keep walking.', fail, 5))
    steps.append((TIMED, 'Stand still, the arm by your side.', fail, 10))
    steps.append((TIMED, 'Sit down. Drink from a cup or touch your face or hair (not a look), then rest.', fail, 20))
    steps.append((TIMED, 'Turn the wrist palm up and palm down a few times, without looking.', fail, 15))
    steps.append((TIMED, 'Take the watch off and put it on the desk, screen up.', fail, 30))
    steps.append((SEND, '', 'a 0', 0))
    steps.append((WAIT, 'Done, thank you.', r'Accelerometer log off', 5))
    return steps


TESTS = {
    # Off mode (docs/hardware.md, PWR key), build with configs/noaod: without the always-on
    # face the watch powers off when active mode ends. Software power-off returns every chip
    # and AXP rail to its power-on default, so each power-on runs the full sleep preparation.
    'off': [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (WAIT, '', r'Quiesce done: 6/6 steps OK', 10),
        (WAIT, '', r'Power-on press \(REG27\)', 10),
        (ACT, 'Press PWR briefly, once, within 10 s.', r'PWR press: active mode ends', 30),
        (WAIT, 'The watch powers off now. Keep USB plugged in.', r'Powering off', 10),
        (WAIT, '', USB_DISCONNECTED, 10),
        (QUIET, 'Do not touch for 5 min: the watch must stay off with USB plugged in (and charge).',
         USB_CONNECTED, 300),
        (QUIET, 'Tap PWR very briefly (well under half a second): the watch must stay off.',
         USB_CONNECTED, 15),
        (ACT, 'Press and hold PWR for about 1 s, then release it.', r'wake source: power-on/reset', 40),
        (WAIT, '', r'Quiesce done: 6/6 steps OK', 10),
        (WAIT, '', r'Power-on press \(REG27\) 0x15 -> 0x15', 10),
        (WAIT, '', r'PWROFF status \(REG21\)=0x02', 10),
        (WAIT, 'Waiting for the power-off.', r'Powering off', 25),
        (WAIT, '', USB_DISCONNECTED, 10),
    ],
    # Sets the RTC from the host clock and checks that it keeps time through off mode
    # (docs/hardware.md, PCF85063A section). Build with configs/noaod.
    'rtc': [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (WAIT, '', r'RTC \d{4}-', 10),
        (SEND_TIME, 'Setting the RTC from the host clock.', r'RTC set to .* ESP_OK', 10),
        (WAIT, 'The watch powers off 10 s after boot. Keep USB plugged in.', r'Powering off', 25),
        (WAIT, '', USB_DISCONNECTED, 10),
        (ACT, 'Wait about 1 min, then press PWR for about 1 s.', r'wake source: power-on/reset', 180),
        (WAIT, '', r'RTC \d{4}-.* OS 0', 10),
        (WAIT, 'Waiting for the power-off.', r'Powering off', 25),
    ],
    # Display basics (M4), build with configs/noaod. Only the screen needs watching until the
    # question comes.
    'display': [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (WAIT, 'Watch the SCREEN now (about 15 s): time with running seconds, date with UTC and '
         'battery. The question follows afterwards.', r'Display started', 20),
        (WAIT, '', r'Powering off', 30),
        (WAIT, '', USB_DISCONNECTED, 20),
        (ASK, 'Did the screen show the time with running seconds, the date with UTC and the battery?',
         '', 0),
    ],
    # Always-on face (M5): the image must stay while the ESP32 deep-sleeps, and change each minute
    # (docs/hardware.md, open question 4). Only the screen needs watching until the questions.
    'aod': [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (WAIT, 'Watch the SCREEN for about 3 minutes. After about 10 s the active face is replaced '
         'by a dim HH:MM (UTC) in large segments; it should change at each new minute and move by '
         'a few pixels. The questions follow afterwards.', r'Display started', 20),
        (WAIT, '', r'Entering deep sleep', 30),
        (QUIET, '', r'Guru Meditation|abort\(\)', 180),
        (ASK, 'Did the dim HH:MM appear and stay on the screen between the minutes?', '', 0),
        (ASK, 'Did it change at each new minute without the screen going black or flashing?', '', 0),
        (ASK, 'Did it move by a few pixels from one minute to the next?', '', 0),
        (ACT, 'Press PWR briefly to wake the watch.', r'wake source: wake: PWR key', 60),
        (WAIT, '', r'Last timer wake', 10),
        (WAIT, 'Watch the screen: the active face should come back.', r'Display started', 20),
        (ASK, 'Did the active face (time with seconds, date, battery) come back?', '', 0),
    ],
    # Reads the RTC once against the host clock (drift over hours or days). Build with
    # configs/noaod.
    'clock': [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (WAIT, '', r'RTC \d{4}-', 10),
        (WAIT, 'Waiting for the power-off.', r'Powering off', 25),
    ],
    # Motion measurement (M6, docs/hardware.md open question 3), build with configs/motionlog:
    # one accelerometer reading per always-on minute, 30 min on the desk, then 60 min worn.
    'motion': [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (WAIT, 'Put the watch on the desk, screen up, with USB plugged in. Do not touch it or the '
         'desk from now on.', r'Motion x=', 60),
        (QUIET, 'Hands off for 30 min (watch and desk).', r'Motion sample failed|Guru Meditation|abort\(\)',
         1800),
        (ACT, 'Put the watch on your wrist, then press PWR briefly.', r'Motion log: \d+', 300),
        (ACT, 'Unplug USB and wear the watch for about 60 min with normal use: sitting, typing, '
         'walking, and a while with the arm still. Then plug USB in and press PWR briefly.',
         r'wake source: wake: PWR key', 4800),
        (WAIT, '', r'Motion log: \d+', 30),
    ],
    # Motion power-off (M6), build with configs/motionquick: a check every minute, power-off
    # after 3 min without motion.
    'motioncheck': [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (WAIT, 'Leave the watch on the desk, screen up, with USB plugged in. Do not touch it.',
         r'Motion reference', 60),
        (WAIT, 'It should power off in about 4 min.', r'still for 3 checks', 300),
        (WAIT, '', r'Powering off', 30),
        (ACT, 'Pick the watch up (USB stays in) and press PWR for about 1 s. Then hold it in your '
         'hand and turn it a little every 20 s until told otherwise.',
         r'wake source: power-on/reset', 900),
        (WAIT, '', r'Motion reference', 60),
        (WAIT, '', r'change \d{2,} mg, still for 0 checks', 200),
        (QUIET, 'Keep turning it a little every 20 s for 4 min: it must stay on.', r'Powering off', 240),
        (ACT, 'Put the watch on the desk and leave it: it should power off within about 5 min.',
         r'Powering off', 400),
    ],
    # Short second half of 'motioncheck' (same build): motion keeps the watch on, then it powers
    # off on the desk. The tester is needed for about 2 min only.
    'motionhand': [
        (ACT, 'Press PWR briefly if you have not yet. Then hold the watch in your hand (USB stays in) '
         'and turn it a little every 20 s until told to put it down.', r'Motion reference', 90),
        (WAIT, '', r'change \d{2,} mg, still for 0 checks', 120),
        (ACT, 'Put the watch on the desk and leave it; you can go. It should power off within about '
         '4 min.', r'Powering off', 360),
    ],
    # Active mode (M7): display timeout, touch coordinates, pages and the PWR press.
    'active': [
        (WAIT, 'The board is being reset. Do not touch the screen.', r'wake source: power-on/reset', 20),
        (WAIT, '', r'Display timeout: active mode ends', 30),
        (ACT, 'Press PWR briefly. Then touch the screen about 1 cm from each corner, one after the '
         'other: top left, top right, bottom right, bottom left.', r'Touch at', 300),
        (WAIT, '', r'Touch at', 30),
        (WAIT, '', r'Touch at', 30),
        (WAIT, '', r'Touch at', 30),
        (WAIT, 'Do not touch: always-on should follow in about 10 s.', r'Display timeout', 30),
        (ACT, 'Press PWR briefly. Swipe left: the battery page should appear. Then swipe right: '
         'the watch face should come back.', r'Touch at', 300),
        (WAIT, '', r'Touch at', 60),
        (ASK, 'Did the battery page (Battery, percent, mV, charger state) appear, and did the watch '
         'face come back?', '', 0),
        (ACT, 'Press PWR briefly. When the face appears, tap the screen every 3-4 s.',
         r'Active mode, display timeout', 300),
        (QUIET, 'Keep tapping every 3-4 s for 20 s: the display must stay on.', r'Display timeout', 20),
        (WAIT, 'Stop tapping: always-on should follow within 10 s.', r'Display timeout', 15),
        (ACT, 'Press PWR briefly. When the face appears, press PWR briefly again.',
         r'Active mode, display timeout', 300),
        (WAIT, '', r'PWR press: active mode ends', 30),
        (ASK, 'Did the dim always-on face appear at once after the second press?', '', 0),
    ],
    # Settings page (M8), default build: every tap on a row steps its value, the values are
    # saved in NVS when active mode ends and survive off mode and deep sleep. Starts from the
    # defaults (10 s, On, Mid, 30 min) and ends with them restored.
    'settings': [
        (WAIT, 'The board is being reset. Do not touch the screen.', r'Settings: timeout', 20),
        (WAIT, '', r'Display timeout: active mode ends', 30),
        (ACT, 'Press PWR briefly. Swipe left twice to the settings page. If the screen goes dim '
         'later, press PWR and swipe back.', r'Touch at', 0),
        (ACT, 'Tap "Screen off" 10 times, slowly.', r'Setting Screen off', 0),
    ] + [(ACT, '', r'Setting Screen off', 0)] * 9 + [
        (ACT, 'Tap "Brightness" 3 times, slowly. Watch the brightness.', r'Setting Brightness', 0),
        (ACT, '', r'Setting Brightness', 0),
        (ACT, '', r'Setting Brightness', 0),
        (ACT, 'Tap "Auto off" 4 times.', r'Setting Auto off', 0),
        (ACT, '', r'Setting Auto off', 0),
        (ACT, '', r'Setting Auto off', 0),
        (ACT, '', r'Setting Auto off', 0),
        (ACT, 'Tap "Always-on" 2 times.', r'Setting Always-on', 0),
        (ACT, '', r'Setting Always-on', 0),
        (ASK, 'Did each tap change the value, and the brightness?', '', 0),
        (ACT, 'If the screen is dim: press PWR, swipe to the settings. '
         'Tap "Screen off" until it shows 5 s.', r'Setting Screen off: 5 s', 0),
        (ACT, 'Tap "Always-on" once (Off). Then do not touch.', r'Setting Always-on: Off', 0),
        (WAIT, '', r'Display timeout: active mode ends', 20),
        (WAIT, '', r'Settings saved \(\d changed\): ESP_OK', 10),
        (WAIT, 'The watch powers off now.', r'Powering off', 15),
        (ACT, 'Press PWR for about 1 s. Do not touch the screen.', r'wake source: power-on/reset', 0),
        (WAIT, '', r'Settings: timeout 5 s, always-on 0', 10),
        (WAIT, '', r'Active mode, display timeout 5 s', 20),
        (WAIT, '', r'Display timeout: active mode ends', 15),
        (WAIT, '', r'Powering off', 15),
        (ACT, 'Press PWR for about 1 s. Swipe to the settings. Tap "Screen off" once (10 s).',
         r'Setting Screen off: 10 s', 0),
        (ACT, 'Tap "Always-on" once (On). Then do not touch.', r'Setting Always-on: On', 0),
        (WAIT, '', r'Settings saved \(2 changed\): ESP_OK', 30),
        (WAIT, '', r'Entering deep sleep', 15),
        (ACT, 'Press PWR briefly.', r'Settings: timeout 10 s, always-on 1', 0),
        (WAIT, 'Do not touch.', r'Display timeout: active mode ends', 20),
    ],
    # Setup portal (M9), default build; needs a phone or a computer with Wi-Fi. The time it sets
    # is checked against the host at the next RTC line.
    'portal': [
        (WAIT, 'The board is being reset. Do not touch the screen.', r'Settings: timeout', 20),
        (ACT, 'Press PWR briefly. Swipe left three times to the Setup page and tap "Setup".',
         r'Portal on', 0),
        (ACT, 'On your phone, join the Wi-Fi network shown on the watch with the password shown. '
         'The setup page should open by itself; if not, open the address shown on the watch.',
         r'Setup page served', 0),
        (ASK, 'Did the setup page open by itself (without typing the address)?', '', 0),
        (ACT, 'On the page choose your country and city, keep "Set the watch to this time" ticked '
         'and press "Save to the watch".', r'Setup page saved', 0),
        (WAIT, '', r'RTC set from the setup page: ESP_OK', 10),
        (WAIT, '', r'Settings saved', 10),
        (WAIT, '', r'Portal off', 10),
        (ASK, 'Did the page say "Saved", and does the watch face show your local time and '
         'UTC offset (for example UTC+3)?', '', 0),
        (WAIT, 'Do not touch: always-on follows after the display timeout.', r'Entering deep sleep', 90),
        (ACT, 'Press PWR briefly. (The RTC line shows the clock error against this computer.)',
         r'RTC \d{4}-', 0),
        (ACT, 'Turn the phone\'s Wi-Fi off (its checks would keep the portal open). Swipe to the '
         'Setup page, tap "Setup" and leave the watch alone for 5 minutes.',
         r'Portal on', 0),
        (WAIT, 'The portal should close by itself after 5 minutes without requests.',
         r'Setup portal timeout', 330),
    ],
    # Panel mirroring (docs/hardware.md, Display): which MADCTL (0x36) value mirrors the picture
    # which way, and which column gap keeps it in place. The datasheet (V0.01) has MY 0x80 and
    # MX 0x40; Waveshare's Arduino CO5300 driver flips with 0x02 (horizontal) and 0x05 (vertical)
    # and a column offset of 0 instead of 22. Development build, the watch on USB in active mode
    # with "USB: stay on" (the screen stays on). Look at the watch face after each change.
    'mirror': [
        (ASK, 'Is the watch face shown (swipe to it if not), with the watch on USB?', '', 0),
        (SEND, '', 'X 40 22', 0),
        (ASK, 'Value 0x40, gap 22: is the picture mirrored LEFT-RIGHT (text reads backwards)?', '', 0),
        (ASK, 'Value 0x40, gap 22: is it UPSIDE DOWN?', '', 0),
        (ASK, 'Value 0x40, gap 22: is a corner gauge cut or a black band along an edge?', '', 0),
        (SEND, '', 'X 40 0', 0),
        (ASK, 'Value 0x40, gap 0: is a corner gauge cut or a black band along an edge?', '', 0),
        (SEND, '', 'X 80 22', 0),
        (ASK, 'Value 0x80: is the picture mirrored LEFT-RIGHT?', '', 0),
        (ASK, 'Value 0x80: is it UPSIDE DOWN?', '', 0),
        (ASK, 'Value 0x80: is a corner gauge cut or a black band along an edge?', '', 0),
        (SEND, '', 'X C0 0', 0),
        (ASK, 'Value 0xC0, gap 0: is the picture turned around (180 degrees, text upside down but not backwards)?', '', 0),
        (ASK, 'Value 0xC0, gap 0: is a corner gauge cut or a black band along an edge?', '', 0),
        (SEND, '', 'X 02 22', 0),
        (ASK, 'Value 0x02: is the picture mirrored LEFT-RIGHT?', '', 0),
        (ASK, 'Value 0x02: is it UPSIDE DOWN?', '', 0),
        (SEND, '', 'X 05 22', 0),
        (ASK, 'Value 0x05: is the picture mirrored LEFT-RIGHT?', '', 0),
        (ASK, 'Value 0x05: is it UPSIDE DOWN?', '', 0),
        (SEND, '', 'X 00 22', 0),
        (ASK, 'Value 0x00 (normal): does the face look as usual again?', '', 0),
    ],
    # The alarm's ringing (development build, USB, active mode): "R <seconds>" sets a test alarm.
    'alarm': [
        (ASK, 'Is the watch in active mode (the face shown), on USB?', '', 0),
        (SEND, '', 'R 5', 0),
        (WAIT, '', r'Alarm 0 rings', 15),
        (ASK, 'Ringing: is the time shown large, "Alarm" below it and "Tap to stop" / "Durdurmak için dokun" under it, nothing cut?', '', 0),
        (ACT, 'Tap the screen anywhere to stop the alarm.', r'Alarm 0 ended \(1\)', 0),
        (ASK, 'Did the sound stop at once and the page come back?', '', 0),
        (SEND, '', 'R 5', 0),
        (WAIT, '', r'Alarm 0 rings', 15),
        (ACT, 'Press PWR once to stop the alarm (active mode must go on).', r'Alarm 0 ended \(2\)', 0),
        (QUIET, 'Active mode goes on after the PWR press', r'active mode ends', 5),
        (ASK, 'Is the watch still in active mode, the page shown?', '', 0),
    ],
    # Reads the battery drain log; the board must not be reset, or RTC memory is cleared.
    'battery': [
        (WAIT, 'Reading the battery log.', r'Battery log: \d+ of \d+ samples', 30),
        (WAIT, '', r'Entering deep sleep', 40),
    ],
}

TESTS['raise'] = raiseSteps()


def noMotionSteps():
    """The guided test 'nomotion' (docs/hardware.md, "QMI8658", No-Motion engine): the trace "q"
    runs while the tester follows labelled movements; afterwards INT1's pulses (the engine saw the
    watch still) are compared with the steps. Development build."""
    fail = r'Guru Meditation|abort\(\)'
    moves = [(TIMED, 'Sit, the arm hanging by your side, relaxed and still.', fail, 8)]
    for _ in range(3):
        moves.append((TIMED, 'Raise the wrist and look at the watch; hold it there.', fail, 4))
        moves.append((TIMED, 'Lower the arm to your side again.', fail, 5))
    moves.append((TIMED, 'Turn the wrist slowly, without looking.', fail, 10))
    moves.append((TIMED, 'Stand up and walk on the spot (or a few steps back and forth), arms swinging.', fail, 20))
    for _ in range(3):
        moves.append((TIMED, 'Walking: raise the wrist and look at the watch.', fail, 4))
        moves.append((TIMED, 'Lower the arm and keep walking.', fail, 5))
    moves.append((TIMED, 'Stand still, the arm by your side.', fail, 8))
    moves.append((TIMED, 'Rest the forearm on the desk, the watch up, still.', fail, 8))
    for _ in range(2):
        moves.append((TIMED, 'From the desk: lift the wrist and look at the watch.', fail, 4))
        moves.append((TIMED, 'Put the forearm back on the desk.', fail, 5))
    seconds = sum(step[3] for step in moves) + 12  # the unplugging and the last wait
    steps = [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (ASK, 'Is the watch on the wrist you wear it on, with USB plugged in? (Each movement starts and ends '
         'with a bell; a countdown shows.)', '', 0),
        # Low power 21 Hz, 2/32 g (62.5 mg by the datasheet), 6 samples (about 0.3 s).
        (SEND, '', f'q 0d 02 6 {seconds}', 0),
        (WAIT, '', r'NOMO start: .*ESP_OK', 5),
    ]
    steps += moves
    steps.append((WAIT, 'Done, thank you.', r'NOMO done', 30))
    return steps


TESTS['nomotion'] = noMotionSteps()


def noMotionSleepSteps():
    """The guided test 'nomosleep' (docs/hardware.md, "QMI8658", No-Motion engine): the No-Motion
    engine armed, the ESP32 in deep sleep with EXT0 on INT1 (command "s"); each wake keeps its time
    and one reading. It runs without USB (the wakes every 0.3 s made the host's port give up); the next
    PWR wake prints the table. Development build."""
    fail = r'Guru Meditation|abort\(\)'
    moves = [(TIMED, 'Stand up and walk on the spot (or a few steps back and forth), arms swinging.', fail, 15)]
    for _ in range(2):
        moves.append((TIMED, 'Walking: raise the wrist and look at the watch.', fail, 4))
        moves.append((TIMED, 'Lower the arm and keep walking.', fail, 5))
    moves.append((TIMED, 'Sit, the arm hanging by your side, relaxed and still.', fail, 6))
    moves.append((TIMED, 'Raise the wrist and look at the watch; hold it there.', fail, 4))
    moves.append((TIMED, 'Lower the arm to your side again.', fail, 5))
    moves.append((TIMED, 'Turn the wrist slowly, without looking.', fail, 8))
    seconds = sum(step[3] for step in moves) + 12  # the unplugging and the last wait
    steps = [
        (WAIT, 'The board is being reset.', r'wake source: power-on/reset', 20),
        (ASK, 'Is the watch on the wrist you wear it on, with USB plugged in? (Each movement starts and ends '
         'with a bell; a countdown shows.)', '', 0),
        (SEND, '', f's {seconds}', 0),
        (WAIT, '', r'NOSLEEP start: .*ESP_OK', 10),
        (TIMED, 'Unplug the USB cable from the watch now; the movements follow.', fail, 6),
    ]
    steps += moves
    steps.append((TIMED, 'Wait still, the arm by your side.', fail, 6))
    steps.append((ACT, 'Plug the USB cable in again and press PWR for about 1 s.', r'NOSLEEP wakes', 0))
    steps.append((WAIT, 'Done, thank you.', r'NOSLEEP done', 10))
    return steps


TESTS['nomosleep'] = noMotionSleepSteps()

NO_RESET_TESTS = {'battery', 'motionhand', 'mirror'}


def printInstruction(kind, instruction):
    """Shows the Turkish instruction alone when it has one, else the English one; the log keeps
    the English."""
    turkish = TURKISH.get(instruction)
    style = ACT_STYLE
    bell = '\a'
    if kind in ( ACT, TIMED ):
        label = 'YAP' if turkish else 'ACTION'
    elif kind == QUIET:
        label = 'KONTROL' if turkish else 'CHECK'
    elif kind == ASK:
        label = 'SORU (e/h)' if turkish else 'QUESTION'
    else:
        label = 'BEKLE - dokunma' if turkish else 'WAIT - do not touch'
        style = WAIT_STYLE
        bell = ''
    print(f'\n{bell}{style}{label}: {turkish or instruction}{RESET}')


class SerialReader(threading.Thread):
    """Reads the port, survives USB re-enumeration and records every line."""

    def __init__(self, port, logFile):
        super().__init__(daemon=True)
        self.port = port
        self.logFile = logFile
        self.lines = []
        self.lock = threading.Lock()
        self.stopped = False
        self.serial = None
        self.resetRequested = False

    def emit(self, line):
        now = datetime.datetime.now(datetime.timezone.utc)
        stamp = now.astimezone().strftime('%H:%M:%S.%f')[:-3]
        match = RTC_LINE.search(line)
        if match:
            rtc = datetime.datetime(*map(int, match.groups()), tzinfo=datetime.timezone.utc)
            line += f' [RTC - host: {(rtc - now).total_seconds():+.3f} s]'
        self.logFile.write(f'{stamp} {line}\n')
        self.logFile.flush()
        with self.lock:
            self.lines.append(line)
        if line.startswith('<') or re.search(r'\b(main|sleep|rtc):', line):
            print(f'{DIM}    {line}{RESET}')

    def run(self):
        pending = ''
        while not self.stopped:
            try:
                if self.serial is None:
                    self.serial = serial.Serial(self.port, 115200, timeout=0.1)
                    self.emit(USB_CONNECTED)
                if self.resetRequested:
                    self.resetRequested = False
                    self.serial.dtr = False
                    self.serial.rts = True
                    time.sleep(0.1)
                    self.serial.rts = False
                # Return as soon as anything arrives: a full read waits for the 0.1 s timeout,
                # which would delay the host timestamps of the RTC lines.
                data = self.serial.read(self.serial.in_waiting or 1)
                if data:
                    pending += data.decode(errors='replace')
                    while '\n' in pending:
                        line, pending = pending.split('\n', 1)
                        self.emit(line.rstrip('\r'))
            except (serial.SerialException, OSError):
                if self.serial is not None:
                    try:
                        self.serial.close()
                    except OSError:
                        pass
                    self.serial = None
                    pending = ''
                    self.emit(USB_DISCONNECTED)
                time.sleep(0.05)


def sendTime(reader):
    """Sends second S at S + 0.48 s: the watch polls every 20 ms and its RTC ticks 0.508 s after
    it is set, so the RTC's next second lands on the host's."""
    now = time.time()
    target = int(now) + 0.48
    if target <= now:
        target += 1
    time.sleep(target - now)
    second = datetime.datetime.fromtimestamp(int(target), datetime.timezone.utc)
    if reader.serial is not None:
        reader.serial.write(f'T {second:%Y-%m-%d %H:%M:%S}\n'.encode())


def runSteps(reader, steps):
    results = []
    cursor = 0
    for index, (kind, instruction, pattern, timeout) in enumerate(steps, start=1):
        if instruction:
            printInstruction(kind, instruction)
        if kind == ASK:
            answer = input('    y/n: ').strip().lower()
            # 'e' (evet) counts as yes too.
            passed = answer.startswith('y') or answer.startswith('e')
            reader.emit(f'<answer: {answer or "-"}: {instruction}>')
            mark = f'{GREEN}YES{RESET}' if passed else f'{RED}NO{RESET}'
            print(f'    [{index:2}] {mark}')
            results.append((index, instruction, passed))
            continue
        if kind == TIMED:
            reader.emit(f'<step {index} start: {instruction}>')
            failure = re.compile(pattern)
            start = time.time()
            failed = False
            with reader.lock:
                seen = len(reader.lines)
            while time.time() - start < timeout and not failed:
                print(f'\r    {timeout - int(time.time() - start):3d} s ', end='', flush=True)
                with reader.lock:
                    lines = reader.lines[seen:]
                    seen = len(reader.lines)
                failed = any(failure.search(line) for line in lines)
                time.sleep(0.1)
            reader.emit(f'<step {index} end>')
            mark = f'{RED}FAILED{RESET}' if failed else f'{GREEN}OK{RESET}'
            print(f'\r\a    [{index:2}] {mark}       ')
            results.append((index, instruction, not failed))
            continue
        if kind == SEND:
            if reader.serial is not None:
                reader.serial.write(f'{pattern}\n'.encode())
            reader.emit(f'<sent: {pattern}>')
            time.sleep(1.5)
            continue
        if kind == SEND_TIME:
            sendTime(reader)
        regex = re.compile(re.escape(pattern) if pattern.startswith('<') else pattern)
        start = time.time()
        matched = False
        while kind == ACT or time.time() - start < timeout:
            with reader.lock:
                lines = reader.lines[cursor:]
            for offset, line in enumerate(lines):
                if regex.search(line):
                    cursor += offset + 1
                    matched = True
                    break
            if matched:
                break
            time.sleep(0.05)
        elapsed = time.time() - start
        if kind == QUIET:
            passed = not matched
            mark = f'{GREEN}OK{RESET}' if passed else f'{RED}UNEXPECTED{RESET}'
            print(f'    [{index:2}] {mark} no {pattern} ({elapsed:.1f} s)')
        else:
            passed = matched
            mark = f'{GREEN}OK{RESET}' if passed else f'{RED}TIMEOUT{RESET}'
            print(f'    [{index:2}] {mark} {pattern} ({elapsed:.1f} s)')
        results.append((index, pattern, passed))
    return results


def waitForBoard(reader):
    """A sleeping or switched-off watch has no USB port: ask for a press before the reset."""
    time.sleep(1.5)
    if reader.serial is not None:
        return True
    printInstruction(ACT, 'The watch is asleep or off. Press PWR for about 1 s.')
    while reader.serial is None:
        time.sleep(0.05)
    return reader.serial is not None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('test', choices=sorted(TESTS))
    parser.add_argument('--port', default='/dev/ttyACM0')
    parser.add_argument('--no-reset', action='store_true', help='do not reset the board at the start')
    args = parser.parse_args()

    os.makedirs('test-logs', exist_ok=True)
    logPath = os.path.join('test-logs', f'{args.test}-{datetime.datetime.now():%Y%m%d-%H%M%S}.log')
    print(f'Test {args.test}: {ACT_STYLE}YAP / ACTION{RESET} = şimdi yap (zil), '
          f'{WAIT_STYLE}BEKLE / WAIT{RESET} = dokunma.')
    input('Hazır olunca Enter\'a bas...')
    with open(logPath, 'w') as logFile:
        reader = SerialReader(args.port, logFile)
        reader.resetRequested = not args.no_reset and args.test not in NO_RESET_TESTS
        reader.start()
        try:
            if waitForBoard(reader):
                results = runSteps(reader, TESTS[args.test])
            else:
                print(f'{RED}No USB connection; check the cable and the port.{RESET}')
                results = []
        except KeyboardInterrupt:
            print('\nInterrupted.')
            results = []
        reader.stopped = True
        time.sleep(0.2)

    passed = sum(1 for result in results if result[2])
    print(f'\n{passed}/{len(results)} steps passed. Log: {logPath}')
    return 0 if results and passed == len(results) else 1


if __name__ == '__main__':
    sys.exit(main())
