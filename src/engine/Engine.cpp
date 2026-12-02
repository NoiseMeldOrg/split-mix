#include "Engine.h"
#include "BuiltInSounds.h"

#include <cmath>

namespace splitmix
{
//==============================================================================
// Builds new impulse responses off the audio thread when the room voice, the room Size or
// the cabinet changes, and hands them over through the stages' mailboxes.
class Engine::IrWorker final : public juce::Thread
{
public:
    IrWorker (AmpStage& a, RoomStage& r) : juce::Thread ("Split Mix IR worker"), amp (a), room (r) {}
    ~IrWorker() override { stopThread (2000); }

    void request (const EngineParams& p) noexcept
    {
        wantedRoomVoice.store (p.roomVoice, std::memory_order_relaxed);
        wantedRoomSize.store (p.roomSize, std::memory_order_relaxed);
        wantedCab.store (p.cab, std::memory_order_relaxed);
    }

    void setBuilt (const EngineParams& p)
    {
        builtRoomVoice = p.roomVoice;
        builtRoomSize = p.roomSize;
        builtCab = p.cab;
        request (p);
    }

    void run() override
    {
        const auto& sounds = BuiltInSounds::get();

        while (! threadShouldExit())
        {
            wait (40);

            const auto rv = wantedRoomVoice.load (std::memory_order_relaxed);
            const auto rs = wantedRoomSize.load (std::memory_order_relaxed);
            auto& roomBox = room.roomMailbox();
            if ((rv != builtRoomVoice || std::abs (rs - builtRoomSize) > 0.004f)
                && roomBox.state.load (std::memory_order_acquire) == dsp::IrMailbox::free)
            {
                const auto& ir = sounds.room (rv);
                roomBox.buffer = RoomStage::shapeRoom (ir, rs);
                roomBox.sampleRate = ir.sampleRate;
                roomBox.state.store (dsp::IrMailbox::ready, std::memory_order_release);
                builtRoomVoice = rv;
                builtRoomSize = rs;
            }

            const auto cab = wantedCab.load (std::memory_order_relaxed);
            auto& cabBox = amp.cabMailbox();
            if (cab != builtCab && cabBox.state.load (std::memory_order_acquire) == dsp::IrMailbox::free)
            {
                if (auto* ir = sounds.cab (cab))
                {
                    cabBox.buffer = ir->buffer;
                    cabBox.sampleRate = ir->sampleRate;
                    cabBox.state.store (dsp::IrMailbox::ready, std::memory_order_release);
                }
                builtCab = cab;
            }
        }
    }

private:
    AmpStage& amp;
    RoomStage& room;
    std::atomic<int> wantedRoomVoice { 0 }, wantedCab { 2 };
    std::atomic<float> wantedRoomSize { 0.5f };
    int builtRoomVoice = -1, builtCab = -1;
    float builtRoomSize = -1.0f;
};

//==============================================================================
Engine::Engine() : worker (std::make_unique<IrWorker> (amp, roomStage)) {}

Engine::~Engine()
{
    worker->stopThread (2000);
}

void Engine::release()
{
    worker->stopThread (2000);
    prepared = false;
}

void Engine::prepare (double sampleRate, int numInputChannels, int numOutputChannels, const EngineParams& params)
{
    worker->stopThread (2000);

    rate = sampleRate;
    numIn = juce::jlimit (1, 2, numInputChannels);
    numOut = juce::jlimit (1, 2, numOutputChannels);

    amp.prepare (rate, maxChunk, params);
    roomStage.prepare (rate, maxChunk, params);
    levelMatch.prepare (rate);

    for (auto* b : { &input, &dry, &cleanBuf, &ampBuf, &roomBuf, &mix })
        b->setSize (2, maxChunk, false, true, false);

    const auto latency = amp.getLatencySamples();
    const juce::dsp::ProcessSpec spec { rate, (juce::uint32) maxChunk, 2 };
    for (auto* d : { &cleanDelay, &dryDelay })
    {
        d->prepare (spec);
        d->setMaximumDelayInSamples (juce::jmax (1, latency) + 1);
        d->setDelay ((float) latency);
        d->reset();
    }

    const auto setUp = [this] (auto& s, float value, double seconds = rampSeconds)
    {
        s.reset (rate, seconds);
        s.setCurrentAndTargetValue (value);
    };

    lastDriveDb = params.driveDb;
    setUp (inputGain, dsp::dbToGain (params.inputDb));
    setUp (outputGain, dsp::dbToGain (params.outputDb));
    setUp (matchGain, 1.0f, 0.05);
    setUp (bypassMix, params.bypass ? 1.0f : 0.0f);
    setUp (ampPanel, params.ampOn ? 1.0f : 0.0f);
    setUp (roomPanel, params.roomOn ? 1.0f : 0.0f);
    setUp (feedAmp, params.ampOn ? 1.0f : 0.0f);
    setUp (feedClean, (! params.ampOn || params.roomHearsClean) ? 1.0f : 0.0f);
    for (int k = 0; k < numLayers; ++k)
    {
        setUp (layerGain[(size_t) k], 0.0f);
        setUp (flip[(size_t) k], 1.0f);
        lastPanL[(size_t) k] = lastPanR[(size_t) k] = lastWidth[(size_t) k] = 1.0f;
    }

    worker->setBuilt (params);
    worker->startThread (juce::Thread::Priority::low);
    prepared = true;
}

void Engine::process (const float* const* in, float* const* out,
                      const std::array<float* const*, numLayers>& extra,
                      int numSamples, const EngineParams& params) noexcept
{
    if (! prepared)
        return;

    worker->request (params);

    for (int offset = 0; offset < numSamples; offset += maxChunk)
        processChunk (in, out, extra, offset, juce::jmin (maxChunk, numSamples - offset), params);
}

// Flip, Width and Pan for one layer, ramped across the chunk so a change never clicks.
void Engine::shapeLayer (juce::AudioBuffer<float>& buf, int layer, int n, const EngineParams& params) noexcept
{
    const auto k = (size_t) layer;
    auto* l = buf.getWritePointer (0);
    auto* r = buf.getWritePointer (1);

    const bool flipped = (layer == Layer::amp ? params.ampFlip : layer == Layer::room ? params.roomFlip : false);
    flip[k].setTargetValue (flipped ? -1.0f : 1.0f);

    // Balance-style pan with equal power: centre is unity on both sides.
    const auto angle = (juce::jlimit (-1.0f, 1.0f, params.pan[k]) + 1.0f) * juce::MathConstants<float>::pi / 4.0f;
    const auto panL = juce::MathConstants<float>::sqrt2 * std::cos (angle);
    const auto panR = juce::MathConstants<float>::sqrt2 * std::sin (angle);
    const auto width = juce::jlimit (0.0f, 1.5f, params.width[k]);

    const auto stepL = (panL - lastPanL[k]) / (float) n;
    const auto stepR = (panR - lastPanR[k]) / (float) n;
    const auto stepW = (width - lastWidth[k]) / (float) n;

    for (int i = 0; i < n; ++i)
    {
        const auto f = flip[k].getNextValue();
        const auto w = lastWidth[k] + stepW * (float) (i + 1);
        const auto mid = 0.5f * (l[i] + r[i]) * f;
        const auto side = 0.5f * (l[i] - r[i]) * f * w;
        l[i] = (mid + side) * (lastPanL[k] + stepL * (float) (i + 1));
        r[i] = (mid - side) * (lastPanR[k] + stepR * (float) (i + 1));
    }

    lastPanL[k] = panL;
    lastPanR[k] = panR;
    lastWidth[k] = width;
}

void Engine::processChunk (const float* const* in, float* const* out,
                           const std::array<float* const*, numLayers>& extra,
                           int offset, int n, const EngineParams& params) noexcept
{
    // 1. Input, as two channels, with the Input trim.
    input.copyFrom (0, 0, in[0] + offset, n);
    input.copyFrom (1, 0, in[numIn > 1 ? 1 : 0] + offset, n);

    // The untouched input, delayed like the processed sound, for bypass.
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto* src = input.getReadPointer (ch);
        auto* dst = dry.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            dryDelay.pushSample (ch, src[i]);
            dst[i] = dryDelay.popSample (ch);
        }
    }

    inputGain.setTargetValue (dsp::dbToGain (params.inputDb));
    inputGain.applyGain (input, n);

    // 2. Clean: waits as long as the amp takes.
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto* src = input.getReadPointer (ch);
        auto* dst = cleanBuf.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            cleanDelay.pushSample (ch, src[i]);
            dst[i] = cleanDelay.popSample (ch);
        }
    }

    // 3. Amp. Switched off, it stops (after its fade).
    ampPanel.setTargetValue (params.ampOn ? 1.0f : 0.0f);
    const bool ampRunning = params.ampOn || ampPanel.getCurrentValue() > 0.0f;
    if (ampRunning)
    {
        ampBuf.copyFrom (0, 0, input, 0, 0, n);
        ampBuf.copyFrom (1, 0, input, 1, 0, n);
        amp.process (ampBuf, n, params);
    }
    else
    {
        ampBuf.clear (0, n);
    }

    // 4. Room: hears the amp before its bar; plus the clean sound if asked, or instead of the amp when it is off.
    roomPanel.setTargetValue (params.roomOn ? 1.0f : 0.0f);
    const bool roomRunning = params.roomOn || roomPanel.getCurrentValue() > 0.0f;
    feedAmp.setTargetValue (params.ampOn ? 1.0f : 0.0f);
    feedClean.setTargetValue ((! params.ampOn || params.roomHearsClean) ? 1.0f : 0.0f);
    if (roomRunning)
    {
        for (int i = 0; i < n; ++i)
        {
            const auto a = feedAmp.getNextValue();
            const auto c = feedClean.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
                roomBuf.getWritePointer (ch)[i] = a * ampBuf.getSample (ch, i) + c * cleanBuf.getSample (ch, i);
        }
        roomStage.process (roomBuf, n, params);
    }
    else
    {
        feedAmp.skip (n);
        feedClean.skip (n);
        roomBuf.clear (0, n);
    }

    // 5. Each layer: Flip, Width, Pan.
    std::array<juce::AudioBuffer<float>*, numLayers> layers { &cleanBuf, &ampBuf, &roomBuf };
    for (int k = 0; k < numLayers; ++k)
        shapeLayer (*layers[(size_t) k], k, n, params);

    // 6. Level match measures the layers before their bars. A Drive move is passed on at once.
    if (std::abs (params.driveDb - lastDriveDb) > 1.0e-6f)
    {
        levelMatch.scaleLayer (Layer::amp, std::pow (10.0f, (params.driveDb - lastDriveDb) / 10.0f));
        lastDriveDb = params.driveDb;
    }
    levelMatch.analyse (input, { layers[0], layers[1], layers[2] }, { true, params.ampOn, params.roomOn }, numOut == 1, n);

    const std::array<float, numLayers> panelOn { 1.0f, params.ampOn ? 1.0f : 0.0f, params.roomOn ? 1.0f : 0.0f };
    std::array<float, numLayers> bars {};
    for (int k = 0; k < numLayers; ++k)
        bars[(size_t) k] = juce::jlimit (0.0f, 1.0f, params.level[(size_t) k]) * panelOn[(size_t) k];

    matchGain.setTargetValue (params.levelMatch ? levelMatch.gainFor (bars) : 1.0f);

    // 7. Bars, Mute and Solo, and the sum.
    const bool anySolo = params.solo[0] || params.solo[1] || params.solo[2];
    mix.clear (0, n);
    for (int k = 0; k < numLayers; ++k)
    {
        const auto heard = ! params.mute[(size_t) k] && (! anySolo || params.solo[(size_t) k]);
        layerGain[(size_t) k].setTargetValue (heard ? juce::jlimit (0.0f, 1.0f, params.level[(size_t) k]) : 0.0f);
    }

    auto* mixL = mix.getWritePointer (0);
    auto* mixR = mix.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const auto panelAmp = ampPanel.getNextValue();
        const auto panelRoom = roomPanel.getNextValue();
        const std::array<float, numLayers> panel { 1.0f, panelAmp, panelRoom };
        const auto shared = matchGain.getNextValue() * outputGain.getNextValue();

        for (int k = 0; k < numLayers; ++k)
        {
            const auto g = layerGain[(size_t) k].getNextValue() * panel[(size_t) k] * shared;
            auto* l = layers[(size_t) k]->getWritePointer (0);
            auto* r = layers[(size_t) k]->getWritePointer (1);
            l[i] *= g;
            r[i] *= g;
            mixL[i] += l[i];
            mixR[i] += r[i];
        }
    }
    outputGain.setTargetValue (dsp::dbToGain (params.outputDb));

    // 8. Bypass, then out. Extra outputs carry what each layer adds to the mix.
    bypassMix.setTargetValue (params.bypass ? 1.0f : 0.0f);
    const auto* dryL = dry.getReadPointer (0);
    const auto* dryR = dry.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const auto m = bypassMix.getNextValue();
        const auto l = mixL[i] + m * (dryL[i] - mixL[i]);
        const auto r = mixR[i] + m * (dryR[i] - mixR[i]);

        if (numOut == 1)
        {
            out[0][offset + i] = 0.5f * (l + r);
        }
        else
        {
            out[0][offset + i] = l;
            out[1][offset + i] = r;
        }

        for (int k = 0; k < numLayers; ++k)
        {
            if (extra[(size_t) k] == nullptr)
                continue;
            extra[(size_t) k][0][offset + i] = (1.0f - m) * layers[(size_t) k]->getSample (0, i);
            extra[(size_t) k][1][offset + i] = (1.0f - m) * layers[(size_t) k]->getSample (1, i);
        }
    }
}
} // namespace splitmix
