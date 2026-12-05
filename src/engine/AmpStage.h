#pragma once

#include "AmpCurve.h"
#include "BuiltInSounds.h"
#include "DspHelpers.h"
#include "EngineParams.h"
#include "External.h"
#include "SincResampler.h"
#include "UserSounds.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace nam { class DSP; }

namespace splitmix
{
// The amp layer's processor, in the order of the Amp panel: the Filter's low cut, Drive, the amp,
// Tone, Cab, then the Filter's high cut (it tames the fizz the amp makes). The amp is a built-in
// neural capture, the user's capture file, or the user's own plugin (phase 4). Runs in mono (one
// capture, or the plugin fed and summed in mono) or stereo (two captures, or the plugin in stereo).
class AmpStage
{
public:
    AmpStage();
    ~AmpStage();

private:
    using Resampler = splitmix::dsp::RateConverter;

public:
    // One built-in amp voice (two mono captures for mono/stereo switching without loading).
    // Only the active voice lives in RAM; IrWorker builds a replacement off-thread on voice change.
    struct BuiltInVoice
    {
        BuiltInVoice();
        ~BuiltInVoice();

        int voiceIndex = 0;
        std::array<std::unique_ptr<nam::DSP>, 2> models;
    };

    // A capture file made ready for one DAW rate: a copy per side and its rate converters.
    // Both sides are ready, so mono and stereo switch without loading.
    struct UserVoice
    {
        UserVoice();
        ~UserVoice();   // in AmpStage.cpp, where NAM's and the resampler's types are complete

        std::shared_ptr<const UserCapture> capture;
        std::array<std::unique_ptr<nam::DSP>, 2> models;
        std::array<std::unique_ptr<Resampler>, 2> resamplers;
        std::array<Resampler::Callback, 2> callbacks;
        int latency = 0;
    };

    // Message thread, audio stopped. Allocates. The built-in captures are made once, on the
    // first call; later calls only redo what the sample rate changes. `cabIr`: the cabinet
    // to load (built-in or the user's cab file), or none. `capture`: the user's capture file,
    // if one is loaded. `loadBuiltInNow`: false for an uncreated Side B so zero NAM models live in RAM.
    void prepare (double hostRate, int maxBlock, const SideEngineParams& params,
                  const BuiltInSounds::Ir* cabIr, std::shared_ptr<const UserCapture> capture,
                  bool loadBuiltInNow = true);

    // Audio thread. `io` has two channels; on return both hold the amp sound. `offset`: where
    // this chunk starts in the DAW's block (for the user's plugin).
    void process (juce::AudioBuffer<float>& io, int n, const SideEngineParams& params, int offset) noexcept;

    // Audio thread: clears filters, cab convolution, resampler buffers and DC blocker state,
    // and schedules amortized neural model flushing across idle blocks (no audio-thread spike).
    void clearAudioState() noexcept;

    // Audio thread: drains ready mailboxes and amortized flush work without processing audio.
    void pollMailboxes (const SideEngineParams& params) noexcept;

    bool hasBuiltInVoice() const noexcept { return builtInActive != nullptr; }

    void setExternal (ExternalProcessor* plugin) noexcept { external = plugin; }

    // Samples of delay the amp now playing adds: a capture's rate conversion (0 when the DAW
    // runs at the capture's rate) or the user's plugin.
    int getLatencySamples (const SideEngineParams&) const noexcept;
    int getBuiltInLatency() const noexcept { return builtInLatency; }
    // Message thread only (allocates a temporary resampler if rates differ): delay a capture
    // file at `captureRate` will add at this stage's current host rate.
    int getCaptureLatencyForRate (double captureRate) const;

    // Goes up each time the amp's sound is swapped for another: a new voice, source, mono or
    // stereo (at the dip's zero), a new cabinet response, a new curve for the user's plugin.
    // The engine tells Level match, which then catches up fast. Audio thread.
    int getSwapCount() const noexcept { return swaps; }

    // The voice playing now (a change waits for a short dip to zero), and where the amp comes from.
    int getActiveVoice() const noexcept { return activeVoice; }
    Source getActiveSource() const noexcept { return activeSource; }

    // For Level match: the level curve of the amp now playing (empty when unknown), and the
    // level Drive 0 sends into it in dB (-24 for captures, 0 for the user's plugin).
    const AmpCurve& activeCurve() const noexcept;
    float activeInputScaleDb() const noexcept;

    // The cabinet convolution, so the engine's worker can hand it new impulse responses.
    dsp::IrMailbox& cabMailbox() noexcept { return cabBox; }

    // Hand-overs from the engine's worker: a built-in voice, a capture file ready for this rate,
    // and the curve measured for the user's amp plugin.
    dsp::SwapBox<std::unique_ptr<BuiltInVoice>>& builtInVoiceBox() noexcept { return builtInBox; }
    dsp::SwapBox<std::unique_ptr<UserVoice>>& userVoiceBox() noexcept { return userBox; }
    dsp::SwapBox<AmpCurve>& pluginCurveBox() noexcept { return curveBox; }

    // Worker or message thread: makes one built-in voice or a user capture file ready to play.
    std::unique_ptr<BuiltInVoice> makeBuiltInVoice (int choice) const;
    std::unique_ptr<UserVoice> makeUserVoice (std::shared_ptr<const UserCapture>) const;
    double getHostRate() const noexcept { return hostRate; }

private:
    void runCapture (int channel, float* in, float* out, int n) noexcept;
    void takeNewCab() noexcept;
    void switchNow (const SideEngineParams&) noexcept;

    double hostRate = 0.0;
    int maxBlockSize = 0;
    int builtInLatency = 0;

    // Only the active built-in voice lives in memory (2 models instead of 12); IrWorker swaps in
    // another voice off the audio thread when the user changes Built-in amp.
    std::unique_ptr<BuiltInVoice> builtInActive;
    dsp::SwapBox<std::unique_ptr<BuiltInVoice>> builtInBox;
    std::array<std::unique_ptr<Resampler>, 2> resamplers;
    std::array<Resampler::Callback, 2> captureCallbacks;
    std::vector<float> scratch, zeroBuf;

    // 5 Hz 1st-order DC blocker after the amp capture stage (Cab Off otherwise passes amp DC).
    float dcR = 0.99934f;
    std::array<float, 2> dcPrevX {}, dcPrevY {};
    float activeSilenceOffset = 0.0f;

    std::unique_ptr<UserVoice> userActive;
    dsp::SwapBox<std::unique_ptr<UserVoice>> userBox;
    AmpCurve pluginCurve;
    dsp::SwapBox<AmpCurve> curveBox;
    ExternalProcessor* external = nullptr;

    dsp::CutFilter lowCut, highCut;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> drive;
    dsp::Tilt tone;
    juce::dsp::Convolution cab;
    dsp::IrMailbox cabBox;
    bool cabOn = true;

    // A short dip to zero hides a change of voice, of source, or of mono and stereo.
    juce::SmoothedValue<float> switchGain;
    Source activeSource = Source::builtIn;
    int activeVoice = 0;
    bool activeStereo = false;
    float activeTrim = 1.0f;
    int swaps = 0;
    int flushRemaining = 0;
    int flushChannels = 1;
};
} // namespace splitmix
