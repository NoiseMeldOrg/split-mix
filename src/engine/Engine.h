#pragma once

#include "AmpStage.h"
#include "EngineParams.h"
#include "LevelMatch.h"
#include "RoomStage.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>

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

private:
    class IrWorker;

    void processChunk (const float* const* in, float* const* out,
                       const std::array<float* const*, numLayers>& extra,
                       int offset, int n, const EngineParams& params) noexcept;
    void shapeLayer (juce::AudioBuffer<float>& buf, int layer, int n, const EngineParams& params) noexcept;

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
    juce::SmoothedValue<float> matchGain, bypassMix, ampPanel, roomPanel, feedAmp, feedClean;
    std::array<juce::SmoothedValue<float>, numLayers> layerGain, flip;
    float lastDriveDb = 0.0f;
    std::array<float, numLayers> lastPanL { 1, 1, 1 }, lastPanR { 1, 1, 1 }, lastWidth { 1, 1, 1 };
};
} // namespace splitmix
