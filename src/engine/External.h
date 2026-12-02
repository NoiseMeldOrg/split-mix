#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace splitmix
{
// The user's own plugin in the Amp or the Room slot, as the engine sees it. The plugin side
// (src/host/HostedSlot) implements it, so the engine never sees a plugin format.
class ExternalProcessor
{
public:
    virtual ~ExternalProcessor() = default;

    // Audio thread, never waits. Runs the plugin on `io` in place: two channels, n samples
    // (n <= Engine::maxChunk). With `mono`, only channel 0 holds sound on the way in, and the
    // plugin's sound comes back summed into channel 0. `offset` is where this chunk starts in
    // the DAW's block. Returns false when no plugin is ready; `io` is then silent.
    virtual bool process (juce::AudioBuffer<float>& io, int n, bool mono, int offset) noexcept = 0;
};
} // namespace splitmix
