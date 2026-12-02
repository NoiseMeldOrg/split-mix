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
//   in -> Input -+-- (wait for the amp) ------------------------------------ Clean
//                +-- Low cut -> Drive -> amp -> Tone -> Cab ---------------- Amp
//                       room feed: the amp before its bar (+ clean if asked; clean alone if the amp is off)
//                       -> Distance -> room -> Tone ----------------------- Room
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
};
} // namespace splitmix
