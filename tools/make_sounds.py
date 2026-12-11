#!/usr/bin/env python3
"""
make_sounds.py - writes the sound effects of the game: sounds/*.wav
Simple retro blips (square, triangle, saw, noise). No music.

    python3 tools/make_sounds.py            (run it from the game folder)

Change a sound by editing its recipe below and run the script again, or drop
your own WAV file with the same name into sounds/.
"""
import math
import os
import random
import struct
import wave

RATE = 22050
random.seed(7)                      # same noise every time


def osc(shape, p):
    p %= 1.0
    if shape == "square":
        return 1.0 if p < 0.5 else -1.0
    if shape == "pulse":
        return 1.0 if p < 0.25 else -1.0
    if shape == "tri":
        return 4.0 * abs(p - 0.5) - 1.0
    if shape == "saw":
        return 2.0 * p - 1.0
    return math.sin(2 * math.pi * p)


def note(f0, f1, dur, shape="square", vol=0.3, decay=1.0):
    """One tone gliding from f0 to f1 Hz. decay: 0 = flat, 2 = quick fade."""
    n = int(RATE * dur)
    out, phase = [], 0.0
    for i in range(n):
        t = i / n
        phase += (f0 + (f1 - f0) * t) / RATE
        env = min(1.0, i / (RATE * 0.003))          # 3 ms attack: no click
        env *= min(1.0, (n - i) / (RATE * 0.006))   # 6 ms release: no click
        env *= (1.0 - t) ** decay
        out.append(osc(shape, phase) * env * vol)
    return out


def noise(dur, vol=0.4, decay=2.0, smooth=0.35):
    """A burst of soft noise (a one-pole low-pass keeps it from hissing)."""
    n = int(RATE * dur)
    out, y = [], 0.0
    for i in range(n):
        t = i / n
        y += smooth * (random.uniform(-1, 1) - y)
        env = min(1.0, i / (RATE * 0.002)) * min(1.0, (n - i) / (RATE * 0.006))
        out.append(y * env * vol * (1.0 - t) ** decay)
    return out


def gap(dur):
    return [0.0] * int(RATE * dur)


def mix(*parts):
    n = max(len(p) for p in parts)
    return [sum(p[i] for p in parts if i < len(p)) for i in range(n)]


def seq(*parts):
    out = []
    for p in parts:
        out += p
    return out


SOUNDS = {
    # menus and hints
    "tick":   note(1500, 1500, 0.018, "square", 0.18, 1.5),
    "select": seq(note(880, 880, 0.04, "square", 0.22, 1.0),
                  note(1320, 1320, 0.07, "square", 0.22, 1.5)),
    "hint":   note(700, 1000, 0.07, "tri", 0.40, 1.0),
    # the game
    "break":  mix(noise(0.13, 0.55, 2.0), note(220, 60, 0.10, "square", 0.22, 2.0)),
    "push":   mix(note(140, 55, 0.13, "tri", 0.55, 1.5), noise(0.05, 0.25, 2.0, 0.15)),
    "bird":   seq(note(1319, 1319, 0.07, "square", 0.24, 0.6),
                  note(1760, 1760, 0.12, "square", 0.24, 1.3)),
    "item":   seq(note(1047, 1047, 0.06, "square", 0.22, 0.4),
                  note(1319, 1319, 0.06, "square", 0.22, 0.4),
                  note(1568, 1568, 0.12, "square", 0.22, 1.6)),
    "tele":   seq(note(300, 1800, 0.12, "sine", 0.40, 0.5),
                  note(1800, 300, 0.12, "sine", 0.40, 1.2)),
    "hit":    seq(note(500, 250, 0.07, "square", 0.28, 0.8),
                  note(400, 200, 0.10, "saw", 0.24, 2.0)),
    "warn":   seq(note(1800, 1800, 0.04, "square", 0.18, 0.8), gap(0.03),
                  note(1800, 1800, 0.04, "square", 0.18, 1.0)),
    "lowtime": note(1100, 900, 0.035, "pulse", 0.22, 1.5),
    "die":    mix(note(700, 70, 0.55, "saw", 0.30, 1.3),
                  note(350, 35, 0.55, "square", 0.12, 1.3)),
    "win":    seq(note(523, 523, 0.09, "square", 0.22, 0.3), gap(0.01),
                  note(659, 659, 0.09, "square", 0.22, 0.3), gap(0.01),
                  note(784, 784, 0.09, "square", 0.22, 0.3), gap(0.01),
                  note(1047, 1047, 0.34, "square", 0.22, 1.2)),
    "over":   seq(note(392, 392, 0.20, "tri", 0.45, 0.6), gap(0.02),
                  note(330, 330, 0.20, "tri", 0.45, 0.6), gap(0.02),
                  note(262, 262, 0.20, "tri", 0.45, 0.6), gap(0.02),
                  note(131, 131, 0.50, "tri", 0.50, 1.0)),
}


def write(path, samples):
    peak = max(abs(s) for s in samples) or 1.0
    k = 0.85 / peak if peak > 0.85 else 1.0         # never clip
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(s * k * 32767)) for s in samples))
    return peak * k


def main():
    os.makedirs("sounds", exist_ok=True)
    for name, samples in SOUNDS.items():
        peak = write(os.path.join("sounds", name + ".wav"), samples)
        print("%-7s %4d ms  peak %.2f" % (name, len(samples) * 1000 // RATE, peak))


if __name__ == "__main__":
    main()
