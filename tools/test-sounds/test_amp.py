"""An in-house test amp, written for Split Mix.

It is not a copy of any real amp or product. It stands in for the built-in amp voices
until the final captures are chosen in phase 5. A neural amp capture is trained on it,
so the plugin runs the same engine it will run with the final voices.

Level convention: a sample value of 1.0 at the amp's input is the hottest the plugin
ever sends (a 0 dBFS synth with Drive at +24 dB). See kModelInputScale in src/engine.
"""

import numpy as np
from scipy import signal

RATE = 48_000
OVERSAMPLE = 4   # the amp runs at 4 x 48 kHz, so its own clipping adds no false tones (aliasing)


def _biquad_peak(f0, gain_db, q, rate=RATE):
    a = 10 ** (gain_db / 40)
    w0 = 2 * np.pi * f0 / rate
    alpha = np.sin(w0) / (2 * q)
    b = [1 + alpha * a, -2 * np.cos(w0), 1 - alpha * a]
    den = [1 + alpha / a, -2 * np.cos(w0), 1 - alpha / a]
    return np.array(b) / den[0], np.array(den) / den[0]


def _shelf(f0, gain_db, high, rate=RATE):
    a = 10 ** (gain_db / 40)
    w0 = 2 * np.pi * f0 / rate
    alpha = np.sin(w0) / 2 * np.sqrt(2)
    cw = np.cos(w0)
    sa = 2 * np.sqrt(a) * alpha
    if high:
        b = [a * ((a + 1) + (a - 1) * cw + sa), -2 * a * ((a - 1) + (a + 1) * cw), a * ((a + 1) + (a - 1) * cw - sa)]
        den = [(a + 1) - (a - 1) * cw + sa, 2 * ((a - 1) - (a + 1) * cw), (a + 1) - (a - 1) * cw - sa]
    else:
        b = [a * ((a + 1) - (a - 1) * cw + sa), 2 * a * ((a - 1) - (a + 1) * cw), a * ((a + 1) - (a - 1) * cw - sa)]
        den = [(a + 1) + (a - 1) * cw + sa, -2 * ((a - 1) + (a + 1) * cw), (a + 1) + (a - 1) * cw - sa]
    return np.array(b) / den[0], np.array(den) / den[0]


def _filt(ba, x):
    return signal.lfilter(ba[0], ba[1], x)


def _stage(x, gain, bias):
    """An asymmetric soft clipper with no DC at rest. Keep gain x bias small (about 0.2 to 0.3):
    a larger offset starves quiet signals, and the amp then gets louder faster than its input."""
    return np.tanh(gain * (x + bias)) - np.tanh(gain * bias)


VOICES = {
    # A clean amp with lots of headroom that only breaks up when pushed hard.
    "test-clean": dict(pre_gain=4.0, bias=0.05, second_gain=0.0, mid_db=3.0, bass_db=1.0, treble_db=2.0, out=0.5),
    # A mid-heavy crunch amp: two clipping stages.
    "test-crunch": dict(pre_gain=18.0, bias=0.012, second_gain=3.0, mid_db=6.0, bass_db=-2.0, treble_db=1.0, out=0.6),
}


def amp(x, voice):
    """The test amp at 48 kHz. Internally it runs at 4 x 48 kHz."""
    up = signal.resample_poly(np.asarray(x, dtype=np.float64), OVERSAMPLE, 1)
    y = _amp_at(up, voice, RATE * OVERSAMPLE)
    return signal.resample_poly(y, 1, OVERSAMPLE).astype(np.float32)


def _amp_at(x, voice, rate):
    v = VOICES[voice]
    y = _filt(signal.butter(1, 70, "highpass", fs=rate), x)          # input coupling
    y = _filt(_biquad_peak(800, v["mid_db"], 0.8, rate), y)            # pre-emphasis
    y = _stage(y, v["pre_gain"], v["bias"]) / max(1.0, np.tanh(v["pre_gain"] * 0.5))
    y = _filt(signal.butter(1, 6500, "lowpass", fs=rate), y)          # interstage
    if v["second_gain"] > 0:
        y = _stage(y, v["second_gain"], -v["bias"] / 2)
        y = _filt(signal.butter(1, 5000, "lowpass", fs=rate), y)
    y = _filt(_shelf(180, v["bass_db"], False, rate), y)              # tone stack
    y = _filt(_biquad_peak(500, -3.0, 0.7, rate), y)
    y = _filt(_shelf(2800, v["treble_db"], True, rate), y)
    return v["out"] * y
