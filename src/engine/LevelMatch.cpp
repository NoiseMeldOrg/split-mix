#include "LevelMatch.h"

#include <cmath>

namespace splitmix
{
namespace
{
constexpr int crossPairs[3][2] { { clean, amp }, { clean, room }, { amp, room } };
} // namespace

void LevelMatch::prepare (double sampleRate)
{
    rate = sampleRate;
    for (auto& f : inputFilter) f.prepare (rate);
    for (auto& layer : layerFilter)
        for (auto& f : layer)
            f.prepare (rate);
    reset();
}

void LevelMatch::reset()
{
    for (auto& f : inputFilter) f.reset();
    for (auto& layer : layerFilter)
        for (auto& f : layer)
            f.reset();
    pIn = 0;
    p = {};
    cross = {};
    valid = false;
    lastGain = 1.0f;
    lastGainDb.store (0.0f);
}

void LevelMatch::analyse (const juce::AudioBuffer<float>& input,
                          const std::array<const juce::AudioBuffer<float>*, numLayers>& layers,
                          const std::array<bool, numLayers>& layerRunning,
                          bool monoOutput, int n) noexcept
{
    double sumIn = 0;
    std::array<double, numLayers> sum {};
    std::array<double, 3> sumCross {};

    const auto* inL = input.getReadPointer (0);
    const auto* inR = input.getReadPointer (1);
    std::array<const float*, numLayers> lL {}, lR {};
    for (int k = 0; k < numLayers; ++k)
    {
        lL[(size_t) k] = layers[(size_t) k]->getReadPointer (0);
        lR[(size_t) k] = layers[(size_t) k]->getReadPointer (1);
    }

    for (int i = 0; i < n; ++i)
    {
        std::array<float, numLayers> wl {}, wr {};

        if (monoOutput)
        {
            const auto x = inputFilter[0].processSample (0.5f * (inL[i] + inR[i]));
            sumIn += (double) x * x;
            for (int k = 0; k < numLayers; ++k)
                wl[(size_t) k] = layerFilter[k][0].processSample (0.5f * (lL[(size_t) k][i] + lR[(size_t) k][i]));
        }
        else
        {
            const auto xl = inputFilter[0].processSample (inL[i]);
            const auto xr = inputFilter[1].processSample (inR[i]);
            sumIn += 0.5 * ((double) xl * xl + (double) xr * xr);
            for (int k = 0; k < numLayers; ++k)
            {
                wl[(size_t) k] = layerFilter[k][0].processSample (lL[(size_t) k][i]);
                wr[(size_t) k] = layerFilter[k][1].processSample (lR[(size_t) k][i]);
            }
        }

        const double side = monoOutput ? 1.0 : 0.5;
        for (int k = 0; k < numLayers; ++k)
            sum[(size_t) k] += side * ((double) wl[(size_t) k] * wl[(size_t) k] + (double) wr[(size_t) k] * wr[(size_t) k]);
        for (int c = 0; c < 3; ++c)
        {
            const auto a = crossPairs[c][0], b = crossPairs[c][1];
            sumCross[(size_t) c] += side * ((double) wl[(size_t) a] * wl[(size_t) b] + (double) wr[(size_t) a] * wr[(size_t) b]);
        }
    }

    const auto meanIn = sumIn / juce::jmax (1, n);
    if (meanIn < gateLevel)
        return;  // silence: hold

    const auto alpha = std::exp (-(double) n / (timeConstantSeconds * rate));
    const auto blend = [&] (double& slow, double block) { slow = valid ? alpha * slow + (1.0 - alpha) * block : block; };

    blend (pIn, meanIn);
    for (int k = 0; k < numLayers; ++k)
        if (layerRunning[(size_t) k])
            blend (p[(size_t) k], sum[(size_t) k] / n);
    for (int c = 0; c < 3; ++c)
        if (layerRunning[(size_t) crossPairs[c][0]] && layerRunning[(size_t) crossPairs[c][1]])
            blend (cross[(size_t) c], sumCross[(size_t) c] / n);

    valid = true;
}

void LevelMatch::scaleLayer (int layer, float powerRatio) noexcept
{
    if (! valid || ! (powerRatio > 0.0f))
        return;

    p[(size_t) layer] *= powerRatio;
    const auto amplitude = std::sqrt ((double) powerRatio);
    for (int c = 0; c < 3; ++c)
        if (crossPairs[c][0] == layer || crossPairs[c][1] == layer)
            cross[(size_t) c] *= amplitude;
}

float LevelMatch::gainFor (const std::array<float, numLayers>& bars) noexcept
{
    if (! valid)
        return lastGain;

    double mix = 0;
    for (int k = 0; k < numLayers; ++k)
        mix += (double) bars[(size_t) k] * bars[(size_t) k] * p[(size_t) k];
    for (int c = 0; c < 3; ++c)
        mix += 2.0 * bars[(size_t) crossPairs[c][0]] * bars[(size_t) crossPairs[c][1]] * cross[(size_t) c];

    if (mix > 1.0e-12 && pIn > 1.0e-12)
    {
        lastGain = juce::jlimit (dsp::dbToGain (-maxCutDb), dsp::dbToGain (maxBoostDb), (float) std::sqrt (pIn / mix));
        lastGainDb.store (juce::Decibels::gainToDecibels (lastGain), std::memory_order_relaxed);
    }

    return lastGain;
}
} // namespace splitmix
