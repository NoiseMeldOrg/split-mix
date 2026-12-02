#pragma once

#include "BuiltInSounds.h"
#include "DspHelpers.h"
#include "EngineParams.h"

#include <juce_dsp/juce_dsp.h>

namespace splitmix
{
// The room layer's processor: Distance (a delay before the room), the room itself (a
// convolution with a recording of a room's sound), Tone, then the Filter. Always stereo.
class RoomStage
{
public:
    static constexpr float maxDistanceMs = 60.0f;

    // Message thread, audio stopped. Allocates.
    void prepare (double hostRate, int maxBlock, const EngineParams& params);

    // Audio thread. `io` has two channels.
    void process (juce::AudioBuffer<float>& io, int n, const EngineParams& params) noexcept;

    dsp::IrMailbox& roomMailbox() noexcept { return roomBox; }

    // Builds the room's impulse response for a Size. 100% is the full recording; lower
    // values shorten how long it rings. Allocates: worker or message thread only.
    static juce::AudioBuffer<float> shapeRoom (const BuiltInSounds::Ir& ir, float size01);

private:
    void takeNewRoom() noexcept;

    double hostRate = 48000.0;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> distance;
    juce::SmoothedValue<float> distanceSamples;
    juce::dsp::Convolution room;
    dsp::IrMailbox roomBox;
    dsp::Tilt tone;
    dsp::CutFilter lowCut, highCut;
};
} // namespace splitmix
