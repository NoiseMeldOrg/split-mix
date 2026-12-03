#pragma once

#include "HostedSlot.h"
#include "engine/External.h"

#include <atomic>

namespace splitmix::host
{
// Sits between the sound engine and the two sides' hosted plugins (A and B) for one slot.
// Given to the engine once at start-up; switching sides swaps the target pointer with no lock,
// fading the old plugin out over 15 ms and the new one in over 15 ms.
class SlotSwitch final : public ExternalProcessor
{
public:
    // Message thread (audio stopped): reset fade state and sample rate.
    void prepare (double sampleRate) noexcept;

    // Message thread (or destructor): choose which side's HostedSlot plays next (or nullptr).
    void setTarget (HostedSlot* next) noexcept;
    HostedSlot* getTarget() const noexcept { return target.load (std::memory_order_acquire); }

    // Audio thread: the latency of the HostedSlot currently being processed (so the engine's
    // alignment pad never shifts 15 ms early during a fade-out).
    int getProcessingLatency() const noexcept { return processingLatency.load (std::memory_order_relaxed); }

    bool process (juce::AudioBuffer<float>& io, int n, bool mono, int offset) noexcept override;

private:
    std::atomic<HostedSlot*> target { nullptr };
    std::atomic<double> rate { 48000.0 };
    std::atomic<int> processingLatency { 0 };

    // Audio thread only.
    HostedSlot* active = nullptr;
    float gain = 1.0f;
};
} // namespace splitmix::host
