#pragma once

#include "DspHelpers.h"
#include "EngineParams.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>

namespace splitmix
{
// Level match keeps the mix as loud as the trimmed input.
//
// It measures, slowly, how loud the input is and how loud each layer is before its bar
// (and how much the layers move together, such as clean and amp). From those and the bar
// settings it predicts how loud the mix is, and sets the gain that makes up the difference.
// So a bar move is matched at once. A Drive move is passed on at once as a gain change
// (scaleLayer), and the measurement corrects the rest. Other changes inside a layer (Tone,
// Cab, Size, a new voice) are matched within a second or two. Mute and Solo are not part of
// it: a soloed layer is heard at its real level. A bar at 0 or a panel switched off is made up for.
//
// It never pumps: the measurements move with a 1.5 s time constant (input and layers alike, so
// only their ratio matters; 0.25 s pumped 7 dB with stop-start hits into a squeezed amp), they
// stop while the input is silent, and a layer's numbers are held while its panel is off.
class LevelMatch
{
public:
    static constexpr float timeConstantSeconds = 1.5f;
    static constexpr float gateLevel = 1.0e-6f;      // -60 dBFS mean power
    static constexpr float maxBoostDb = 24.0f;   // never lifts more than this (it would only lift noise)
    static constexpr float maxCutDb = 40.0f;     // a clean amp at Drive +24 can be 30 dB louder than the input

    void prepare (double sampleRate);
    void reset();

    // Audio thread. `input` and the layers are the internal two-channel signals; the layers
    // are taken after Flip, Pan and Width, before the bar. With a mono output, loudness is
    // measured on the sum of both sides.
    void analyse (const juce::AudioBuffer<float>& input,
                  const std::array<const juce::AudioBuffer<float>*, numLayers>& layers,
                  const std::array<bool, numLayers>& layerRunning,
                  bool monoOutput, int n) noexcept;

    // A known gain change inside a layer (Drive into the amp): adjust that layer's numbers at
    // once, by the change in power, so the measurement only has to correct what the amp's
    // own squeezing adds. Audio thread.
    void scaleLayer (int layer, float powerRatio) noexcept;

    // The gain for these bar levels (bar times panel on, never Mute or Solo).
    float gainFor (const std::array<float, numLayers>& bars) noexcept;

    float getLastGainDb() const noexcept { return lastGainDb.load (std::memory_order_relaxed); }

private:
    double rate = 48000.0;
    dsp::KWeighting inputFilter[2];
    dsp::KWeighting layerFilter[numLayers][2];

    // Slow averages: input power, layer powers, and cross-powers (clean-amp, clean-room, amp-room).
    double pIn = 0;
    std::array<double, numLayers> p {};
    std::array<double, 3> cross {};
    bool valid = false;

    float lastGain = 1.0f;
    std::atomic<float> lastGainDb { 0.0f };
};
} // namespace splitmix
