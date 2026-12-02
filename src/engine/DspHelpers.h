#pragma once

#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <cmath>

// Small building blocks used by the engine. Everything here is safe on the audio thread
// once prepared: no memory, no locks.

namespace splitmix::dsp
{
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }

// A filter frequency the sample rate can hold: never above 40% of the rate.
inline float safeHz (float hz, double rate) noexcept { return juce::jmin (hz, (float) (0.4 * rate)); }

// A biquad with allocation-free coefficient changes (JUCE's ArrayCoefficients).
struct Biquad
{
    void setCoefficients (const std::array<float, 6>& c) noexcept
    {
        const auto a0 = c[3];
        b0 = c[0] / a0; b1 = c[1] / a0; b2 = c[2] / a0; a1 = c[4] / a0; a2 = c[5] / a0;
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    float processSample (float x) noexcept
    {
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void process (float* data, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
            data[i] = processSample (data[i]);
    }

    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

// Tilt EQ: a low shelf and a high shelf in opposite directions around 800 Hz.
// amount -1 is dark (+6 dB low, -6 dB high), +1 is bright.
class Tilt
{
public:
    static constexpr float maxDb = 6.0f;
    static constexpr float pivotHz = 800.0f;

    void prepare (double rate) { sampleRate = rate; current = 1000.0f; reset(); }
    void reset() { for (auto& c : low) c.reset(); for (auto& c : high) c.reset(); }

    void process (juce::AudioBuffer<float>& buffer, int numChannels, int n, float amount) noexcept
    {
        // Always filtered, even when flat, so a move back to flat never clicks.
        if (std::abs (amount - current) > 1.0e-4f)
            update (amount);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            low[(size_t) ch].process (d, n);
            high[(size_t) ch].process (d, n);
        }
    }

private:
    void update (float amount) noexcept
    {
        current = amount;
        const auto lowGain  = dbToGain (-amount * maxDb);
        const auto highGain = dbToGain ( amount * maxDb);
        const auto pivot = safeHz (pivotHz, sampleRate);
        const auto lc = juce::dsp::IIR::ArrayCoefficients<float>::makeLowShelf  (sampleRate, pivot, 0.6f, lowGain);
        const auto hc = juce::dsp::IIR::ArrayCoefficients<float>::makeHighShelf (sampleRate, pivot, 0.6f, highGain);
        for (auto& c : low)  c.setCoefficients (lc);
        for (auto& c : high) c.setCoefficients (hc);
    }

    double sampleRate = 48000.0;
    float current = 0.0f;
    std::array<Biquad, 2> low, high;
};

// Simple K-weighting (ITU-R BS.1770 style): a high shelf and a high-pass. Good enough to
// compare loudness between the input and the layers; not a full LUFS meter.
struct KWeighting
{
    void prepare (double rate)
    {
        shelf.setCoefficients (juce::dsp::IIR::ArrayCoefficients<float>::makeHighShelf (rate, safeHz (1500.0f, rate), 0.71f, dbToGain (4.0f)));
        highPass.setCoefficients (juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (rate, safeHz (38.0f, rate), 0.5f));
        reset();
    }

    void reset() { shelf.reset(); highPass.reset(); }

    float processSample (float x) noexcept { return highPass.processSample (shelf.processSample (x)); }

    Biquad shelf, highPass;
};

// A one-slot hand-over of an impulse response from the worker thread to the audio thread.
// The worker fills `buffer` while the state is free, then marks it ready. The audio thread
// moves the buffer into a Convolution and marks it free. No locks, no memory on the audio side.
struct IrMailbox
{
    enum State { free = 0, ready = 1 };

    juce::AudioBuffer<float> buffer;
    double sampleRate = 48000.0;
    bool stereo = false;
    std::atomic<int> state { free };
};
} // namespace splitmix::dsp
