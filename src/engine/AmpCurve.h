#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <functional>
#include <vector>

// How an amp's loudness follows the level that reaches it. Level match uses it so a Drive move
// is matched at once, squeezing included (see LevelMatch.h). Measured once with noise: at
// start-up for the built-in voices, when a capture file loads, and in the background for the
// user's own amp plugin.

namespace splitmix
{
struct AmpCurve
{
    // A curve point every 3 dB, from -72 dB at the amp's input up to +6 dB.
    static constexpr float curveLowDb = -72.0f, curveStepDb = 3.0f, curveHighDb = 6.0f;

    float outputTrim = 1.0f;    // makes a capture about as loud as the clean sound at Drive 0
    float silenceOffset = 0.0f; // raw capture output on silence, used to pre-seed the DC blocker

    // How much louder than its input the amp layer is (dB, trim included), by the level
    // reaching the amp (dB). Empty: no curve, which reads as 0 dB.
    std::vector<float> curveDb;
    float gainDbAt (float ampInputDb) const noexcept;

    // How closely the amp layer follows the clean sound (correlation, -1 to 1), by the same
    // level. Distortion makes the two less alike, which changes how they add up. Empty reads as 1.
    std::vector<float> curveCorrelation;
    float correlationAt (float ampInputDb) const noexcept;

    bool isEmpty() const noexcept { return curveDb.empty(); }
};

// Runs the amp on one mono block in place. The amp may delay its output (see `latency`).
using AmpRunner = std::function<void (float* io, int n)>;

struct CurveMeasure
{
    double rate = 48000.0;               // the rate the amp runs at
    int latency = 0;                      // samples the amp delays its output
    const juce::AudioBuffer<float>* cab = nullptr;   // a cabinet after the amp, or none
    float inputScaleDb = 0.0f;            // what Drive 0 sends into the amp, in dB (-24 for captures)
    bool trim = false;                    // also measure outputTrim (captures only)
    float warmUpSeconds = 0.0f;           // noise before each level, for an amp with a memory
    std::function<bool()> shouldStop;     // checked between levels; true gives up (empty curve)
};

// Measures an amp's curve with pink noise, through a K-weighting (and the cabinet, if any).
// Allocates; worker or message thread only.
AmpCurve measureCurve (const AmpRunner& run, const CurveMeasure& how);
} // namespace splitmix
