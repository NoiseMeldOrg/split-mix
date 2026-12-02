"""Makes the test rooms and cabinets, all made in house from code. No recording is used.

Usage: uv run --with numpy --with scipy --with soundfile python make_test_irs.py <out folder>

Rooms: stereo, 48 kHz. A short direct sound, early reflections, then a decaying,
decorrelated noise tail whose high end dies faster than its low end.
Cabinets: mono, 48 kHz, 40 ms. A speaker-like response: a low resonance, a presence
bump, a steep high roll-off, and comb notches from several speakers.
"""

import sys
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy import signal

RATE = 48_000
rng = np.random.default_rng(20261201)


def room(rt60, early_ms, n_early, width):
    n = int(RATE * rt60 * 1.4)
    t = np.arange(n) / RATE
    ir = np.zeros((n, 2))
    ir[0, :] = 0.6                                                   # direct sound, both sides
    for _ in range(n_early):                                         # early reflections
        pos = int(rng.uniform(*early_ms) / 1000 * RATE)
        ir[pos, rng.integers(0, 2)] += rng.uniform(-0.5, 0.5)
    onset = int(early_ms[0] / 1000 * RATE)
    for lo, hi, rt_scale in ((20, 500, 1.15), (500, 4000, 1.0), (4000, 20000, 0.55)):
        decay = np.exp(-6.91 * t / (rt60 * rt_scale))
        band = signal.butter(2, [lo, min(hi, RATE / 2 - 100)], "bandpass", fs=RATE, output="sos")
        for ch in range(2):
            noise = signal.sosfilt(band, rng.standard_normal(n))
            fade_in = np.clip((np.arange(n) - onset) / (0.02 * RATE), 0, 1)
            ir[:, ch] += 0.25 * noise * decay * fade_in
    mid, side = (ir[:, 0] + ir[:, 1]) / 2, (ir[:, 0] - ir[:, 1]) / 2 * width
    ir = np.stack([mid + side, mid - side], axis=1)
    fade = np.ones(n)
    fade[-int(0.05 * RATE):] = np.linspace(1, 0, int(0.05 * RATE))
    ir *= fade[:, None]
    return ir / np.sqrt(np.sum(ir ** 2) / 2)


def peak(f0, gain_db, q):
    a = 10 ** (gain_db / 40)
    w0 = 2 * np.pi * f0 / RATE
    alpha = np.sin(w0) / (2 * q)
    b = np.array([1 + alpha * a, -2 * np.cos(w0), 1 - alpha * a])
    d = np.array([1 + alpha / a, -2 * np.cos(w0), 1 - alpha / a])
    return b / d[0], d / d[0]


def cab(low_hz, low_q, top_hz, offsets_ms):
    n = int(0.04 * RATE)
    x = np.zeros(n)
    for i, off in enumerate(offsets_ms):                             # one impulse per speaker
        x[int(off / 1000 * RATE)] += 1.0 / len(offsets_ms) * (1 if i % 2 == 0 else 0.9)
    hp = signal.butter(2, low_hz, "highpass", fs=RATE, output="sos")
    x = signal.sosfilt(hp, x)
    x = signal.lfilter(*peak(low_hz * 1.1, 5.0, low_q), x)          # cabinet thump
    x = signal.lfilter(*peak(1300, -4.0, 1.2), x)                    # cone dip
    x = signal.lfilter(*peak(2600, 4.0, 1.5), x)                     # presence
    lp = signal.butter(4, top_hz, "lowpass", fs=RATE, output="sos")
    x = signal.sosfilt(lp, x)
    window = np.ones(n)
    window[-int(0.01 * RATE):] = np.hanning(2 * int(0.01 * RATE))[int(0.01 * RATE):]
    x *= window
    return x / np.sqrt(np.sum(x ** 2))


def main(out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    rooms = {
        "test-room-small": room(0.5, (1.5, 18), 10, 0.8),
        "test-room-hall": room(2.2, (8, 70), 16, 1.0),
    }
    for name, ir in rooms.items():
        sf.write(out / f"{name}.wav", ir.astype(np.float32), RATE, subtype="PCM_24")
        print(name, ir.shape[0] / RATE, "s")
    cabs = {
        "test-cab-1x12": cab(95, 1.2, 5200, [0.0]),
        "test-cab-2x12": cab(85, 1.5, 4900, [0.0, 0.31]),
        "test-cab-4x12": cab(75, 2.0, 4500, [0.0, 0.22, 0.41, 0.63]),
    }
    for name, ir in cabs.items():
        sf.write(out / f"{name}.wav", ir.astype(np.float32), RATE, subtype="PCM_24")
        print(name, "peak", float(np.max(np.abs(ir))))


if __name__ == "__main__":
    main(sys.argv[1])
