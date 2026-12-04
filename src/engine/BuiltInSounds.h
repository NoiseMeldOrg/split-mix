#pragma once

#include "AmpCurve.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <memory>
#include <vector>

namespace nam { class DSP; }

// The sounds built into Split Mix: amp voices (neural captures), rooms and cabinets.
// Until phase 5 these are test sounds made in house (see design/content-permissions.md).
// Everything here is loaded once, on the message thread, and never changes afterwards.

namespace splitmix
{
class BuiltInSounds
{
public:
    // The rate the amp captures run at. A DAW at another rate goes through a resampler.
    static constexpr double ampRate = 48000.0;

    // The largest block the amp captures are ever asked to process (at ampRate).
    // 256 saturates Eigen SIMD while keeping each WaveNet's scratch buffer footprint 4x smaller.
    static constexpr int maxAmpBlock = 256;

    // A 0 dBFS synth with Drive at +24 dB reaches the capture at 1.0, the hottest level the
    // captures are trained for. So Drive 0 puts a 0 dBFS synth at -24 dBFS into the capture.
    // Must match the training data in tools/test-sounds.
    static constexpr float modelInputScale = 1.0f / 15.85f;

    struct AmpVoice : AmpCurve
    {
        juce::String name;
        juce::MemoryBlock json;   // the .nam file
    };

    struct Ir
    {
        juce::String name;
        juce::AudioBuffer<float> buffer;  // at sampleRate (48 kHz for the built-in sounds)
        double sampleRate = 48000.0;
        float rt60Seconds = 0.0f;          // rooms only: how long it rings at Size 100%
    };

    static const BuiltInSounds& get();

    int numAmpVoices() const { return (int) ampVoices.size(); }
    int numRooms() const { return (int) rooms.size(); }
    int clampAmpChoice (int choice) const noexcept
    {
        return juce::jlimit (0, 5, choice) % numAmpVoices();
    }
    const AmpVoice& ampVoice (int choice) const { return ampVoices[(size_t) clampAmpChoice (choice)]; }

    // A new, ready-to-run capture for a voice: reset at ampRate and maxAmpBlock, warmed up.
    // Allocates: never call on the audio thread.
    std::unique_ptr<nam::DSP> makeAmp (int choice) const;

    const Ir& room (int choice) const { return rooms[(size_t) (juce::jlimit (0, 5, choice) % numRooms())]; }

    // cab choice 1 to 3 are the built-in cabinets; anything else means no cabinet.
    const Ir* cab (int choice) const;

    // A capture, ready to run at `rate` (its own rate) in blocks of up to maxAmpBlock. Throws
    // (nlohmann or NAM) when the file is not a capture NAM can read. Allocates.
    static std::unique_ptr<nam::DSP> loadCapture (const juce::MemoryBlock& json, double rate);

    // Runs a capture on a mono block in place, in pieces of up to maxAmpBlock.
    static void runCapture (nam::DSP&, float* io, int n);

    // How a capture's trim and level curve are measured (see AmpCurve.h): from a clean state at
    // each level, at `rate`, through a cabinet, with the captures' input level.
    static AmpRunner captureRunner (nam::DSP&, double rate);
    static CurveMeasure captureMeasure (double rate, const juce::AudioBuffer<float>* cab);

private:
    BuiltInSounds();

    std::vector<AmpVoice> ampVoices;
    std::vector<Ir> rooms;
    std::vector<Ir> cabs;
};
} // namespace splitmix
