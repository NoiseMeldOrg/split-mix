"""Makes the training signal and the two test amp targets, all made in house.

Usage: uv run --with numpy --with scipy --with soundfile python make_amp_training_data.py <out folder>

Writes input.wav and target-<voice>.wav (48 kHz, 24-bit, mono). The last 9 seconds are
for validation, as the trainer's data config expects.
"""

import sys
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy import signal

from test_amp import RATE, VOICES, amp

rng = np.random.default_rng(20261201)


def db(x):
    return 10 ** (x / 20)


def sweep(seconds, level_db):
    t = np.arange(int(seconds * RATE)) / RATE
    return db(level_db) * signal.chirp(t, 30, seconds, 16000, method="logarithmic")


def pink(seconds, level_db):
    n = int(seconds * RATE)
    white = rng.standard_normal(n)
    b, a = [0.049922035, -0.095993537, 0.050612699, -0.004408786], [1, -2.494956002, 2.017265875, -0.522189400]
    p = signal.lfilter(b, a, white)
    return db(level_db) * p / np.max(np.abs(p))


def saw_chord(seconds, level_db, root):
    t = np.arange(int(seconds * RATE)) / RATE
    out = np.zeros_like(t)
    for ratio in (1.0, 1.26, 1.5, 2.0):
        f = root * ratio
        out += signal.sawtooth(2 * np.pi * f * t + rng.uniform(0, 6.28))
    env = np.minimum(1, t / 0.01) * np.exp(-t * rng.uniform(0.3, 2.5))
    lp = signal.butter(2, rng.uniform(800, 8000), fs=RATE)
    out = signal.lfilter(*lp, out * env)
    return db(level_db) * out / np.max(np.abs(out))


def plucks(seconds, level_db):
    out = np.zeros(int(seconds * RATE))
    pos = 0
    while pos < len(out) - RATE // 2:
        n = min(int(rng.uniform(0.1, 0.6) * RATE), len(out) - pos)
        t = np.arange(n) / RATE
        f = 55 * 2 ** rng.uniform(0, 4)
        note = signal.square(2 * np.pi * f * t) * np.exp(-t * rng.uniform(4, 15))
        out[pos:pos + n] += note * db(rng.uniform(-12, 0))
        pos += n
    return db(level_db) * out / np.max(np.abs(out))


def silence(seconds):
    return np.zeros(int(seconds * RATE))


def build():
    parts = [silence(0.5)]
    for level in (-48, -36, -24, -12, -6, -1):
        parts += [sweep(4, level), silence(0.3)]
    for level in (-50, -40, -30, -20, -10, -3):
        parts += [pink(5, level), silence(0.3)]
    for _ in range(24):
        parts += [saw_chord(rng.uniform(1.5, 3.5), rng.uniform(-40, -1), 40 * 2 ** rng.uniform(0, 3)), silence(0.1)]
    for level in (-30, -15, -3):
        parts += [plucks(8, level), silence(0.3)]
    train = np.concatenate(parts)
    # Validation: 9 s of new material at mixed levels.
    val = np.concatenate([saw_chord(3, -20, 82.4), pink(3, -15), plucks(3, -6)])
    # The trainer wants silence just before the validation part.
    return np.concatenate([train, silence(0.5), val]).astype(np.float32)


def main(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    x = build()
    x = np.clip(x, -0.999, 0.999)
    sf.write(out / "input.wav", x, RATE, subtype="PCM_24")
    for voice in VOICES:
        y = np.clip(amp(x, voice), -0.999, 0.999)
        sf.write(out / f"target-{voice}.wav", y, RATE, subtype="PCM_24")
        print(voice, "peak", float(np.max(np.abs(y))), "seconds", len(y) / RATE)


if __name__ == "__main__":
    main(sys.argv[1])
