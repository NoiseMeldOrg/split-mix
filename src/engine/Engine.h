#pragma once

#include "AmpStage.h"
#include "EngineParams.h"
#include "LevelMatch.h"
#include "RoomStage.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <vector>

namespace splitmix
{
// Split Mix's sound: Clean, Amp and Room from one input, mixed by the bars.
//
//   in -> Input -+-- (wait for the amp) ------------------------------------------------ Clean
//                +-- Filter low cut -> Drive -> amp -> Tone -> Cab -> Filter high cut --- Amp
//                       room feed: the amp before its bar (+ clean if asked; clean alone if the amp is off)
//                       -> Distance -> room -> Tone -> Filter ---------------------------- Room
//   each layer -> Flip -> Width -> Pan -> bar, Mute, Solo -> sum -> Level match -> Output
//
// prepare() runs on the message thread with audio stopped. process() runs on the audio
// thread and never allocates, locks, or touches files.
class Engine
{
public:
    static constexpr int maxChunk = 1024;
    static constexpr double rampSeconds = 0.03;

    Engine();
    ~Engine();

    void prepare (double sampleRate, int numInputChannels, int numOutputChannels, const EngineParams& params);
    void release();

    // in: numInputChannels pointers. out: numOutputChannels pointers. extra[k]: two pointers
    // for layer k's extra output, or nullptr when that output is off. In place is allowed.
    void process (const float* const* in, float* const* out,
                  const std::array<float* const*, numLayers>& extra,
                  int numSamples, const EngineParams& params) noexcept;

    int getLatencySamples() const noexcept { return amp.getLatencySamples(); }
    float getLevelMatchDb() const noexcept { return levelMatch.getLastGainDb(); }

    // For the meters: the loudest sample of each channel since the last call, as plain gain.
    // The input is measured after the Input trim, the output after everything.
    // Called from the screen's timer. The audio thread only writes four atomics per block.
    std::array<float, 2> takePeaks (bool output) noexcept;

    // For the live part of each mix bar: the loudest sample of each layer since the last call,
    // before its bar (after Flip, Width and Pan). A switched-off panel's layer is silent.
    std::array<float, numLayers> takeLayerPeaks() noexcept;

    // For the display across the top. The audio thread writes the newest samples of four lines
    // into a ring, with no lock: Clean, Amp and Room as each is heard in the mix (after its bar,
    // Mute, Solo, Level match and Output; silent while bypassed), and the output, all in mono.
    static constexpr int scopeLines = 4;
    static constexpr int scopeSize = 8192;    // a power of two; 170 ms at 48 kHz

    // Copies the newest `count` samples of each line into dest[line][0 .. count). Returns how many
    // samples were ever written, so the reader can tell how many are new since its last call.
    // The screen may catch a sample while it is written; on a scope that is at most one pixel.
    juce::uint32 readScope (const std::array<float*, scopeLines>& dest, int count) const noexcept;
    double getSampleRate() const noexcept { return rate; }

private:
    class IrWorker;

    void processChunk (const float* const* in, float* const* out,
                       const std::array<float* const*, numLayers>& extra,
                       int offset, int n, const EngineParams& params) noexcept;
    void shapeLayer (juce::AudioBuffer<float>& buf, int layer, int n, const EngineParams& params) noexcept;
    static std::array<float, numLayers> barTargets (const EngineParams&) noexcept;
    static std::array<float, numLayers> heardTargets (const EngineParams&) noexcept;
    static void notePeak (std::atomic<float>& slot, float value) noexcept;

    double rate = 48000.0;
    int numIn = 2, numOut = 2;
    bool prepared = false;

    AmpStage amp;
    RoomStage roomStage;
    LevelMatch levelMatch;
    std::unique_ptr<IrWorker> worker;

    juce::AudioBuffer<float> input, dry, cleanBuf, ampBuf, roomBuf, mix;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> cleanDelay, dryDelay;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputGain, outputGain;
    juce::SmoothedValue<float> matchOn, driveDb, bypassMix, ampPanel, roomPanel, feedAmp, feedClean;
    std::array<juce::SmoothedValue<float>, numLayers> barGain, heardGain, flip, panL, panR, width;
    // Per sample: the amp's expected gain and its inverse, its expected correlation with the
    // clean sound and its inverse. Level match uses them so Drive is matched at once.
    std::vector<float> ampGain, ampUnscale, ampCorrelation, crossUnscale, roomGain, roomUnscale;
    float roomPower = -1.0f, roomEase = 0.0f;

    std::array<std::atomic<float>, 2> inputPeak { 0.0f, 0.0f }, outputPeak { 0.0f, 0.0f };
    std::array<std::atomic<float>, numLayers> layerPeak { 0.0f, 0.0f, 0.0f };

    // The display's ring: 128 KB, so it lives on the heap (an Engine may sit on a thread's stack).
    // Made once in the constructor, never while sound plays.
    static_assert (std::atomic<float>::is_always_lock_free, "the scope ring must never lock");
    using ScopeRing = std::array<std::array<std::atomic<float>, scopeSize>, scopeLines>;
    std::unique_ptr<ScopeRing> scope;
    std::atomic<juce::uint32> scopeWritten { 0 };
};
} // namespace splitmix
