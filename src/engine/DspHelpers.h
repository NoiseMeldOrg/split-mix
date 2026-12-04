#pragma once

#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <cmath>
#include <vector>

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

// One half of the Filter knob (phase 3b): a 12 dB per octave cut with no resonance (a state
// variable filter, Q 0.707). A high pass for a low cut, or a low pass for a high cut.
// Its corner glides on a log scale, so a turn of the knob never zips. When the knob is in the
// middle or on the other side, the cut is mixed out over 30 ms: flat is truly flat, and a move
// through the middle never clicks. The filter keeps running, so it is warm when it mixes back in.
class CutFilter
{
public:
    enum class Type { lowCut, highCut };

    // Message thread, audio stopped. Allocates (the filter's state per channel).
    void prepare (double rate, int maxChannels, Type t)
    {
        sampleRate = rate;
        type = t;
        svf.prepare ({ rate, 512, (juce::uint32) maxChannels });
        svf.setType (t == Type::lowCut ? juce::dsp::StateVariableTPTFilterType::highpass
                                       : juce::dsp::StateVariableTPTFilterType::lowpass);
        svf.setResonance (1.0f / juce::MathConstants<float>::sqrt2);
        corner.reset (rate, 0.05);
        corner.setCurrentAndTargetValue (safeHz (restHz(), rate));   // 20 kHz is too high for a low sample rate
        svf.setCutoffFrequency (corner.getCurrentValue());
        mix.reset (rate, 0.03);
        mix.setCurrentAndTargetValue (0.0f);
        svf.reset();
    }

    // Audio thread. hz: the corner the knob asks for. active: false in the middle or on the other side.
    void process (juce::AudioBuffer<float>& io, int channels, int n, float hz, bool active) noexcept
    {
        corner.setTargetValue (safeHz (active ? hz : restHz(), sampleRate));
        mix.setTargetValue (active ? 1.0f : 0.0f);

        // Fully mixed out and resting: the sound passes untouched, and the filter still hears it.
        const bool still = ! corner.isSmoothing() && ! mix.isSmoothing();
        if (still)
            svf.setCutoffFrequency (corner.getCurrentValue());

        for (int i = 0; i < n; ++i)
        {
            if (! still && (i & 3) == 0)
                svf.setCutoffFrequency (corner.getNextValue());
            else if (! still)
                corner.getNextValue();

            const auto m = mix.getNextValue();
            for (int ch = 0; ch < channels; ++ch)
            {
                auto* d = io.getWritePointer (ch);
                const auto filtered = svf.processSample (ch, d[i]);
                d[i] += m * (filtered - d[i]);
            }
        }
    }

    void reset() noexcept { svf.reset(); }
    float getCornerHz() const noexcept { return corner.getCurrentValue(); }
    float getMix() const noexcept { return mix.getCurrentValue(); }

private:
    // Where the corner rests while the cut is mixed out: at the end of its range, where it does least.
    float restHz() const noexcept { return type == Type::lowCut ? 20.0f : 20000.0f; }

    double sampleRate = 48000.0;
    Type type = Type::lowCut;
    juce::dsp::StateVariableTPTFilter<float> svf;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> corner;
    juce::SmoothedValue<float> mix;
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

// A delay line read at any number of taps, each at any delay up to its size. For each sample:
// push() every channel, read the taps, then advance(). A tap of 0 reads the sample just pushed.
// Memory is taken in prepare() only.
class TapDelay
{
public:
    void prepare (int numChannels, int maxDelaySamples)
    {
        size = juce::nextPowerOfTwo (juce::jmax (2, maxDelaySamples + 1));
        mask = size - 1;
        channels = numChannels;
        data.assign ((size_t) (channels * size), 0.0f);
        write = 0;
    }

    void reset() noexcept { std::fill (data.begin(), data.end(), 0.0f); write = 0; }
    int maxDelay() const noexcept { return size - 1; }

    void push (int channel, float x) noexcept { data[(size_t) (channel * size + write)] = x; }
    float tap (int channel, int delay) const noexcept
    {
        return data[(size_t) (channel * size + ((write - juce::jlimit (0, size - 1, delay)) & mask))];
    }
    void advance() noexcept { write = (write + 1) & mask; }

private:
    std::vector<float> data;
    int size = 0, mask = 0, channels = 0, write = 0;
};

// A one-slot, two-way hand-over between a worker thread and the audio thread. The worker puts a
// new item in while the box is empty and marks it ready. The audio thread swaps it with its own
// (a move: no memory, no lock) and marks it taken. The worker then deletes what came back (or
// keeps it) and empties the box. So nothing is ever freed on the audio thread.
template <typename T>
struct SwapBox
{
    enum State { empty = 0, ready = 1, taken = 2 };

    T item {};
    std::atomic<int> state { empty };

    // Audio thread: swaps a ready item into `mine`. Returns true when it did.
    bool take (T& mine) noexcept
    {
        if (state.load (std::memory_order_acquire) != ready)
            return false;
        std::swap (mine, item);
        state.store (taken, std::memory_order_release);
        return true;
    }

    bool isReady() const noexcept { return state.load (std::memory_order_acquire) == ready; }
};

// A one-slot hand-over of an impulse response from the worker thread to the audio thread.
// The worker fills `buffer` while the state is free, then marks it ready. The audio thread
// moves the buffer into a Convolution and marks it free. No locks, no memory on the audio side.
struct IrMailbox
{
    enum State { free = 0, ready = 1 };

    juce::AudioBuffer<float> buffer;
    double sampleRate = 48000.0;
    float tailSeconds = 0.0f;
    bool stereo = false;
    std::atomic<int> state { free };
};
} // namespace splitmix::dsp
