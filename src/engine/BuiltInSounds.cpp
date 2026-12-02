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
    for (auto& voice : ampVoices)
    {
        auto model = loadCapture (voice.json, ampRate);
        static_cast<AmpCurve&> (voice) = measureCurve (captureRunner (*model, ampRate), captureMeasure (ampRate, &cabs[1].buffer));
    }
}

std::unique_ptr<nam::DSP> BuiltInSounds::makeAmp (int choice) const
{
    return loadCapture (ampVoice (choice).json, ampRate);
}

std::unique_ptr<nam::DSP> BuiltInSounds::loadCapture (const juce::MemoryBlock& json, double rate)
{
    registerNamModelTypes();

    const auto parsed = nlohmann::json::parse (static_cast<const char*> (json.getData()),
                                               static_cast<const char*> (json.getData()) + json.getSize());
    auto model = nam::get_dsp (parsed);
    model->Reset (rate, maxAmpBlock);
    return model;
}

void BuiltInSounds::runCapture (nam::DSP& model, float* io, int n)
{
    for (int pos = 0; pos < n; pos += maxAmpBlock)
    {
        const auto len = std::min (maxAmpBlock, n - pos);
        float* p = io + pos;
        model.process (&p, &p, len);
    }
}

AmpRunner BuiltInSounds::captureRunner (nam::DSP& model, double rate)
{
    // Starts from a clean state each time, like a capture just loaded.
    return [&model, rate] (float* io, int n) { model.Reset (rate, maxAmpBlock); runCapture (model, io, n); };
}

CurveMeasure BuiltInSounds::captureMeasure (double rate, const juce::AudioBuffer<float>* cab)
{
    CurveMeasure how;
    how.rate = rate;
    how.cab = cab;
    how.inputScaleDb = juce::Decibels::gainToDecibels (modelInputScale);
    how.trim = true;
    return how;
}

const BuiltInSounds::Ir* BuiltInSounds::cab (int choice) const
{
    if (choice >= 1 && choice <= (int) cabs.size())
        return &cabs[(size_t) (choice - 1)];
    return nullptr;
}
} // namespace splitmix
