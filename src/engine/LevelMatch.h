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
// (and how much the layers move together, such as clean and amp). From those and the bars
// it predicts, sample by sample, how loud the mix is, and sets the gain that makes up the
// difference. So a bar move is matched at once, with the bar's own ramp.
//
// The amp layer is measured "per unit of Drive": its samples are divided by the amp's
// expected gain for the current Drive and input level, taken from the voice's measured level
// curve (BuiltInSounds::AmpVoice::curveDb). So a Drive move is matched at once, squeezing
// included, and the slow measurement only corrects what the curve gets wrong. Other changes
// inside a layer (Tone, Cab, Size) are matched within a second or two.
//
// Mute and Solo are not part of it: a soloed layer is heard at its real level. A bar at 0 or a
// panel switched off is made up for.
//
// It never pumps: the measurements move with a 1.5 s time constant (input and layers alike, so
// only their ratio matters; 0.25 s pumped 7 dB with stop-start hits into a squeezed amp), they
// stop while the input is silent, and a layer's numbers are held while its panel is off.
class LevelMatch
{
public:
    static constexpr float timeConstantSeconds = 3.0f;
    static constexpr float gateLevel = 1.0e-6f;      // -60 dBFS mean power
    static constexpr float maxBoostDb = 24.0f;       // never lifts more than this (it would only lift noise)
    static constexpr float maxCutDb = 40.0f;         // a clean amp at Drive +24 can be 30 dB louder than the input

    void prepare (double sampleRate);
    void reset();

    // Audio thread. `input` and the layers are the internal two-channel signals; the layers
    // are taken after Flip, Pan and Width, before the bar. `ampUnscale[i]` divides the amp
    // layer's sample i by its expected gain (1 / ampGain). With a mono output, loudness is
    // measured on the sum of both sides.
    void analyse (const juce::AudioBuffer<float>& input,
                  const std::array<const juce::AudioBuffer<float>*, numLayers>& layers,
                  const std::array<bool, numLayers>& layerRunning,
                  const float* ampUnscale, const float* roomUnscale, const float* crossUnscale,
                  bool ampMono, bool monoOutput, int n) noexcept;

    // How loud the amp's own input is, very slowly (K-weighted, 5 s), in dB, or -100 before
    // anything was heard. A mono amp hears both sides added and halved, which can be up to
    // 3 dB quieter than the input. It picks the point on the amp's level curve; it must be
    // slower than the measurements, or the curve's squeezing would follow each hit and pump.
    float ampInputLevelDb() const noexcept;
    static constexpr float levelTimeConstantSeconds = 5.0f;

    // The gain for these bars (bar times panel, never Mute or Solo), the amp's expected gain
    // (an amplitude) and its expected correlation with the clean sound at this sample.
    // Audio thread, once per sample.
    // The room hears the amp, so it has an expected gain too.
    float gainAt (float cleanBar, float ampBar, float roomBar, float ampGain, float roomGain, float ampCorrelation) noexcept
    {
        if (! valid)
            return lastGain;

        const auto a = ampBar * ampGain;
        const auto r = roomBar * roomGain;
        const auto mix = cleanBar * cleanBar * p[0] + a * a * p[1] + r * r * p[2]
                       + 2.0f * (cleanBar * a * ampCorrelation * cross[0] + cleanBar * r * cross[1] + a * r * cross[2]);

        if (mix > 1.0e-12f && pIn > 1.0e-12f)
            lastGain = juce::jlimit (minGain, maxGain, std::sqrt (pIn / mix));

        return lastGain;
    }

    // Publishes the last gain for the screen (once per block).
    void publish() noexcept { lastGainDb.store (juce::Decibels::gainToDecibels (lastGain), std::memory_order_relaxed); }
    float getLastGainDb() const noexcept { return lastGainDb.load (std::memory_order_relaxed); }

private:
    double rate = 48000.0;
    dsp::KWeighting inputFilter[2];
    dsp::KWeighting layerFilter[numLayers][2];

    // Slow averages: input power, layer powers, and cross-powers (clean-amp, clean-room, amp-room).
    // The amp's and the room's numbers are per unit of their expected gains, and the clean-amp
    // cross-power per unit of its expected correlation too.
    float pIn = 0, pAmpInVerySlow = 0;
    dsp::KWeighting ampInputFilter;
    std::array<float, numLayers> p {};
    std::array<float, 3> cross {};
    bool valid = false;

    float lastGain = 1.0f;
    float minGain = 0.01f, maxGain = 15.85f;
    std::atomic<float> lastGainDb { 0.0f };
};
} // namespace splitmix
