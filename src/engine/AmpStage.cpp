#include "AmpStage.h"
#include "BuiltInSounds.h"

#include "NAM/dsp.h"

// The resampler comes from iPlug2 by way of AudioDSPTools and expects two of iPlug2's names.
namespace iplug { inline constexpr double PI = 3.14159265358979323846; }
#ifndef DEFAULT_BLOCK_SIZE
 #define DEFAULT_BLOCK_SIZE 512
#endif
#include "ResamplingContainer/ResamplingContainer.h"

namespace splitmix
{
namespace
{
constexpr double rampSeconds = 0.03;
} // namespace

AmpStage::AmpStage() = default;
AmpStage::~AmpStage() = default;

void AmpStage::prepare (double rate, int maxBlock, const EngineParams& params)
{
    hostRate = rate;
    const auto& sounds = BuiltInSounds::get();

    for (int ch = 0; ch < 2; ++ch)
    {
        auto& set = captures[(size_t) ch];
        set.clear();
        for (int v = 0; v < sounds.numAmpVoices(); ++v)
            set.push_back (sounds.makeAmp (v));
    }

    const bool needsResampling = std::abs (hostRate - BuiltInSounds::ampRate) > 0.5;
    latency = 0;

    for (int ch = 0; ch < 2; ++ch)
    {
        captureCallbacks[(size_t) ch] = [this, ch] (float** in, float** out, int n) { runCapture (ch, in[0], out[0], n); };

        if (needsResampling)
        {
            auto r = std::make_unique<Resampler> (BuiltInSounds::ampRate);
            r->Reset (hostRate, maxBlock);
            latency = r->GetLatency();
            resamplers[(size_t) ch] = std::move (r);
        }
        else
        {
            resamplers[(size_t) ch].reset();
        }
    }

    scratch.assign ((size_t) maxBlock, 0.0f);

    const juce::dsp::ProcessSpec spec { hostRate, (juce::uint32) maxBlock, 2 };
    lowCut.prepare (spec);
    lowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowCut.setResonance (1.0f / juce::MathConstants<float>::sqrt2);
    lowCutMix.reset (hostRate, rampSeconds);
    lowCutMix.setCurrentAndTargetValue (params.lowCutHz > 20.5f ? 1.0f : 0.0f);

    drive.reset (hostRate, rampSeconds);
    drive.setCurrentAndTargetValue (dsp::dbToGain (params.driveDb) * BuiltInSounds::modelInputScale);

    tone.prepare (hostRate);

    // Load the cabinet before prepare, so it is active on the first block.
    if (auto* ir = sounds.cab (params.cab))
    {
        juce::AudioBuffer<float> copy (ir->buffer);
        cab.loadImpulseResponse (std::move (copy), ir->sampleRate, juce::dsp::Convolution::Stereo::no,
                                 juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    }
    cabOn = sounds.cab (params.cab) != nullptr;
    cab.prepare (spec);

    switchGain.reset (hostRate, rampSeconds / 2);
    switchGain.setCurrentAndTargetValue (1.0f);
    activeVoice = params.ampVoice % sounds.numAmpVoices();
    activeStereo = params.ampStereo;
    activeTrim = sounds.ampVoice (activeVoice).outputTrim;
}

void AmpStage::runCapture (int channel, float* in, float* out, int n) noexcept
{
    auto& model = *captures[(size_t) channel][(size_t) activeVoice];

    for (int pos = 0; pos < n; pos += BuiltInSounds::maxAmpBlock)
    {
        const auto len = std::min (BuiltInSounds::maxAmpBlock, n - pos);
        float* ip = in + pos;
        float* op = out + pos;
        model.process (&ip, &op, len);
    }
}

void AmpStage::takeNewCab() noexcept
{
    if (cabBox.state.load (std::memory_order_acquire) != dsp::IrMailbox::ready)
        return;

    if (cabBox.buffer.getNumSamples() > 0)
        cab.loadImpulseResponse (std::move (cabBox.buffer), cabBox.sampleRate, juce::dsp::Convolution::Stereo::no,
                                 juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);

    cabBox.state.store (dsp::IrMailbox::free, std::memory_order_release);
}

void AmpStage::process (juce::AudioBuffer<float>& io, int n, const EngineParams& params) noexcept
{
    const auto& sounds = BuiltInSounds::get();
    const auto wantedVoice = params.ampVoice % sounds.numAmpVoices();

    // A change of voice, or of mono and stereo, dips to zero first, then switches.
    const bool wantsSwitch = wantedVoice != activeVoice || params.ampStereo != activeStereo;
    if (wantsSwitch && ! switchGain.isSmoothing() && switchGain.getCurrentValue() <= 0.0f)
    {
        activeVoice = wantedVoice;
        activeStereo = params.ampStereo;
        activeTrim = sounds.ampVoice (activeVoice).outputTrim;
    }
    switchGain.setTargetValue (wantsSwitch ? 0.0f : 1.0f);

    auto* left = io.getWritePointer (0);
    auto* right = io.getWritePointer (1);

    // Mono amp: one capture hears both sides.
    if (! activeStereo)
        for (int i = 0; i < n; ++i)
            left[i] = 0.5f * (left[i] + right[i]);

    const int channels = activeStereo ? 2 : 1;

    // Low cut, mixed in and out so Off is truly off and never clicks.
    lowCutMix.setTargetValue (params.lowCutHz > 20.5f ? 1.0f : 0.0f);
    lowCut.setCutoffFrequency (dsp::safeHz (juce::jmax (20.0f, params.lowCutHz), hostRate));
    for (int i = 0; i < n; ++i)
    {
        const auto mix = lowCutMix.getNextValue();
        for (int ch = 0; ch < channels; ++ch)
        {
            auto* d = io.getWritePointer (ch);
            const auto filtered = lowCut.processSample (ch, d[i]);
            d[i] += mix * (filtered - d[i]);
        }
    }

    // Drive, then the capture.
    drive.setTargetValue (dsp::dbToGain (params.driveDb) * BuiltInSounds::modelInputScale);
    for (int i = 0; i < n; ++i)
    {
        const auto g = drive.getNextValue();
        for (int ch = 0; ch < channels; ++ch)
            io.getWritePointer (ch)[i] *= g;
    }

    for (int ch = 0; ch < channels; ++ch)
    {
        float* data = io.getWritePointer (ch);
        float* out = scratch.data();

        if (auto& r = resamplers[(size_t) ch])
            r->ProcessBlock (&data, &out, n, captureCallbacks[(size_t) ch]);
        else
            runCapture (ch, data, out, n);

        for (int i = 0; i < n; ++i)
            data[i] = out[i] * activeTrim;
    }

    if (! activeStereo)
        io.copyFrom (1, 0, io, 0, 0, n);

    for (int i = 0; i < n; ++i)
    {
        const auto g = switchGain.getNextValue();
        left[i] *= g;
        right[i] *= g;
    }

    tone.process (io, 2, n, params.ampTone);

    takeNewCab();
    cabOn = sounds.cab (params.cab) != nullptr;

    juce::dsp::AudioBlock<float> block (io.getArrayOfWritePointers(), 2, (size_t) n);
    juce::dsp::ProcessContextReplacing<float> context (block);
    context.isBypassed = ! cabOn;
    cab.process (context);
}
} // namespace splitmix
