#pragma once

#include "DspHelpers.h"
#include "EngineParams.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace nam { class DSP; }
namespace dsp { template <typename T, int NCHANS, size_t A> class ResamplingContainer; }

namespace splitmix
{
// The amp layer's processor, in the order of the Amp panel: the Filter's low cut, Drive, the
// neural amp capture, Tone, Cab, then the Filter's high cut (it tames the fizz the amp makes).
// Runs in mono (one capture) or stereo (two captures).
class AmpStage
{
public:
    AmpStage();
    ~AmpStage();

    // Message thread, audio stopped. Allocates.
    void prepare (double hostRate, int maxBlock, const EngineParams& params);

    // Audio thread. `io` has two channels; on return both hold the amp sound.
    void process (juce::AudioBuffer<float>& io, int n, const EngineParams& params) noexcept;

    // Samples of delay the rate conversion adds (0 when the DAW runs at 48 kHz).
    int getLatencySamples() const noexcept { return latency; }

    // The voice playing now (a change waits for a short dip to zero).
    int getActiveVoice() const noexcept { return activeVoice; }

    // The cabinet convolution, so the engine's worker can hand it new impulse responses.
    dsp::IrMailbox& cabMailbox() noexcept { return cabBox; }

private:
    using Resampler = ::dsp::ResamplingContainer<float, 1, 12>;

    void runCapture (int channel, float* in, float* out, int n) noexcept;
    void takeNewCab() noexcept;

    double hostRate = 48000.0;
    int latency = 0;

    // [channel][voice]: every built-in voice is ready on both channels, so a switch never loads.
    std::array<std::vector<std::unique_ptr<nam::DSP>>, 2> captures;
    std::array<std::unique_ptr<Resampler>, 2> resamplers;
    std::array<std::function<void (float**, float**, int)>, 2> captureCallbacks;
    std::vector<float> scratch;

    dsp::CutFilter lowCut, highCut;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> drive;
    dsp::Tilt tone;
    juce::dsp::Convolution cab;
    dsp::IrMailbox cabBox;
    bool cabOn = true;

    // A short dip to zero hides a change of voice or of mono and stereo.
    juce::SmoothedValue<float> switchGain;
    int activeVoice = 0;
    bool activeStereo = false;
    float activeTrim = 1.0f;
};
} // namespace splitmix
