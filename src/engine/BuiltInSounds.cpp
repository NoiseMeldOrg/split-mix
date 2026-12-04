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
#include "UserSounds.h"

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

BuiltInSounds::Ir makeIr (const char* name, const void* data, int size, bool isRoom)
{
    BuiltInSounds::Ir ir;
    ir.name = name;
    ir.buffer = readWav (data, size, ir.sampleRate);
    ir.rt60Seconds = isRoom ? user::measureRingSeconds (ir.buffer, ir.sampleRate) : 0.0f;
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
    // Built-in amp voices (in exact Parameters::ampModelChoices() order).
    const auto addVoice = [this] (const char* name, const char* data, int size)
    {
        AmpVoice voice;
        voice.name = name;
        voice.json = juce::MemoryBlock (data, (size_t) size);
        ampVoices.push_back (std::move (voice));
    };
    addVoice ("Tweed combo",       SplitMixSounds::testampclean_nam,         SplitMixSounds::testampclean_namSize);
    addVoice ("Black panel clean", SplitMixSounds::ampblackpanelclean_nam,   SplitMixSounds::ampblackpanelclean_namSize);
    addVoice ("British crunch",    SplitMixSounds::ampbritishcrunch_nam,     SplitMixSounds::ampbritishcrunch_namSize);
    addVoice ("Chime top boost",   SplitMixSounds::ampchimetopboost_nam,     SplitMixSounds::ampchimetopboost_namSize);
    addVoice ("High gain stack",   SplitMixSounds::amphighgainstack_nam,     SplitMixSounds::amphighgainstack_namSize);
    addVoice ("Bass tube head",    SplitMixSounds::testampcrunch_nam,        SplitMixSounds::testampcrunch_namSize);

    // Built-in rooms (in exact Parameters::roomModelChoices() order; rt60 measured via Schroeder decay).
    rooms.push_back (makeIr ("Small studio", SplitMixSounds::roomsmallstudio_wav, SplitMixSounds::roomsmallstudio_wavSize, true));
    rooms.push_back (makeIr ("Wood room",    SplitMixSounds::roomwoodroom_wav,    SplitMixSounds::roomwoodroom_wavSize,    true));
    rooms.push_back (makeIr ("Tiled room",   SplitMixSounds::roomtiledroom_wav,   SplitMixSounds::roomtiledroom_wavSize,   true));
    rooms.push_back (makeIr ("Garage",       SplitMixSounds::roomgarage_wav,      SplitMixSounds::roomgarage_wavSize,      true));
    rooms.push_back (makeIr ("Large hall",   SplitMixSounds::roomlargehall_wav,   SplitMixSounds::roomlargehall_wavSize,   true));
    rooms.push_back (makeIr ("Stairwell",    SplitMixSounds::roomstairwell_wav,   SplitMixSounds::roomstairwell_wavSize,   true));

    // Built-in cabinets (unit-energy normalized at 48 kHz mono).
    cabs.push_back (makeIr ("1x12", SplitMixSounds::cab1x12_wav, SplitMixSounds::cab1x12_wavSize, false));
    cabs.push_back (makeIr ("2x12", SplitMixSounds::cab2x12_wav, SplitMixSounds::cab2x12_wavSize, false));
    cabs.push_back (makeIr ("4x12", SplitMixSounds::cab4x12_wav, SplitMixSounds::cab4x12_wavSize, false));

    // Precomputed trim, silence offset, and level curves (measured through the built-in 2x12 cab
    // via `SplitMixRender --dump-curves`). Baking these in eliminates ~4 seconds of synchronous
    // WaveNet calibration on first plugin load.
    static const AmpCurve precomputed[6] {
        // 0: Tweed combo
        { 5.441709f, -0.000332f,
          { 0.004119f, 0.004132f, 0.004148f, 0.004160f, 0.004168f, 0.004151f, 0.004079f, 0.003877f, 0.003394f, 0.002316f, 0.000000f, -0.004847f, -0.014847f, -0.035275f, -0.076716f, -0.160103f, -0.324868f, -0.636757f, -1.184237f, -2.058403f, -3.328453f, -5.021029f, -7.115808f, -9.556694f, -12.259584f, -15.155895f, -18.196552f },
          { 0.249100f, 0.249097f, 0.249095f, 0.249091f, 0.249086f, 0.249078f, 0.249067f, 0.249051f, 0.249028f, 0.248993f, 0.248942f, 0.248863f, 0.248740f, 0.248539f, 0.248197f, 0.247595f, 0.246528f, 0.244747f, 0.242058f, 0.238301f, 0.233396f, 0.227803f, 0.223049f, 0.220656f, 0.220262f, 0.220192f, 0.219009f } },
        // 1: Black panel clean
        { 1.294326f, -0.000754f,
          { 0.109611f, 0.109554f, 0.109403f, 0.109056f, 0.108291f, 0.106664f, 0.103281f, 0.096359f, 0.082376f, 0.054510f, -0.000015f, -0.103829f, -0.293593f, -0.621834f, -1.152888f, -1.950163f, -3.059441f, -4.501686f, -6.275273f, -8.357108f, -10.703759f, -13.258037f, -15.962658f, -18.773764f, -21.673515f, -24.665594f, -27.774111f },
          { 0.139504f, 0.139503f, 0.139502f, 0.139499f, 0.139495f, 0.139489f, 0.139477f, 0.139456f, 0.139416f, 0.139340f, 0.139190f, 0.138897f, 0.138349f, 0.137402f, 0.135938f, 0.133898f, 0.131360f, 0.128596f, 0.126010f, 0.124313f, 0.124432f, 0.127154f, 0.132683f, 0.140215f, 0.148326f, 0.156020f, 0.163225f } },
        // 2: British crunch
        { 0.294118f, 0.000188f,
          { 1.508999f, 1.506748f, 1.502312f, 1.493568f, 1.476337f, 1.442551f, 1.377033f, 1.252693f, 1.025318f, 0.632095f, -0.000153f, -0.936150f, -2.214142f, -3.840000f, -5.791693f, -8.028334f, -10.499592f, -13.154787f, -15.950005f, -18.849705f, -21.826279f, -24.864574f, -27.958750f, -31.101725f, -34.288265f, -37.522690f, -40.856277f },
          { 0.088216f, 0.088227f, 0.088244f, 0.088268f, 0.088301f, 0.088342f, 0.088387f, 0.088417f, 0.088389f, 0.088242f, 0.087915f, 0.087345f, 0.086416f, 0.085002f, 0.083171f, 0.081283f, 0.079801f, 0.079041f, 0.079078f, 0.079676f, 0.080461f, 0.081818f, 0.084648f, 0.088774f, 0.093816f, 0.096562f, 0.096254f } },
        // 3: Chime top boost
        { 0.130071f, 0.000520f,
          { 18.444784f, 17.908369f, 17.064901f, 15.878210f, 14.347898f, 12.502476f, 10.381573f, 8.028210f, 5.485813f, 2.796749f, -0.000557f, -2.873981f, -5.797367f, -8.751232f, -11.723927f, -14.708729f, -17.708637f, -20.707928f, -23.711611f, -26.724327f, -29.748169f, -32.806633f, -35.915730f, -39.089165f, -42.358189f, -45.755424f, -49.332016f },
          { -0.003816f, -0.006667f, -0.009696f, -0.012693f, -0.015248f, -0.017068f, -0.018093f, -0.018561f, -0.018886f, -0.019395f, -0.020176f, -0.021141f, -0.022223f, -0.023632f, -0.025609f, -0.028077f, -0.031186f, -0.033905f, -0.035111f, -0.036289f, -0.037605f, -0.043852f, -0.052635f, -0.061547f, -0.068289f, -0.073619f, -0.074832f } },
        // 4: High gain stack
        { 0.100115f, 0.000126f,
          { 27.019178f, 24.925627f, 22.552725f, 19.982016f, 17.281713f, 14.501471f, 11.669506f, 8.798092f, 5.892429f, 2.956299f, -0.000580f, -2.983067f, -5.977249f, -8.981304f, -11.989815f, -15.007914f, -18.020452f, -21.044247f, -24.070211f, -27.122089f, -30.169441f, -33.265057f, -36.439426f, -39.658211f, -42.932907f, -46.254280f, -49.644630f },
          { -0.010525f, -0.008700f, -0.007090f, -0.006044f, -0.005997f, -0.006559f, -0.007254f, -0.007296f, -0.006193f, -0.003781f, -0.000117f, 0.002568f, 0.004015f, 0.005170f, 0.006127f, 0.006749f, 0.007383f, 0.007505f, 0.006458f, 0.009572f, 0.011511f, 0.018201f, 0.031513f, 0.042176f, 0.047280f, 0.043445f, 0.028115f } },
        // 5: Bass tube head
        { 0.405646f, 0.002745f,
          { 1.250104f, 1.248304f, 1.244775f, 1.237806f, 1.224100f, 1.197286f, 1.145406f, 1.046922f, 0.865057f, 0.541910f, -0.000134f, -0.839070f, -2.026043f, -3.571862f, -5.454543f, -7.635613f, -10.067114f, -12.694887f, -15.465836f, -18.335104f, -21.269037f, -24.243006f, -27.237909f, -30.248577f, -33.271297f, -36.299110f, -39.367874f },
          { 0.131116f, 0.131116f, 0.131117f, 0.131122f, 0.131137f, 0.131170f, 0.131231f, 0.131314f, 0.131366f, 0.131205f, 0.130489f, 0.128815f, 0.125909f, 0.121862f, 0.117247f, 0.112924f, 0.109633f, 0.107664f, 0.106911f, 0.107074f, 0.107853f, 0.109174f, 0.111312f, 0.115175f, 0.121190f, 0.128349f, 0.132699f } },
    };
    for (size_t i = 0; i < ampVoices.size(); ++i)
        static_cast<AmpCurve&> (ampVoices[i]) = precomputed[i];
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
