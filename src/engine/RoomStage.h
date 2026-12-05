#pragma once

#include "BuiltInSounds.h"
#include "DspHelpers.h"
#include "EngineParams.h"
#include "External.h"

#include <juce_dsp/juce_dsp.h>

namespace splitmix
{
// The room layer's processor: Distance (a delay before the room), the room itself (a
// convolution with a recording of a room's sound, built in or the user's file, or the user's
// own reverb plugin), Tone, then the Filter. Always stereo.
class RoomStage
{
public:
    static constexpr float maxDistanceMs = 60.0f;

    // Message thread, audio stopped. Allocates. `ir`: the room recording to load (built in or
    // the user's file).
    void prepare (double hostRate, int maxBlock, const SideEngineParams& params, const BuiltInSounds::Ir& ir);

    // Audio thread. `io` has two channels. `offset`: where this chunk starts in the DAW's block.
    void process (juce::AudioBuffer<float>& io, int n, const SideEngineParams& params, int offset) noexcept;

    // Clears running audio buffers and filters (called on audio thread on transport reset or panel off).
    void clearAudioState() noexcept;

    // Audio thread: drains ready room IR mailbox without processing audio (keeps an idle side warm).
    void pollMailbox (const SideEngineParams& params) noexcept;

    // Current active room IR duration in seconds (for DAW tail reporting).
    float getTailSeconds() const noexcept { return tailSeconds.load (std::memory_order_relaxed); }

    void setExternal (ExternalProcessor* plugin) noexcept { external = plugin; }

    // Goes up each time the room's sound is swapped for another: a new response (another room,
    // Size, Stretch, a file) or a change between a recording and the user's plugin. Audio thread.
    int getSwapCount() const noexcept { return swaps; }

    // True while the user's plugin plays in place of a recording (after the switch's dip).
    bool isPluginActive() const noexcept { return activePlugin; }

    dsp::IrMailbox& roomMailbox() noexcept { return roomBox; }

    // Builds the room's impulse response for a Size and Stretch. 100% Size is the full recording;
    // lower values shorten how long it rings. Stretch (0.5 to 2.0) caps the source length so the
    // stretched response never exceeds user::maxRoomSeconds. Allocates: worker or message thread only.
    static juce::AudioBuffer<float> shapeRoom (const BuiltInSounds::Ir& ir, float size01, float stretch = 1.0f);

private:
    void takeNewRoom() noexcept;

    double hostRate = 48000.0;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> distance;
    juce::SmoothedValue<float> distanceSamples;
    juce::dsp::Convolution room;
    dsp::IrMailbox roomBox;
    dsp::Tilt tone;
    dsp::CutFilter lowCut, highCut;

    // A change between a recording and the user's plugin dips to zero first, then switches.
    ExternalProcessor* external = nullptr;
    juce::SmoothedValue<float> switchGain;
    bool activePlugin = false;
    int swaps = 0;
    std::atomic<float> tailSeconds { 0.7f };
};
} // namespace splitmix
