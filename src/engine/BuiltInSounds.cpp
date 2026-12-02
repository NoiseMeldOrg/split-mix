#include "BuiltInSounds.h"

#include <SplitMixSounds.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/linear.h"
#include "NAM/lstm.h"
#include "NAM/wavenet/model.h"
#include "json.hpp"

#include <cmath>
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

// Plays the same quiet pink-ish noise (about -18 dBFS, as a synth at Drive 0 reaches the
// capture) through a voice and returns the gain that brings its RMS level to the noise's own.
float measureOutputTrim (nam::DSP& model, float modelInputScale)
{
    constexpr int seconds = 2;
    constexpr int n = (int) BuiltInSounds::ampRate * seconds;
    std::vector<float> in ((size_t) n), out ((size_t) n);

    std::mt19937 rng (1234);
    std::normal_distribution<float> normal (0.0f, 1.0f);
    float b0 = 0, b1 = 0, b2 = 0;
    for (auto& s : in)
    {
        const auto w = normal (rng);
        b0 = 0.99765f * b0 + w * 0.0990460f;
        b1 = 0.96300f * b1 + w * 0.2965164f;
        b2 = 0.57000f * b2 + w * 1.0526913f;
        s = (b0 + b1 + b2 + w * 0.1848f) * 0.05f;
    }

    double inPower = 0;
    for (auto s : in) inPower += (double) s * s;
    for (auto& s : in) s *= modelInputScale;

    for (int pos = 0; pos < n; pos += BuiltInSounds::maxAmpBlock)
    {
        const auto len = std::min (BuiltInSounds::maxAmpBlock, n - pos);
        float* ip = in.data() + pos;
        float* op = out.data() + pos;
        model.process (&ip, &op, len);
    }

    double outPower = 0;
    for (int i = n / 4; i < n; ++i) outPower += (double) out[(size_t) i] * out[(size_t) i];
    outPower *= 4.0 / 3.0;

    model.Reset (BuiltInSounds::ampRate, BuiltInSounds::maxAmpBlock);
    return outPower > 1.0e-20 ? (float) std::sqrt (inPower / outPower) : 1.0f;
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
    ampVoices.push_back ({ "Test clean", juce::MemoryBlock (SplitMixSounds::testampclean_nam, (size_t) SplitMixSounds::testampclean_namSize) });
    ampVoices.push_back ({ "Test crunch", juce::MemoryBlock (SplitMixSounds::testampcrunch_nam, (size_t) SplitMixSounds::testampcrunch_namSize) });

    for (auto& voice : ampVoices)
    {
        auto model = loadAmp (voice.json);
        voice.outputTrim = measureOutputTrim (*model, modelInputScale);
    }

    rooms.push_back (makeIr ("Test small room", SplitMixSounds::testroomsmall_wav, SplitMixSounds::testroomsmall_wavSize, 0.5f));
    rooms.push_back (makeIr ("Test hall", SplitMixSounds::testroomhall_wav, SplitMixSounds::testroomhall_wavSize, 2.2f));

    cabs.push_back (makeIr ("1x12", SplitMixSounds::testcab1x12_wav, SplitMixSounds::testcab1x12_wavSize, 0.0f));
    cabs.push_back (makeIr ("2x12", SplitMixSounds::testcab2x12_wav, SplitMixSounds::testcab2x12_wavSize, 0.0f));
    cabs.push_back (makeIr ("4x12", SplitMixSounds::testcab4x12_wav, SplitMixSounds::testcab4x12_wavSize, 0.0f));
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
