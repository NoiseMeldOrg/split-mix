#include "LevelMatch.h"

#include <algorithm>
#include <cmath>

namespace splitmix
{
namespace
{
constexpr int crossPairs[3][2] { { clean, amp }, { clean, room }, { amp, room } };
constexpr double fastGateSeconds = 0.015;   // 15 ms RMS envelope: rides over 45 Hz half-cycles, drops cleanly on silence
constexpr double glideSeconds = 0.012;      // 12 ms smooth glide on used numbers, click-free and block-size independent
constexpr double warmupSeconds = 0.005;     // 5 ms minimum average before initial valid lock
} // namespace

void LevelMatch::prepare (double sampleRate)
{
    rate = sampleRate > 0.0 ? sampleRate : 48000.0;
    dt = 1.0 / rate;
    fastGateAlpha = std::exp (-dt / fastGateSeconds);
    alphaSlowPerSample = std::exp (-dt / (double) levelTimeConstantSeconds);
    alphaMainPerSample = std::exp (-dt / (double) timeConstantSeconds);
    holdDecayPerSample = std::exp (-dt / (double) holdTimeConstantSeconds);
    glideAlphaPerSample = 1.0 - std::exp (-dt / glideSeconds);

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
    measured = {};
    span = 0.0;
    fastIn = 0.0;
    pAmpInVerySlow = 0.0;
    valid = false;
    held = {};
    holdWeight = 0.0;
    changed = false;
    sinceChange = 1000.0;
    busy = 0.0;
    rested = 0.0;
    gaveUp = false;
    used = {};
    analysedCount = 0;
    readIndex = 0;
    lastGain = 1.0f;
    lastGainDb.store (0.0f);
}

LevelMatch::Numbers LevelMatch::goal() const noexcept
{
    const auto w = holdWeight, m = 1.0 - holdWeight;
    Numbers g;
    g.in = w * held.in + m * measured.in;
    for (size_t k = 0; k < 3; ++k)
    {
        g.layer[k] = w * held.layer[k] + m * measured.layer[k];
        g.cross[k] = w * held.cross[k] + m * measured.cross[k];
    }
    return g;
}

// Advances the catch-up's clock by the sound just measured. True when the measurements start
// again with this sound.
bool LevelMatch::startsAgain (double seconds) noexcept
{
    auto again = changed;
    changed = false;

    if (gaveUp)
    {
        rested = again ? 0.0 : rested + seconds;
        if (rested < (double) restSeconds)
            return false;

        gaveUp = false;
        busy = 0.0;
        again = true;
    }

    if (again)
        sinceChange = 0.0;

    if (sinceChange < (double) catchUpSeconds)
    {
        busy += seconds;
        if (busy > (double) maxBusySeconds)
        {
            gaveUp = true;
            rested = 0.0;
        }
    }
    else
    {
        busy = 0.0;
    }

    sinceChange = std::min (sinceChange + seconds, 1000.0);
    return again;
}

float LevelMatch::ampInputLevelDb() const noexcept
{
    return valid ? (float) (10.0 * std::log10 (pAmpInVerySlow + 1.0e-12)) : -100.0f;
}

void LevelMatch::analyse (const juce::AudioBuffer<float>& input,
                          const std::array<const juce::AudioBuffer<float>*, numLayers>& layers,
                          const std::array<bool, numLayers>& layerRunning,
                          const float* ampUnscale, const float* roomUnscale, const float* crossUnscale,
                          bool ampMono, bool monoOutput, int n) noexcept
{
    const auto count = std::min (n, maxChunkSamples);
    analysedCount = count;
    readIndex = 0;

    const auto* inL = input.getReadPointer (0);
    const auto* inR = input.getReadPointer (1);
    std::array<const float*, numLayers> lL {}, lR {};
    for (int k = 0; k < numLayers; ++k)
    {
        lL[(size_t) k] = layers[(size_t) k]->getReadPointer (0);
        lR[(size_t) k] = layers[(size_t) k]->getReadPointer (1);
    }

    const double side = monoOutput ? 1.0 : 0.5;
    const double oneMinusFastGate = 1.0 - fastGateAlpha;
    const double oneMinusSlow = 1.0 - alphaSlowPerSample;

    for (int i = 0; i < count; ++i)
    {
        std::array<float, numLayers> wl {}, wr {};
        double inPow = 0.0;
        double ampInPow = 0.0;

        if (ampMono)
        {
            const auto m = ampInputFilter.processSample (0.5f * (inL[i] + inR[i]));
            ampInPow = (double) m * m;
        }

        if (monoOutput)
        {
            const auto x = inputFilter[0].processSample (0.5f * (inL[i] + inR[i]));
            inPow = (double) x * x;
            if (! ampMono)
                ampInPow = inPow;
            for (int k = 0; k < numLayers; ++k)
                wl[(size_t) k] = layerFilter[k][0].processSample (0.5f * (lL[(size_t) k][i] + lR[(size_t) k][i]));
        }
        else
        {
            const auto xl = inputFilter[0].processSample (inL[i]);
            const auto xr = inputFilter[1].processSample (inR[i]);
            inPow = 0.5 * ((double) xl * xl + (double) xr * xr);
            if (! ampMono)
                ampInPow = inPow;
            for (int k = 0; k < numLayers; ++k)
            {
                wl[(size_t) k] = layerFilter[k][0].processSample (lL[(size_t) k][i]);
                wr[(size_t) k] = layerFilter[k][1].processSample (lR[(size_t) k][i]);
            }
        }

        wl[amp] *= ampUnscale[i];
        wr[amp] *= ampUnscale[i];
        wl[room] *= roomUnscale[i];
        wr[room] *= roomUnscale[i];

        fastIn = fastGateAlpha * fastIn + oneMinusFastGate * inPow;

        if (fastIn >= (double) gateLevel)
        {
            if (startsAgain (dt) && valid)
            {
                held = goal();
                holdWeight = 1.0;
                span = 0.0;
            }

            span = std::min (span + dt, (double) timeConstantSeconds);
            const auto a = span < (double) timeConstantSeconds ? std::max (0.0, 1.0 - dt / span) : alphaMainPerSample;
            const auto b = 1.0 - a;

            pAmpInVerySlow = valid ? alphaSlowPerSample * pAmpInVerySlow + oneMinusSlow * ampInPow
                                   : a * pAmpInVerySlow + b * ampInPow;

            measured.in = a * measured.in + b * inPow;
            for (int k = 0; k < numLayers; ++k)
            {
                if (layerRunning[(size_t) k])
                {
                    const auto p = side * ((double) wl[(size_t) k] * wl[(size_t) k] + (double) wr[(size_t) k] * wr[(size_t) k]);
                    measured.layer[(size_t) k] = a * measured.layer[(size_t) k] + b * p;
                }
            }
            for (int c = 0; c < 3; ++c)
            {
                const auto ka = crossPairs[c][0], kb = crossPairs[c][1];
                if (layerRunning[(size_t) ka] && layerRunning[(size_t) kb])
                {
                    auto xp = side * ((double) wl[(size_t) ka] * wl[(size_t) kb] + (double) wr[(size_t) ka] * wr[(size_t) kb]);
                    if (c == 0)
                        xp *= (double) crossUnscale[i];
                    measured.cross[(size_t) c] = a * measured.cross[(size_t) c] + b * xp;
                }
            }

            holdWeight *= holdDecayPerSample;
            if (holdWeight < 1.0e-4)
                holdWeight = 0.0;

            const auto next = goal();
            if (valid)
            {
                used.in += glideAlphaPerSample * (next.in - used.in);
                for (size_t k = 0; k < 3; ++k)
                {
                    used.layer[k] += glideAlphaPerSample * (next.layer[k] - used.layer[k]);
                    used.cross[k] += glideAlphaPerSample * (next.cross[k] - used.cross[k]);
                }
            }
            else if (span >= warmupSeconds)
            {
                used = next;
                valid = true;
            }
        }

        chunkValid[(size_t) i] = valid;
        if (valid)
        {
            auto& dst = chunkUsed[(size_t) i];
            dst.in = (float) used.in;
            for (size_t k = 0; k < 3; ++k)
            {
                dst.layer[k] = (float) used.layer[k];
                dst.cross[k] = (float) used.cross[k];
            }
        }
    }
}
} // namespace splitmix
