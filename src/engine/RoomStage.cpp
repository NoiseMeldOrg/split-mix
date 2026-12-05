#include "RoomStage.h"
#include "FilterMap.h"
#include "UserSounds.h"

#include <cmath>

namespace splitmix
{
juce::AudioBuffer<float> RoomStage::shapeRoom (const BuiltInSounds::Ir& ir, float size01, float stretch)
{
    const auto fullRt = juce::jmax (0.05f, ir.rt60Seconds);
    const auto targetRt = fullRt * (0.12f + 0.88f * juce::jlimit (0.0f, 1.0f, size01));

    // Extra decay that turns a ring of fullRt into one of targetRt (-60 dB is a factor of 6.91 in e).
    const auto extra = 6.91f * (1.0f / targetRt - 1.0f / fullRt);

    // Keep the response until the extra decay has taken it 80 dB down, plus a short fade,
    // and cut the source so the stretched result never exceeds the 12 s room cap.
    const auto sr = (float) ir.sampleRate;
    const auto s = juce::jlimit (0.5f, 2.0f, stretch);
    const auto maxSrcSeconds = (float) user::maxRoomSeconds / s;
    auto keepSeconds = extra > 1.0e-4f ? juce::jmin ((float) ir.buffer.getNumSamples() / sr, 9.2f / extra)
                                       : (float) ir.buffer.getNumSamples() / sr;
    keepSeconds = juce::jmin (keepSeconds, maxSrcSeconds);
    const auto length = juce::jmax (64, juce::jmin (ir.buffer.getNumSamples(), (int) (keepSeconds * sr)));

    juce::AudioBuffer<float> out (ir.buffer.getNumChannels(), length);
    const auto fade = juce::jmin (length / 4, (int) (0.02f * sr));

    double maxSumSq = 0.0;
    for (int ch = 0; ch < out.getNumChannels(); ++ch)
    {
        const auto* src = ir.buffer.getReadPointer (ch);
        auto* dst = out.getWritePointer (ch);
        double sumSq = 0.0;
        for (int i = 0; i < length; ++i)
        {
            auto g = std::exp (-extra * (float) i / sr);
            if (i > length - fade)
                g *= (float) (length - i) / (float) fade;
            const auto v = src[i] * g;
            dst[i] = v;
            sumSq += (double) v * (double) v;
        }
        maxSumSq = juce::jmax (maxSumSq, sumSq);
    }

    // Normalise to a fixed 48 kHz reference energy so Convolution::Normalise::no keeps the
    // room's level identical across 44.1, 48, 88.2 and 96 kHz host rates and all Stretch values.
    if (maxSumSq > 1.0e-12)
    {
        const auto scale = (float) (0.125 * std::sqrt ((double) s * 48000.0 / ir.sampleRate) / std::sqrt (maxSumSq));
        out.applyGain (scale);
    }
    return out;
}

void RoomStage::prepare (double rate, int maxBlock, const SideEngineParams& params, const BuiltInSounds::Ir& ir)
{
    hostRate = rate;
    const juce::dsp::ProcessSpec spec { hostRate, (juce::uint32) maxBlock, 2 };

    distance.prepare (spec);
    distance.setMaximumDelayInSamples ((int) std::ceil (maxDistanceMs / 1000.0 * hostRate) + 4);
    distance.reset();
    distanceSamples.reset (hostRate, 0.05);
    distanceSamples.setCurrentAndTargetValue (params.roomDistanceMs / 1000.0f * (float) hostRate);

    const auto stretch = juce::jlimit (0.5f, 2.0f, params.roomStretch);
    auto shaped = shapeRoom (ir, params.roomSize, stretch);
    const auto claimedRate = ir.sampleRate / (double) stretch;
    tailSeconds.store ((float) ((double) shaped.getNumSamples() / claimedRate), std::memory_order_relaxed);
    room.loadImpulseResponse (std::move (shaped), claimedRate,
                              juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no,
                              juce::dsp::Convolution::Normalise::no);
    room.prepare (spec);

    tone.prepare (hostRate);
    lowCut.prepare (hostRate, 2, dsp::CutFilter::Type::lowCut);
    highCut.prepare (hostRate, 2, dsp::CutFilter::Type::highCut);

    switchGain.reset (hostRate, 0.015);
    switchGain.setCurrentAndTargetValue (1.0f);
    activePlugin = params.roomSource == Source::plugin;
}

void RoomStage::clearAudioState() noexcept
{
    distance.reset();
    room.reset();
    tone.reset();
    lowCut.reset();
    highCut.reset();
}

void RoomStage::takeNewRoom() noexcept
{
    if (roomBox.state.load (std::memory_order_acquire) != dsp::IrMailbox::ready)
        return;

    if (roomBox.buffer.getNumSamples() > 0)
    {
        tailSeconds.store (roomBox.tailSeconds, std::memory_order_relaxed);
        room.loadImpulseResponse (std::move (roomBox.buffer), roomBox.sampleRate, juce::dsp::Convolution::Stereo::yes,
                                  juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        ++swaps;
    }

    roomBox.state.store (dsp::IrMailbox::free, std::memory_order_release);
}

void RoomStage::pollMailbox (const SideEngineParams& params) noexcept
{
    takeNewRoom();
    activePlugin = params.roomSource == Source::plugin;
    distanceSamples.setCurrentAndTargetValue (juce::jlimit (0.0f, maxDistanceMs, params.roomDistanceMs) / 1000.0f * (float) hostRate);
    switchGain.setCurrentAndTargetValue (1.0f);
}

void RoomStage::process (juce::AudioBuffer<float>& io, int n, const SideEngineParams& params, int offset) noexcept
{
    distanceSamples.setTargetValue (juce::jlimit (0.0f, maxDistanceMs, params.roomDistanceMs) / 1000.0f * (float) hostRate);

    for (int i = 0; i < n; ++i)
    {
        const auto d = distanceSamples.getNextValue();
        distance.setDelay (d);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* data = io.getWritePointer (ch);
            distance.pushSample (ch, data[i]);
            data[i] = distance.popSample (ch);
        }
    }

    takeNewRoom();

    const bool wantPlugin = params.roomSource == Source::plugin;
    if (wantPlugin != activePlugin && ! switchGain.isSmoothing() && switchGain.getCurrentValue() <= 0.0f)
    {
        activePlugin = wantPlugin;
        ++swaps;
    }
    switchGain.setTargetValue (wantPlugin != activePlugin ? 0.0f : 1.0f);

    if (activePlugin)
    {
        if (external != nullptr)
            external->process (io, n, false, offset);   // silent when no plugin is ready
        else
            io.clear (0, n);
    }
    else
    {
        juce::dsp::AudioBlock<float> block (io.getArrayOfWritePointers(), 2, (size_t) n);
        room.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    if (switchGain.isSmoothing() || switchGain.getCurrentValue() < 1.0f)
        for (int i = 0; i < n; ++i)
        {
            const auto g = switchGain.getNextValue();
            io.getWritePointer (0)[i] *= g;
            io.getWritePointer (1)[i] *= g;
        }

    tone.process (io, 2, n, params.roomTone);

    // The Filter, after the room: up is a low cut, down is a high cut, the middle is flat.
    lowCut.process (io, 2, n, filter::lowCutHz (params.roomFilter), filter::side (params.roomFilter) > 0);
    highCut.process (io, 2, n, filter::highCutHz (params.roomFilter), filter::side (params.roomFilter) < 0);
}
} // namespace splitmix
