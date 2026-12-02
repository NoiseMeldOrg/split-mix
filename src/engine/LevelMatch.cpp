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
    minGain = dsp::dbToGain (-maxCutDb);
    maxGain = dsp::dbToGain (maxBoostDb);
    for (auto& f : inputFilter) f.prepare (rate);
    ampInputFilter.prepare (rate);
    for (auto& layer : layerFilter)
        for (auto& f : layer)
            f.prepare (rate);
    reset();
}

void LevelMatch::reset()
{
    for (auto& f : inputFilter) f.reset();
    ampInputFilter.reset();
    for (auto& layer : layerFilter)
        for (auto& f : layer)
            f.reset();
    pIn = 0;
    pAmpInVerySlow = 0;
    p = {};
    cross = {};
    valid = false;
    lastGain = 1.0f;
    lastGainDb.store (0.0f);
}

float LevelMatch::ampInputLevelDb() const noexcept
{
    return valid ? 10.0f * std::log10 (pAmpInVerySlow + 1.0e-12f) : -100.0f;
}

void LevelMatch::analyse (const juce::AudioBuffer<float>& input,
                          const std::array<const juce::AudioBuffer<float>*, numLayers>& layers,
                          const std::array<bool, numLayers>& layerRunning,
                          const float* ampUnscale, const float* roomUnscale, const float* crossUnscale,
                          bool ampMono, bool monoOutput, int n) noexcept
{
    double sumIn = 0, sumAmpIn = 0;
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

    const double side = monoOutput ? 1.0 : 0.5;

    for (int i = 0; i < n; ++i)
    {
        std::array<float, numLayers> wl {}, wr {};

        // What the amp itself hears (before Low cut and Drive): both sides halved when mono.
        if (ampMono)
        {
            const auto m = ampInputFilter.processSample (0.5f * (inL[i] + inR[i]));
            sumAmpIn += (double) m * m;
        }

        if (monoOutput)
        {
            const auto x = inputFilter[0].processSample (0.5f * (inL[i] + inR[i]));
            sumIn += (double) x * x;
            if (! ampMono)
                sumAmpIn += (double) x * x;
            for (int k = 0; k < numLayers; ++k)
                wl[(size_t) k] = layerFilter[k][0].processSample (0.5f * (lL[(size_t) k][i] + lR[(size_t) k][i]));
        }
        else
        {
            const auto xl = inputFilter[0].processSample (inL[i]);
            const auto xr = inputFilter[1].processSample (inR[i]);
            sumIn += 0.5 * ((double) xl * xl + (double) xr * xr);
            if (! ampMono)
                sumAmpIn += 0.5 * ((double) xl * xl + (double) xr * xr);
            for (int k = 0; k < numLayers; ++k)
            {
                wl[(size_t) k] = layerFilter[k][0].processSample (lL[(size_t) k][i]);
                wr[(size_t) k] = layerFilter[k][1].processSample (lR[(size_t) k][i]);
            }
        }

        // The amp and the room per unit of their expected gains.
        wl[amp] *= ampUnscale[i];
        wr[amp] *= ampUnscale[i];
        wl[room] *= roomUnscale[i];
        wr[room] *= roomUnscale[i];

        for (int k = 0; k < numLayers; ++k)
            sum[(size_t) k] += side * ((double) wl[(size_t) k] * wl[(size_t) k] + (double) wr[(size_t) k] * wr[(size_t) k]);
        for (int c = 0; c < 3; ++c)
        {
            const auto a = crossPairs[c][0], b = crossPairs[c][1];
            auto x = side * ((double) wl[(size_t) a] * wl[(size_t) b] + (double) wr[(size_t) a] * wr[(size_t) b]);
            if (c == 0)
                x *= crossUnscale[i];   // clean-amp: per unit of the expected correlation
            sumCross[(size_t) c] += x;
        }
    }

    const auto meanIn = sumIn / juce::jmax (1, n);
    if (meanIn < gateLevel)
        return;  // silence: hold

    const auto alpha = (float) std::exp (-(double) n / (timeConstantSeconds * rate));
    const auto blend = [&] (float& slow, double block)
    {
        slow = valid ? alpha * slow + (1.0f - alpha) * (float) block : (float) block;
    };

    const auto alphaSlow = (float) std::exp (-(double) n / (levelTimeConstantSeconds * rate));
    const auto meanAmpIn = (float) (sumAmpIn / juce::jmax (1, n));
    pAmpInVerySlow = valid ? alphaSlow * pAmpInVerySlow + (1.0f - alphaSlow) * meanAmpIn : meanAmpIn;
    blend (pIn, meanIn);
    for (int k = 0; k < numLayers; ++k)
        if (layerRunning[(size_t) k])
            blend (p[(size_t) k], sum[(size_t) k] / n);
    for (int c = 0; c < 3; ++c)
        if (layerRunning[(size_t) crossPairs[c][0]] && layerRunning[(size_t) crossPairs[c][1]])
            blend (cross[(size_t) c], sumCross[(size_t) c] / n);

    valid = true;
}
} // namespace splitmix
