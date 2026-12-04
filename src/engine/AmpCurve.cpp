#include "AmpCurve.h"
#include "DspHelpers.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <complex>
#include <random>

namespace splitmix
{
namespace
{
float lookUp (const std::vector<float>& curve, float ampInputDb, float fallback) noexcept
{
    if (curve.empty())
        return fallback;

    const auto x = (ampInputDb - AmpCurve::curveLowDb) / AmpCurve::curveStepDb;
    if (x <= 0.0f)
        return curve.front();
    const auto i = (size_t) x;
    if (i + 1 >= curve.size())
        return curve.back();
    const auto frac = x - (float) i;
    return curve[i] + frac * (curve[i + 1] - curve[i]);
}

// Pink-ish noise with an RMS level of 1.0, the same every time.
std::vector<float> calibrationNoise (int n)
{
    std::vector<float> noise ((size_t) n);
    std::mt19937 rng (1234);
    std::normal_distribution<float> normal (0.0f, 1.0f);
    float b0 = 0, b1 = 0, b2 = 0;
    double power = 0;
    for (auto& s : noise)
    {
        const auto w = normal (rng);
        b0 = 0.99765f * b0 + w * 0.0990460f;
        b1 = 0.96300f * b1 + w * 0.2965164f;
        b2 = 0.57000f * b2 + w * 1.0526913f;
        s = b0 + b1 + b2 + w * 0.1848f;
        power += (double) s * s;
    }
    const auto g = (float) (1.0 / std::sqrt (power / n));
    for (auto& s : noise) s *= g;
    return noise;
}

// Level match listens through a K-weighting, and the amp layer may have a cabinet after the
// amp. A pushed amp makes more high harmonics, which the cabinet removes, so the level curve is
// measured the same way: power spectra weighted by the K-weighting (and the cabinet). One FFT
// per level, so it stays quick.
struct Weighting
{
    static constexpr int order = 13;
    static constexpr int size = 1 << order;

    Weighting (double rate, const juce::AudioBuffer<float>* cabIr)
    {
        dsp::KWeighting k;
        k.prepare (rate);

        std::vector<float> ir ((size_t) size * 2, 0.0f);
        if (cabIr != nullptr)
            for (int i = 0; i < std::min (size, cabIr->getNumSamples()); ++i)
                ir[(size_t) i] = cabIr->getSample (0, i);
        else
            ir[0] = 1.0f;
        fft.performRealOnlyForwardTransform (ir.data(), true);

        const auto response = [] (const dsp::Biquad& b, double w)
        {
            const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
            const auto h = ((double) b.b0 + (double) b.b1 * z1 + (double) b.b2 * z2) / (1.0 + (double) b.a1 * z1 + (double) b.a2 * z2);
            return std::norm (h);
        };

        kPower.resize ((size_t) size / 2 + 1);
        cab.resize ((size_t) size / 2 + 1);
        for (size_t bin = 0; bin <= (size_t) size / 2; ++bin)
        {
            const auto w = juce::MathConstants<double>::twoPi * (double) bin / size;
            kPower[bin] = (float) (response (k.shelf, w) * response (k.highPass, w));
            cab[bin] = { ir[2 * bin], ir[2 * bin + 1] };
        }
    }

    // The windowed spectrum of the `size` samples that end at `end`.
    std::vector<std::complex<float>> spectrum (const std::vector<float>& signal, size_t end)
    {
        std::vector<float> buf ((size_t) size * 2, 0.0f);
        const auto start = end - (size_t) size;
        for (size_t i = 0; i < (size_t) size; ++i)
            buf[i] = signal[start + i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size));
        fft.performRealOnlyForwardTransform (buf.data(), true);
        std::vector<std::complex<float>> out ((size_t) size / 2 + 1);
        for (size_t bin = 0; bin < out.size(); ++bin)
            out[bin] = { buf[2 * bin], buf[2 * bin + 1] };
        return out;
    }

    juce::dsp::FFT fft { order };
    std::vector<float> kPower;
    std::vector<std::complex<float>> cab;
};

struct LevelPoint { float gainDb; float correlation; };

// The amp at `levelDb` reaching its input: its K-weighted gain through the cabinet (dB), and how
// closely it follows the K-weighted input (correlation). The noise starts with a warm-up part
// and ends with `latency` extra samples, so the measured part lines up with the amp's delay.
LevelPoint measureLevel (const AmpRunner& run, Weighting& weighting, const std::vector<float>& noise,
                         float levelDb, int latency)
{
    const auto n = noise.size();
    std::vector<float> in (noise);
    const auto g = juce::Decibels::decibelsToGain (levelDb);
    for (auto& s : in) s *= g;

    std::vector<float> out (in);
    run (out.data(), (int) n);

    const auto x = weighting.spectrum (in, n - (size_t) latency);
    const auto y = weighting.spectrum (out, n);
    double pIn = 0, pOut = 0, cross = 0;
    for (size_t bin = 0; bin < x.size(); ++bin)
    {
        const auto k = (double) weighting.kPower[bin];
        const auto yc = std::complex<double> (y[bin]) * std::complex<double> (weighting.cab[bin]);
        const auto xc = std::complex<double> (x[bin]);
        pIn += std::norm (xc) * k;
        pOut += std::norm (yc) * k;
        cross += (xc * std::conj (yc)).real() * k;
    }

    LevelPoint p;
    p.gainDb = (float) (10.0 * std::log10 ((pOut + 1.0e-30) / (pIn + 1.0e-30)));
    p.correlation = (float) juce::jlimit (-1.0, 1.0, cross / std::sqrt (pIn * pOut + 1.0e-60));
    return p;
}
} // namespace

float AmpCurve::gainDbAt (float ampInputDb) const noexcept
{
    return lookUp (curveDb, ampInputDb, 0.0f);
}

float AmpCurve::correlationAt (float ampInputDb) const noexcept
{
    return lookUp (curveCorrelation, ampInputDb, 1.0f);
}

// The trim (a capture about as loud as the input at Drive 0, for a synth at about -18 dBFS) and
// the curve from -72 to +6 dB at the amp's input. For the built-in voices this gives the same
// numbers as phase 2's measurement: 0.3 s of noise at 48 kHz, no warm-up, no delay.
AmpCurve measureCurve (const AmpRunner& run, const CurveMeasure& how)
{
    const auto warm = (int) (how.rate * how.warmUpSeconds);
    const auto body = juce::jmax (Weighting::size, (int) (how.rate * 0.3));
    const auto noise = calibrationNoise (warm + body + juce::jmax (0, how.latency));
    Weighting weighting (how.rate, how.cab);

    const auto stop = [&how] { return how.shouldStop != nullptr && how.shouldStop(); };

    AmpCurve curve;
    auto trimDb = 0.0f;
    if (how.trim)
    {
        std::vector<float> zeros (2048, 0.0f);
        run (zeros.data(), (int) zeros.size());
        double dc = 0.0;
        for (size_t i = zeros.size() - 256; i < zeros.size(); ++i)
            dc += zeros[i];
        curve.silenceOffset = (float) (dc / 256.0);

        const auto nominal = measureLevel (run, weighting, noise, -18.0f + how.inputScaleDb, how.latency).gainDb;
        curve.outputTrim = juce::Decibels::decibelsToGain (-(nominal + how.inputScaleDb));
        trimDb = juce::Decibels::gainToDecibels (curve.outputTrim);
    }

    for (auto level = AmpCurve::curveLowDb; level <= AmpCurve::curveHighDb + 0.01f; level += AmpCurve::curveStepDb)
    {
        if (stop())
            return {};
        const auto point = measureLevel (run, weighting, noise, level, how.latency);
        curve.curveDb.push_back (how.inputScaleDb + point.gainDb + trimDb);
        curve.curveCorrelation.push_back (point.correlation);
    }
    return curve;
}
} // namespace splitmix
