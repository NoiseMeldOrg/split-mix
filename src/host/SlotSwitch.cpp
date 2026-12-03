#include "SlotSwitch.h"

namespace splitmix::host
{
void SlotSwitch::prepare (double sampleRate) noexcept
{
    rate.store (sampleRate > 0.0 ? sampleRate : 48000.0, std::memory_order_relaxed);
    active = target.load (std::memory_order_acquire);
    gain = 1.0f;
    processingLatency.store (active != nullptr ? active->getActiveLatency() : 0, std::memory_order_relaxed);
}

void SlotSwitch::setTarget (HostedSlot* next) noexcept
{
    target.store (next, std::memory_order_release);
}

bool SlotSwitch::process (juce::AudioBuffer<float>& io, int n, bool mono, int offset) noexcept
{
    auto* want = target.load (std::memory_order_acquire);
    const auto r = rate.load (std::memory_order_relaxed);
    const auto step = r > 0.0 ? (float) (1.0 / (0.015 * r)) : 0.0014f;

    if (active != want)
    {
        if (active == nullptr)
        {
            active = want;
            gain = 0.0f;
        }
        else
        {
            const bool ok = active->process (io, n, mono, offset);
            auto* l = io.getWritePointer (0);
            auto* ri = io.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                gain = juce::jmax (0.0f, gain - step);
                l[i] *= gain;
                ri[i] *= gain;
            }
            if (gain <= 0.0f)
                active = want;
            processingLatency.store (active != nullptr ? active->getActiveLatency() : 0, std::memory_order_relaxed);
            return ok;
        }
    }

    if (active == nullptr)
    {
        processingLatency.store (0, std::memory_order_relaxed);
        io.clear (0, n);
        return false;
    }

    processingLatency.store (active->getActiveLatency(), std::memory_order_relaxed);
    const bool ok = active->process (io, n, mono, offset);
    if (gain < 1.0f)
    {
        auto* l = io.getWritePointer (0);
        auto* ri = io.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            gain = juce::jmin (1.0f, gain + step);
            l[i] *= gain;
            ri[i] *= gain;
        }
    }
    return ok;
}
} // namespace splitmix::host
