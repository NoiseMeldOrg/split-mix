#include "BuiltInSounds.h"

#include <SplitMixSounds.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/linear.h"
#include "NAM/lstm.h"
#include "NAM/wavenet/model.h"
#include "json.hpp"

#include "DspHelpers.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <complex>
#include <random>

namespace splitmix
{
namespace
{
juce::AudioBuffer<float> readWav (const void* data, int size, double& rateOut)
{
    juce::WavAudioFormat wav;
    auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false);
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (stream.release(), true));
    jassert (reader != nullptr);

    juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buffer, 0, (int) reader->lengthInSamples, 0, true, true);
    rateOut = reader->sampleRate;
    return buffer;
}

BuiltInSounds::Ir makeIr (const char* name, const void* data, int size, float rt60)
{
    BuiltInSounds::Ir ir;
    ir.name = name;
    ir.buffer = readWav (data, size, ir.sampleRate);
    ir.rt60Seconds = rt60;
    return ir;
}

// NAM's model types register themselves from static objects in their own source files.
// The plugin's code sits in a static library, and a linker keeps a file from a static
// library only when something uses it, so in the plugin those registrations can be lost.
// Registering the types here, when they are missing, uses them and so keeps them.
void registerNamModelTypes()
{
    auto& registry = nam::ConfigParserRegistry::instance();
    if (! registry.has ("WaveNet")) registry.registerParser ("WaveNet", nam::wavenet::create_config);
    if (! registry.has ("LSTM"))    registry.registerParser ("LSTM", nam::lstm::create_config);
    if (! registry.has ("Linear"))  registry.registerParser ("Linear", nam::linear::create_config);
}

std::unique_ptr<nam::DSP> loadAmp (const juce::MemoryBlock& json)
{
    registerNamModelTypes();

    const auto parsed = nlohmann::json::parse (static_cast<const char*> (json.getData()),
                                               static_cast<const char*> (json.getData()) + json.getSize());
    auto model = nam::get_dsp (parsed);
    model->Reset (BuiltInSounds::ampRate, BuiltInSounds::maxAmpBlock);
    return model;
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

// Level match listens through a K-weighting, and the amp layer has a cabinet after the
// capture. A pushed amp makes more high harmonics, which the cabinet removes, so the level
// curve is measured the same way: power spectra weighted by the K-weighting (and, for the
// output, the default 2x12 cabinet). Done with one FFT per level, so start-up stays quick.
struct Weighting
{
    static constexpr int order = 13;
    static constexpr int size = 1 << order;

    explicit Weighting (const juce::AudioBuffer<float>& cabIr)
    {
        dsp::KWeighting k;
        k.prepare (BuiltInSounds::ampRate);

        std::vector<float> ir ((size_t) size * 2, 0.0f);
        for (int i = 0; i < std::min (size, cabIr.getNumSamples()); ++i)
            ir[(size_t) i] = cabIr.getSample (0, i);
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

    // The windowed spectrum of the last `size` samples.
    std::vector<std::complex<float>> spectrum (const std::vector<float>& signal)
    {
        std::vector<float> buf ((size_t) size * 2, 0.0f);
        const auto start = signal.size() - (size_t) size;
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

// The amp layer at `levelDb` reaching the capture's input: its K-weighted gain through the
// cabinet (dB), and how closely it follows the K-weighted input (correlation).
LevelPoint measureLevel (nam::DSP& model, Weighting& weighting, const std::vector<float>& noise, float levelDb)
{
    const auto n = (int) noise.size();
    std::vector<float> in (noise), out ((size_t) n);
    const auto g = juce::Decibels::decibelsToGain (levelDb);
    for (auto& s : in) s *= g;

    model.Reset (BuiltInSounds::ampRate, BuiltInSounds::maxAmpBlock);
    std::vector<float> work (in);
    for (int pos = 0; pos < n; pos += BuiltInSounds::maxAmpBlock)
    {
        const auto len = std::min (BuiltInSounds::maxAmpBlock, n - pos);
        float* ip = work.data() + pos;
        float* op = out.data() + pos;
        model.process (&ip, &op, len);
    }

    const auto x = weighting.spectrum (in);
    const auto y = weighting.spectrum (out);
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

// Measures a voice's trim (the amp layer, through the default cabinet, about as loud as the
// input at Drive 0, for a synth at about -18 dBFS) and its level curve from -72 to +6 dB at
// the capture's input.
void calibrate (BuiltInSounds::AmpVoice& voice, nam::DSP& model, Weighting& weighting)
{
    const auto noise = calibrationNoise ((int) (BuiltInSounds::ampRate * 0.3));
    const auto scaleDb = juce::Decibels::gainToDecibels (BuiltInSounds::modelInputScale);

    const auto nominal = measureLevel (model, weighting, noise, -18.0f + scaleDb).gainDb;
    voice.outputTrim = juce::Decibels::decibelsToGain (-(nominal + scaleDb));
    const auto trimDb = juce::Decibels::gainToDecibels (voice.outputTrim);

    voice.curveDb.clear();
    voice.curveCorrelation.clear();
    for (auto level = BuiltInSounds::AmpVoice::curveLowDb; level <= 6.01f; level += BuiltInSounds::AmpVoice::curveStepDb)
    {
        const auto point = measureLevel (model, weighting, noise, level);
        voice.curveDb.push_back (scaleDb + point.gainDb + trimDb);
        voice.curveCorrelation.push_back (point.correlation);
    }

    model.Reset (BuiltInSounds::ampRate, BuiltInSounds::maxAmpBlock);
}
} // namespace

const BuiltInSounds& BuiltInSounds::get()
{
    static const BuiltInSounds sounds;
    return sounds;
}

BuiltInSounds::BuiltInSounds()
{
    // Amp voices: test captures made in house. The six DAW choices take them in turn.
    const auto addVoice = [this] (const char* name, const char* data, int size)
    {
        AmpVoice voice;
        voice.name = name;
        voice.json = juce::MemoryBlock (data, (size_t) size);
        ampVoices.push_back (std::move (voice));
    };
    addVoice ("Test clean", SplitMixSounds::testampclean_nam, SplitMixSounds::testampclean_namSize);
    addVoice ("Test crunch", SplitMixSounds::testampcrunch_nam, SplitMixSounds::testampcrunch_namSize);

    rooms.push_back (makeIr ("Test small room", SplitMixSounds::testroomsmall_wav, SplitMixSounds::testroomsmall_wavSize, 0.5f));
    rooms.push_back (makeIr ("Test hall", SplitMixSounds::testroomhall_wav, SplitMixSounds::testroomhall_wavSize, 2.2f));

    cabs.push_back (makeIr ("1x12", SplitMixSounds::testcab1x12_wav, SplitMixSounds::testcab1x12_wavSize, 0.0f));
    cabs.push_back (makeIr ("2x12", SplitMixSounds::testcab2x12_wav, SplitMixSounds::testcab2x12_wavSize, 0.0f));
    cabs.push_back (makeIr ("4x12", SplitMixSounds::testcab4x12_wav, SplitMixSounds::testcab4x12_wavSize, 0.0f));

    // Each voice's trim and level curve, measured through the default cabinet (2x12).
    Weighting weighting (cabs[1].buffer);
    for (auto& voice : ampVoices)
    {
        auto model = loadAmp (voice.json);
        calibrate (voice, *model, weighting);
    }
}

namespace
{
float lookUp (const std::vector<float>& curve, float captureInputDb, float fallback) noexcept
{
    if (curve.empty())
        return fallback;

    const auto x = (captureInputDb - BuiltInSounds::AmpVoice::curveLowDb) / BuiltInSounds::AmpVoice::curveStepDb;
    if (x <= 0.0f)
        return curve.front();
    const auto i = (size_t) x;
    if (i + 1 >= curve.size())
        return curve.back();
    const auto frac = x - (float) i;
    return curve[i] + frac * (curve[i + 1] - curve[i]);
}
} // namespace

float BuiltInSounds::AmpVoice::gainDbAt (float captureInputDb) const noexcept
{
    return lookUp (curveDb, captureInputDb, 0.0f);
}

float BuiltInSounds::AmpVoice::correlationAt (float captureInputDb) const noexcept
{
    return lookUp (curveCorrelation, captureInputDb, 1.0f);
}

std::unique_ptr<nam::DSP> BuiltInSounds::makeAmp (int choice) const
{
    return loadAmp (ampVoice (choice).json);
}

const BuiltInSounds::Ir* BuiltInSounds::cab (int choice) const
{
    if (choice >= 1 && choice <= (int) cabs.size())
        return &cabs[(size_t) (choice - 1)];
    return nullptr;
}
} // namespace splitmix
