#!/usr/bin/env python3
"""Listens to what ardour.sh exported: compare.py <folder with the .wav files>"""
import array
import os
import struct
import sys

import numpy as np

folder, rate, failed = sys.argv[1], 48000, 0


def read(name):
    b = open(os.path.join(folder, name + ".wav"), "rb").read()
    assert b[8:12] == b"WAVE"
    at, fmt, data = 12, None, None
    while at + 8 <= len(b):
        chunk, size = b[at:at + 4], struct.unpack("<I", b[at + 4:at + 8])[0]
        if chunk == b"fmt ":
            fmt = struct.unpack("<HHIIHH", b[at + 8:at + 24])
        if chunk == b"data":
            data = b[at + 8:at + 8 + size]
        at += 8 + size + (size & 1)
    assert fmt[2] == rate and fmt[5] == 32, fmt
    x = array.array("f")
    x.frombytes(data[:len(data) // 4 * 4])
    x = np.array(x, dtype=np.float64).reshape(-1, fmt[1]).T
    assert x.shape[1] >= 5.5 * rate, "only %d samples" % x.shape[1]
    return x[:, :int(5.5 * rate)]  # (the recording ends a moment later)


def check(ok, what):
    global failed
    failed += 0 if ok else 1
    print(("PASS  " if ok else "FAIL  ") + what)


def level(x, hz, at, n):
    """dBFS of a tone, n samples from a place on"""
    w = np.hanning(n)
    s = np.sum(x[at:at + n] * w * np.exp(-2j * np.pi * hz * np.arange(n) / rate))
    return 20 * np.log10(1e-9 + 2 * abs(s) / w.sum())


def clicks(x, near, reach=2400):
    """where the clicks near these places begin (the tone hardly shows in the difference from sample to sample)"""
    d = np.abs(np.diff(x))
    out = []
    for t in near:
        part = d[max(0, t - reach):t + reach]
        out.append(max(0, t - reach) + 1 + int(np.argmax(part > 0.35 * part.max())))
    return np.array(out)


dry = read("dry")
seconds = dry.shape[1] / rate
first = int(np.argmax(np.abs(np.diff(dry[0])) > 0.1))
places = clicks(dry[0], range(first, dry.shape[1] - 4800, rate // 4))
check(np.all(np.diff(places) == rate // 4) and abs(level(dry[0], 500, 60000, 4800) + 18.06) < 0.05,
      "the recording: %.1f s, a tone at %.2f dBFS and %d clicks, exactly a quarter of a second apart" % (seconds, level(dry[0], 500, 60000, 4800), len(places)))

pitch = os.path.exists(os.path.join(folder, "pitch-at-0.wav"))  # (see ardour.sh)
for name, what in (("off", "nothing switched on: the same recording upside down cancels it"),
                   ("pitch-at-0", "PITCH on at 0: the same, so the DAW lines the 120 ms up exactly"))[:2 if pitch else 1]:
    left = np.abs(read(name)).max()
    check(left == 0, "%s (%s left)" % (what, "nothing" if left == 0 else "%.2e" % left))

names = ["VOCAL", "MELODY", "MODERN", "CLASSIC", "BEATS", "SAMPLER"]
up = 500 * 2 ** (3 / 12)
for i, algorithm in enumerate(names if pitch else []):
    x = read("up-3-algorithm-%.1f" % (0.2 * i))[0]
    late = clicks(x, places[2:-2]) - places[2:-2]
    quiet = [p + 3600 for p in places[4:-3]]
    new, old = np.mean([level(x, up, p, 7200) for p in quiet]), np.mean([level(x, 500, p, 7200) for p in quiet])
    # (SAMPLER takes no notice of clicks and is rough by design. VOCAL gives a tone the level a voice would have there.)
    close = 1200 if algorithm == "SAMPLER" else 48
    check(np.abs(late).max() <= close and abs(new + 18.06) < {"VOCAL": 12, "SAMPLER": 8}.get(algorithm, 1) and old < new - 20,
          "+3 semitones with %s: the tone at %.1f Hz (%.1f dBFS, %.0f at the old pitch), the clicks %+d to %+d samples from where they were"
          % (algorithm, up, new, old, late.min(), late.max()))


def louder(x):
    """where the tone's level changes"""
    n = len(x) // 96
    p = np.array([level(x, 500, 96 * i, 96) for i in range(n)])
    out = []
    for i in range(8, n - 8):
        change = np.median(p[i:i + 8]) - np.median(p[i - 8:i])
        if abs(change) > 6 and (not out or 96 * i - out[-1] > 4800):
            out.append(96 * i)
    return out


for name, what in (("gain-automation", "PITCH off"), ("gain-automation-pitch-on", "PITCH on"))[:2 if pitch else 1]:
    at = louder(read(name)[0])
    check(len(at) == 2 and abs(at[0] - 96000) < 1500 and abs(at[1] - 192000) < 1500,
          "automation of the gain, %s: drawn at 2 and 4 s, heard at %s s" % (what, " and ".join("%.3f" % (t / rate) for t in at)))

if pitch:
    x, high = read("pitch-automation")[0], 500 * 2 ** (7 / 12)
    steps = range(48000, len(x) - 4800, 96)
    which = np.array([level(x, high, t - 960, 1920) > level(x, 500, t - 960, 1920) for t in steps])
    at = [steps[i + 1] for i in range(len(which) - 1) if which[i] != which[i + 1]]
    # a DAW sends automation either with the audio that goes in (then it is heard on time) or with the audio
    # that comes out at that moment (then PITCH, which needs to know it 120 ms ahead, is that much late)
    offsets = [(t - want) / rate for t, want in zip(at, (96000, 192000))]
    check(len(at) == 2 and all(min(abs(o), abs(o - 0.12)) < 0.03 for o in offsets),
          "automation of the pitch: drawn at 2 and 4 s, heard at %s s" % " and ".join("%.3f" % (t / rate) for t in at))

    x = read("switching")
    check(np.isfinite(x).all() and np.abs(x).max() < 1, "PITCH switched on and off while the song played: the session is fine afterwards")

print("%d failed" % failed)
sys.exit(1 if failed else 0)
