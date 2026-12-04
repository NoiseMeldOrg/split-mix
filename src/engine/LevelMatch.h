#pragma once

#include "DspHelpers.h"
#include "EngineParams.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cmath>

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
// included, and the slow measurement only corrects what the curve gets wrong.
//
// Other changes inside a layer cannot be calculated: Tone, Cab, a Filter, Size, Stretch, Pan,
// Width, Flip, another amp or room, a setting inside the user's own plugin. The engine tells
// Level match about each one (soundChanged), and it catches up: the measurements start again
// with the new sound, and the numbers from before the change leave fast (0.25 s). So the level
// is right again after about half a second of sound, or one second after a 12 dB change.
//
// Measurements and smoothing advance sample by sample so the result does not depend on the
// DAW's buffer size or where blocks fall.
class LevelMatch
{
public:
    static constexpr float timeConstantSeconds = 3.0f;
    static constexpr float gateLevel = 1.0e-6f;      // -60 dBFS mean power
    static constexpr float maxBoostDb = 24.0f;       // never lifts more than this (it would only lift noise)
    static constexpr float maxCutDb = 40.0f;         // a clean amp at Drive +24 can be 30 dB louder than the input

    void prepare (double sampleRate);
    void reset();

    // The catch-up after a change that cannot be calculated. All times are seconds of sound
    // (silence does not count: nothing can be measured in it).
    static constexpr float holdTimeConstantSeconds = 0.25f;  // how fast the numbers from before the change leave
    static constexpr float catchUpSeconds = 1.0f;            // a change this soon after the last one is the same catch-up
    static constexpr float maxBusySeconds = 4.0f;            // a catch-up that goes on longer is a modulation: no more chasing
    static constexpr float restSeconds = 1.0f;               // ... until the changes have rested this long

    // Audio thread: the sound of a layer changed in a way gainAt cannot calculate.
    void soundChanged() noexcept { changed = true; }

    // How many seconds of sound the measurements hold now: 3 when settled, less after a change
    // (they started again then). For the tests.
    float measuredSeconds() const noexcept { return (float) span; }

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
    // anything was heard.
    float ampInputLevelDb() const noexcept;
    static constexpr float levelTimeConstantSeconds = 5.0f;

    // The gain for these bars (bar times panel, never Mute or Solo), the amp's expected gain
    // (an amplitude) and its expected correlation with the clean sound at this sample.
    // Audio thread, once per sample in the same order as analyse().
    float gainAt (float cleanBar, float ampBar, float roomBar, float ampGain, float roomGain, float ampCorrelation) noexcept
    {
        const auto idx = readIndex < analysedCount ? readIndex++ : (analysedCount > 0 ? analysedCount - 1 : 0);
        if (! chunkValid[(size_t) idx])
            return lastGain;

        const auto& u = chunkUsed[(size_t) idx];
        const auto a = ampBar * ampGain;
        const auto r = roomBar * roomGain;
        const auto mix = cleanBar * cleanBar * u.layer[0] + a * a * u.layer[1] + r * r * u.layer[2]
                       + 2.0f * (cleanBar * a * ampCorrelation * u.cross[0] + cleanBar * r * u.cross[1] + a * r * u.cross[2]);

        if (mix > 1.0e-12f && u.in > 1.0e-12f)
            lastGain = juce::jlimit (minGain, maxGain, std::sqrt (u.in / mix));

        return lastGain;
    }

    // Publishes the last gain for the screen (once per block).
    void publish() noexcept { lastGainDb.store (juce::Decibels::gainToDecibels (lastGain), std::memory_order_relaxed); }
    float getLastGainDb() const noexcept { return lastGainDb.load (std::memory_order_relaxed); }

private:
    static constexpr int maxChunkSamples = 1024;

    double rate = 48000.0;
    double dt = 1.0 / 48000.0;
    double fastGateAlpha = 0.0;
    double alphaSlowPerSample = 0.0;
    double alphaMainPerSample = 0.0;
    double holdDecayPerSample = 0.0;
    double glideAlphaPerSample = 0.0;

    dsp::KWeighting inputFilter[2];
    dsp::KWeighting layerFilter[numLayers][2];

    struct Numbers
    {
        double in = 0.0;
        std::array<double, numLayers> layer {};
        std::array<double, 3> cross {};
    };

    struct FloatNumbers
    {
        float in = 0.0f;
        std::array<float, numLayers> layer {};
        std::array<float, 3> cross {};
    };

    Numbers measured;
    double span = 0.0;          // seconds of sound in them, up to 3
    double fastIn = 0.0;        // 15 ms RMS power envelope for sample-by-sample silence gating
    double pAmpInVerySlow = 0.0;
    dsp::KWeighting ampInputFilter;
    bool valid = false;

    Numbers held;
    double holdWeight = 0.0;
    Numbers goal() const noexcept;
    bool startsAgain (double secondsOfSound) noexcept;
    bool changed = false;
    double sinceChange = 1000.0;
    double busy = 0.0;
    double rested = 0.0;
    bool gaveUp = false;

    Numbers used;
    std::array<FloatNumbers, maxChunkSamples> chunkUsed {};
    std::array<bool, maxChunkSamples> chunkValid {};
    int analysedCount = 0;
    int readIndex = 0;

    float lastGain = 1.0f;
    float minGain = 0.01f, maxGain = 15.85f;
    std::atomic<float> lastGainDb { 0.0f };
};
} // namespace splitmix
