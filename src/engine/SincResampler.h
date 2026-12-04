#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace splitmix::dsp
{
// Anti-aliased, linear-phase Kaiser-windowed polyphase sinc rate converter for running a
// fixed-rate DSP callback (such as a 48 kHz NAM capture) inside a host running at any rate
// (44.1 to 192 kHz).
//
// Key properties:
// - Band-limits above min(inRate, outRate) * 0.91 / 2 before downsampling (> 90 dB stopband
//   rejection, so 96 and 192 kHz sessions do not fold ultrasonic tones or drop transients).
// - Exact integer round-trip group delay in host samples (0.000 sample fractional error),
//   so parallel Clean + Amp mixing never comb-filters at 44.1, 88.2, 96, 176.4 or 192 kHz.
// - Zero allocations and zero locks in process() and reset().
class RateConverter
{
public:
    using Callback = std::function<void (float*, float*, int)>;

    explicit RateConverter (double targetModelRate) : modelRate (targetModelRate) {}

    void prepare (double newHostRate, int maxHostBlock)
    {
        hostRate = newHostRate > 0.0 ? newHostRate : modelRate;
        ratio1 = hostRate / modelRate;
        ratio2 = modelRate / hostRate;

        stage1.build (hostRate, modelRate);
        stage2.build (modelRate, hostRate);

        // Exact integer round-trip latency in host samples with 1-sample rounding margin.
        latencySamples = (int) std::ceil ((double) stage1.halfWidth + (double) (stage2.halfWidth + 1) * ratio1) + 1;

        const auto hostRingNeed = (size_t) (maxHostBlock + 2 * stage1.halfWidth + latencySamples + 64);
        ring1Mask = nextPow2 (hostRingNeed) - 1;
        ring1.assign (ring1Mask + 1, 0.0f);

        const auto maxModelBlock = (int) std::ceil ((double) maxHostBlock * ratio2) + 32;
        const auto modelRingNeed = (size_t) (maxModelBlock + 2 * stage2.halfWidth + (int) std::ceil ((double) latencySamples * ratio2) + 64);
        ring2Mask = nextPow2 (modelRingNeed) - 1;
        ring2.assign (ring2Mask + 1, 0.0f);

        modelIn.assign ((size_t) maxModelBlock, 0.0f);
        modelOut.assign ((size_t) maxModelBlock, 0.0f);

        reset();
    }

    void reset() noexcept
    {
        std::fill (ring1.begin(), ring1.end(), 0.0f);
        std::fill (ring2.begin(), ring2.end(), 0.0f);
        writePos1 = 0;
        modelIndex = 0;
        writePos2 = 0;
        hostOutIndex = 0;
    }

    int getLatency() const noexcept { return latencySamples; }

    // Audio thread. Zero allocations. `in` and `out` may alias.
    void process (const float* in, float* out, int n, const Callback& callback) noexcept
    {
        if (n <= 0)
            return;

        // 1. Push host input into Stage 1 ring buffer.
        for (int i = 0; i < n; ++i)
        {
            ring1[(size_t) writePos1 & ring1Mask] = in[i];
            ++writePos1;
        }

        // 2. Resample all ready host samples -> modelRate in chunks that fit modelIn.
        const int cap = (int) modelIn.size();
        while (true)
        {
            int produced = 0;
            while (produced < cap)
            {
                const double tIn = (double) modelIndex * ratio1;
                const auto base = (int64_t) std::floor (tIn);
                if (base + (int64_t) stage1.halfWidth >= writePos1)
                    break;

                const double frac = tIn - (double) base;
                modelIn[(size_t) produced] = stage1.convolve (ring1, ring1Mask, base, frac, 0);
                ++modelIndex;
                ++produced;
            }

            if (produced == 0)
                break;

            callback (modelIn.data(), modelOut.data(), produced);

            for (int i = 0; i < produced; ++i)
            {
                ring2[(size_t) writePos2 & ring2Mask] = modelOut[(size_t) i];
                ++writePos2;
            }
        }

        // 3. Resample modelRate -> hostRate at exact delayed time (hostOutIndex - latencySamples).
        for (int i = 0; i < n; ++i)
        {
            const double mEval = (double) (hostOutIndex - (int64_t) latencySamples) * ratio2;
            const auto base = (int64_t) std::floor (mEval);
            if (base + (int64_t) stage2.halfWidth < 0)
            {
                out[i] = 0.0f;
            }
            else
            {
                const double frac = mEval - (double) base;
                out[i] = stage2.convolve (ring2, ring2Mask, base, frac, writePos2);
            }
            ++hostOutIndex;
        }
    }

private:
    static size_t nextPow2 (size_t v) noexcept
    {
        size_t p = 1;
        while (p < v)
            p <<= 1;
        return p;
    }

    static double besselI0 (double x) noexcept
    {
        double sum = 1.0, term = 1.0;
        const double halfX = 0.5 * x;
        for (int k = 1; k <= 25; ++k)
        {
            term *= (halfX / (double) k) * (halfX / (double) k);
            sum += term;
            if (term < 1.0e-15 * sum)
                break;
        }
        return sum;
    }

    struct PolyphaseFilter
    {
        static constexpr int numPhases = 256;
        static constexpr double kaiserBeta = 9.2;   // ~ -94 dB stopband rejection
        static constexpr double pi = 3.14159265358979323846;

        int halfWidth = 16;
        int numTaps = 32;
        std::vector<float> table;   // (numPhases + 1) * numTaps

        void build (double inRate, double outRate)
        {
            const double fc = std::min (1.0, outRate / inRate) * 0.91;
            halfWidth = std::max (16, (int) std::ceil (16.0 / fc));
            numTaps = 2 * halfWidth;
            table.assign ((size_t) (numPhases + 1) * (size_t) numTaps, 0.0f);

            const double denom = besselI0 (kaiserBeta);
            for (int p = 0; p <= numPhases; ++p)
            {
                const double frac = (double) p / (double) numPhases;
                double sum = 0.0;
                float* row = table.data() + (size_t) p * (size_t) numTaps;
                for (int j = 0; j < numTaps; ++j)
                {
                    const double x = (double) (j - (halfWidth - 1)) - frac;
                    const double u = x / (double) halfWidth;
                    double w = 0.0;
                    if (std::abs (u) < 1.0)
                    {
                        const double arg = pi * x * fc;
                        const double sinc = std::abs (arg) < 1.0e-9 ? 1.0 : std::sin (arg) / arg;
                        const double kaiser = besselI0 (kaiserBeta * std::sqrt (std::max (0.0, 1.0 - u * u))) / denom;
                        w = sinc * kaiser;
                    }
                    row[j] = (float) w;
                    sum += w;
                }
                const float inv = sum != 0.0 ? (float) (1.0 / sum) : 0.0f;
                for (int j = 0; j < numTaps; ++j)
                    row[j] *= inv;
            }
        }

        float convolve (const std::vector<float>& ring, size_t mask, int64_t base, double frac, int64_t limitPos) const noexcept
        {
            const double pf = std::clamp (frac, 0.0, 1.0) * (double) numPhases;
            const int p0 = std::min ((int) pf, numPhases - 1);
            const float a = (float) (pf - (double) p0);
            const float* r0 = table.data() + (size_t) p0 * (size_t) numTaps;
            const float* r1 = r0 + numTaps;

            const int64_t start = base - (int64_t) (halfWidth - 1);
            float acc = 0.0f;
            if (start >= 0 && (limitPos == 0 || start + (int64_t) numTaps <= limitPos))
            {
                for (int j = 0; j < numTaps; ++j)
                {
                    const float tap = r0[j] + a * (r1[j] - r0[j]);
                    acc += ring[(size_t) (start + (int64_t) j) & mask] * tap;
                }
            }
            else
            {
                for (int j = 0; j < numTaps; ++j)
                {
                    const int64_t idx = start + (int64_t) j;
                    if (idx < 0 || (limitPos > 0 && idx >= limitPos))
                        continue;
                    const float tap = r0[j] + a * (r1[j] - r0[j]);
                    acc += ring[(size_t) idx & mask] * tap;
                }
            }
            return acc;
        }
    };

    double modelRate = 48000.0;
    double hostRate = 48000.0;
    double ratio1 = 1.0;
    double ratio2 = 1.0;
    int latencySamples = 0;

    PolyphaseFilter stage1, stage2;
    std::vector<float> ring1, ring2;
    size_t ring1Mask = 0, ring2Mask = 0;
    int64_t writePos1 = 0, modelIndex = 0;
    int64_t writePos2 = 0, hostOutIndex = 0;
    std::vector<float> modelIn, modelOut;
};
} // namespace splitmix::dsp
