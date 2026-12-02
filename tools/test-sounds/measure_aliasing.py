"""Measures the false tones (aliasing) the built-in amp adds at high Drive.

Usage:
  uv run --with numpy --with scipy --with soundfile --with matplotlib python measure_aliasing.py \
      <SplitMixRender binary> <out folder>

For each test voice and each rate (44.1 and 48 kHz) it renders a sine sweep from 20 Hz to
20 kHz through the amp alone (no cab, Drive +24 dB, Level match off), then:
  - draws a spectrogram (PNG). Harmonics rise with the sweep; aliasing shows as lines that
    fall or bend back below the harmonics.
  - computes how loud everything that is not a harmonic is, relative to the whole output,
    while the sweep is above 2 kHz (where aliasing matters). Printed and written to results.txt.
"""

import subprocess
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import soundfile as sf
from scipy import signal

SECONDS = 8.0
F0, F1 = 20.0, 20000.0
LEVEL_DB = -6.0


def sweep(rate):
    t = np.arange(int(SECONDS * rate)) / rate
    x = 10 ** (LEVEL_DB / 20) * signal.chirp(t, F0, SECONDS, F1, method="logarithmic")
    fade = int(0.02 * rate)
    x[:fade] *= np.linspace(0, 1, fade)
    x[-fade:] *= np.linspace(1, 0, fade)
    return x.astype(np.float32)


def f_at(t):
    return F0 * (F1 / F0) ** (t / SECONDS)


def non_harmonic_db(y, rate):
    """Energy that is not at a harmonic of the sweep, relative to all energy, in dB, while the
    sweep runs from 2 to 18 kHz. The sweep moves during each analysis window, so each harmonic
    is masked over the range it covers in that window."""
    nfft = 2048
    hop = nfft // 4
    f, t, z = signal.stft(y, rate, window="blackmanharris", nperseg=nfft, noverlap=nfft - hop)
    power = np.abs(z) ** 2
    bin_hz = rate / nfft
    half_window = nfft / rate / 2
    total, rest = 0.0, 0.0
    for j, tj in enumerate(t):
        if tj < half_window or tj > SECONDS - half_window:
            continue
        f0 = f_at(tj)
        if f0 < 2000 or f0 > 18000:
            continue
        lo, hi = f_at(tj - half_window), f_at(tj + half_window)
        mask = np.ones(len(f), dtype=bool)
        k = 1
        while k * lo < rate / 2:
            mask &= (f < k * lo - 6 * bin_hz) | (f > k * hi + 6 * bin_hz)
            k += 1
        mask &= f > 30
        total += power[:, j].sum()
        rest += power[mask, j].sum()
    return 10 * np.log10(rest / total + 1e-30)


TONES = (1000, 3000, 5000, 7000, 10000, 14000)


def tones(rate):
    """One second of each test tone, one after the other, with a short gap."""
    parts = []
    for f in TONES:
        t = np.arange(int(1.0 * rate)) / rate
        x = 10 ** (LEVEL_DB / 20) * np.sin(2 * np.pi * f * t)
        x[:200] *= np.linspace(0, 1, 200)
        x[-200:] *= np.linspace(1, 0, 200)
        parts += [x, np.zeros(int(0.2 * rate))]
    return np.concatenate(parts).astype(np.float32)


def tone_alias_db(y, rate):
    """For each tone: energy away from its harmonics, relative to all energy, in dB."""
    result = []
    for i, f in enumerate(TONES):
        start = int((i * 1.2 + 0.4) * rate)
        seg = y[start:start + int(0.5 * rate)]
        spec = np.abs(np.fft.rfft(seg * signal.windows.blackmanharris(len(seg)))) ** 2
        freqs = np.fft.rfftfreq(len(seg), 1 / rate)
        harmonic = np.zeros(len(freqs), dtype=bool)
        k = 1
        while k * f < rate / 2:
            harmonic |= np.abs(freqs - k * f) < 12
            k += 1
        keep = freqs > 30
        result.append(10 * np.log10(spec[keep & ~harmonic].sum() / spec[keep].sum() + 1e-30))
    return result


def main(render, out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    lines = []
    for rate in (44100, 48000):
        src = out / f"sweep-{rate}.wav"
        sf.write(src, sweep(rate), rate, subtype="FLOAT")
        for voice, name in ((0, "test-clean"), (1, "test-crunch")):
            dst = out / f"amp-{name}-{rate}.wav"
            subprocess.run([render, str(src), str(dst), "clean=0", "amp=1", "room=0", "cab=0",
                            "drive=24", "match=0", f"voice={voice}"], check=True, capture_output=True)
            y, _ = sf.read(dst)
            y = y[:, 0]
            db = non_harmonic_db(y, rate)
            lines.append(f"{name} at {rate} Hz, Drive +24 dB: everything that is not a harmonic is {db:.1f} dB "
                         f"below the whole output")
            plt.figure(figsize=(9, 4.5))
            plt.specgram(y, NFFT=2048, Fs=rate, noverlap=1536, cmap="magma", vmin=-160)
            plt.title(f"Amp alone, {name}, Drive +24 dB, {rate} Hz")
            plt.xlabel("Time (s): the sweep rises from 20 Hz to 20 kHz")
            plt.ylabel("Frequency (Hz)")
            plt.ylim(0, rate / 2)
            plt.colorbar(label="dB")
            plt.tight_layout()
            plt.savefig(out / f"aliasing-{name}-{rate}.png", dpi=110)
            plt.close()
            dst.unlink()
        src.unlink()

    # For comparison: the in-house test amp itself, which runs at 4 x 48 kHz and so adds
    # almost no aliasing. The capture should be close to this; the gap is the capture's own.
    from test_amp import amp
    x = sweep(48000)  # the capture sees the sweep at the same level: +24 dB Drive, -24 dB input scale
    for name in ("test-clean", "test-crunch"):
        ref = amp(x, name)
        lines.append(f"reference: the {name} test amp itself at 48000 Hz: {non_harmonic_db(ref, 48000):.1f} dB")
    # Steady tones: harmonics are exact, so anything else is aliasing (down to about -100 dB).
    lines.append("")
    lines.append("Steady tones at -6 dBFS, Drive +24 dB: energy that is not a harmonic, in dB below the whole output")
    lines.append("tone (Hz):                      " + "  ".join(f"{f:>6}" for f in TONES))
    for rate in (44100, 48000):
        src = out / f"tones-{rate}.wav"
        sf.write(src, tones(rate), rate, subtype="FLOAT")
        for voice, name in ((0, "test-clean"), (1, "test-crunch")):
            dst = out / f"tones-{name}-{rate}.wav"
            subprocess.run([render, str(src), str(dst), "clean=0", "amp=1", "room=0", "cab=0",
                            "drive=24", "match=0", f"voice={voice}"], check=True, capture_output=True)
            y, _ = sf.read(dst)
            values = tone_alias_db(y[:, 0], rate)
            lines.append(f"capture {name:<12} {rate} Hz: " + "  ".join(f"{v:6.1f}" for v in values))
            dst.unlink()
        src.unlink()
    x = tones(48000)
    for name in ("test-clean", "test-crunch"):
        values = tone_alias_db(amp(x, name), 48000)
        lines.append(f"test amp {name:<12} (4x): " + "  ".join(f"{v:6.1f}" for v in values))

    (out / "results.txt").write_text("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
