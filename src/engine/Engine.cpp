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
Engine::Engine() : worker (std::make_unique<IrWorker> (amp, roomStage)), scope (std::make_unique<ScopeRing>()) {}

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

    setUp (inputGain, dsp::dbToGain (params.inputDb));
    setUp (outputGain, dsp::dbToGain (params.outputDb));
    setUp (matchOn, params.levelMatch ? 1.0f : 0.0f);
    setUp (driveDb, params.driveDb);
    setUp (bypassMix, params.bypass ? 1.0f : 0.0f);
    setUp (ampPanel, params.ampOn ? 1.0f : 0.0f);
    setUp (roomPanel, params.roomOn ? 1.0f : 0.0f);
    setUp (feedAmp, params.ampOn ? 1.0f : 0.0f);
    setUp (feedClean, (! params.ampOn || params.roomHearsClean) ? 1.0f : 0.0f);

    const auto bars = barTargets (params);
    const auto heard = heardTargets (params);
    for (int k = 0; k < numLayers; ++k)
    {
        setUp (barGain[(size_t) k], bars[(size_t) k]);
        setUp (heardGain[(size_t) k], heard[(size_t) k]);
        setUp (flip[(size_t) k], 1.0f);
        setUp (panL[(size_t) k], 1.0f);
        setUp (panR[(size_t) k], 1.0f);
        setUp (width[(size_t) k], 1.0f);
    }

    ampGain.assign ((size_t) maxChunk, 1.0f);
    ampUnscale.assign ((size_t) maxChunk, 1.0f);
    ampCorrelation.assign ((size_t) maxChunk, 1.0f);
    crossUnscale.assign ((size_t) maxChunk, 1.0f);
    roomGain.assign ((size_t) maxChunk, 1.0f);
    roomUnscale.assign ((size_t) maxChunk, 1.0f);
    roomEase = 1.0f - std::exp (-1.0f / (0.1f * (float) rate));
    roomPower = -1.0f;   // set from the first sample

    // Nothing half-handed-over may survive a new prepare: the stages loaded their sounds above.
    for (auto* box : { &amp.cabMailbox(), &roomStage.roomMailbox() })
    {
        box->buffer.setSize (0, 0);
        box->state.store (dsp::IrMailbox::free, std::memory_order_release);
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

// Keeps the loudest value until the screen takes it. No lock: compare and swap.
void Engine::notePeak (std::atomic<float>& slot, float value) noexcept
{
    auto old = slot.load (std::memory_order_relaxed);
    while (value > old && ! slot.compare_exchange_weak (old, value, std::memory_order_relaxed)) {}
}

std::array<float, 2> Engine::takePeaks (bool output) noexcept
{
    auto& slots = output ? outputPeak : inputPeak;
    return { slots[0].exchange (0.0f, std::memory_order_relaxed), slots[1].exchange (0.0f, std::memory_order_relaxed) };
}

std::array<float, numLayers> Engine::takeLayerPeaks() noexcept
{
    return { layerPeak[0].exchange (0.0f, std::memory_order_relaxed),
             layerPeak[1].exchange (0.0f, std::memory_order_relaxed),
             layerPeak[2].exchange (0.0f, std::memory_order_relaxed) };
}

juce::uint32 Engine::readScope (const std::array<float*, scopeLines>& dest, int count) const noexcept
{
    count = juce::jlimit (0, scopeSize, count);
    const auto end = scopeWritten.load (std::memory_order_acquire);
    for (int line = 0; line < scopeLines; ++line)
        for (int i = 0; i < count; ++i)
        {
            const auto at = (end - (juce::uint32) (count - i)) & (juce::uint32) (scopeSize - 1);
            dest[(size_t) line][i] = (*scope)[(size_t) line][at].load (std::memory_order_relaxed);
        }
    return end;
}

std::array<float, numLayers> Engine::barTargets (const EngineParams& p) noexcept
{
    // The bar, times the panel's switch. Level match counts these; Mute and Solo are separate.
    return { juce::jlimit (0.0f, 1.0f, p.level[0]),
             p.ampOn  ? juce::jlimit (0.0f, 1.0f, p.level[1]) : 0.0f,
             p.roomOn ? juce::jlimit (0.0f, 1.0f, p.level[2]) : 0.0f };
}

std::array<float, numLayers> Engine::heardTargets (const EngineParams& p) noexcept
{
    // Mute wins over Solo. With any Solo on, only soloed layers are heard.
    const bool anySolo = p.solo[0] || p.solo[1] || p.solo[2];
    std::array<float, numLayers> heard {};
    for (size_t k = 0; k < (size_t) numLayers; ++k)
        heard[k] = (! p.mute[k] && (! anySolo || p.solo[k])) ? 1.0f : 0.0f;
    return heard;
}

// Flip, Width and Pan for one layer, each ramped over about 30 ms so a change never clicks.
// On a mono output Pan and Width do nothing.
void Engine::shapeLayer (juce::AudioBuffer<float>& buf, int layer, int n, const EngineParams& params) noexcept
{
    const auto k = (size_t) layer;
    auto* l = buf.getWritePointer (0);
    auto* r = buf.getWritePointer (1);

    const bool flipped = (layer == Layer::amp ? params.ampFlip : layer == Layer::room ? params.roomFlip : false);
    flip[k].setTargetValue (flipped ? -1.0f : 1.0f);

    if (numOut == 1)
    {
        panL[k].setTargetValue (1.0f);
        panR[k].setTargetValue (1.0f);
        width[k].setTargetValue (1.0f);
    }
    else
    {
        // Balance-style pan with equal power: unity on both sides at the centre.
        const auto angle = (juce::jlimit (-1.0f, 1.0f, params.pan[k]) + 1.0f) * juce::MathConstants<float>::pi / 4.0f;
        panL[k].setTargetValue (juce::MathConstants<float>::sqrt2 * std::cos (angle));
        panR[k].setTargetValue (juce::MathConstants<float>::sqrt2 * std::sin (angle));
        width[k].setTargetValue (juce::jlimit (0.0f, 1.5f, params.width[k]));
    }

    for (int i = 0; i < n; ++i)
    {
        const auto f = flip[k].getNextValue();
        const auto w = width[k].getNextValue();
        const auto mid = 0.5f * (l[i] + r[i]) * f;
        const auto side = 0.5f * (l[i] - r[i]) * f * w;
        l[i] = (mid + side) * panL[k].getNextValue();
        r[i] = (mid - side) * panR[k].getNextValue();
    }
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

    // The In meter shows the level after the Input trim.
    notePeak (inputPeak[0], input.getMagnitude (0, 0, n));
    notePeak (inputPeak[1], input.getMagnitude (1, 0, n));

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
    ampPanel.skip (n);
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
    roomPanel.skip (n);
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
    {
        shapeLayer (*layers[(size_t) k], k, n, params);
        // The live part of the bar: the layer's own level, before its bar.
        notePeak (layerPeak[(size_t) k], juce::jmax (layers[(size_t) k]->getMagnitude (0, 0, n), layers[(size_t) k]->getMagnitude (1, 0, n)));
    }

    // 6. The amp's expected gain for each sample, from Drive (with the amp's own Drive ramp)
    //    and the voice's level curve. Level match uses it so a Drive move is matched at once.
    {
        const auto& voice = BuiltInSounds::get().ampVoice (amp.getActiveVoice());
        const auto inputDb = levelMatch.ampInputLevelDb() > -99.0f ? levelMatch.ampInputLevelDb() : -18.0f;
        const auto scaleDb = juce::Decibels::gainToDecibels (BuiltInSounds::modelInputScale);
        driveDb.setTargetValue (params.driveDb);
        for (int i = 0; i < n; ++i)
        {
            const auto d = driveDb.getNextValue();
            const auto at = inputDb + d + scaleDb;
            const auto g = std::exp ((d + voice.gainDbAt (at)) * 0.11512925f);   // 10^(dB/20)
            auto rho = voice.correlationAt (at);
            if (std::abs (rho) < 0.1f)
                rho = rho < 0.0f ? -0.1f : 0.1f;   // never divide by almost nothing
            ampGain[(size_t) i] = g;
            ampUnscale[(size_t) i] = 1.0f / g;
            ampCorrelation[(size_t) i] = rho;
            crossUnscale[(size_t) i] = 1.0f / rho;

            // The room hears the amp (before its bar), so it gets louder with Drive too: all of
            // it when it hears the amp alone, about half when it also hears the clean sound.
            // Eased over 0.1 s, as a room rings on after its input changes.
            const auto target = ! params.ampOn ? 1.0f : params.roomHearsClean ? 0.5f * (g * g + 1.0f) : g * g;
            roomPower = roomPower < 0.0f ? target : roomPower + roomEase * (target - roomPower);
            const auto rg = std::sqrt (roomPower);
            roomGain[(size_t) i] = rg;
            roomUnscale[(size_t) i] = 1.0f / rg;
        }
    }

    // 7. Level match measures the layers before their bars.
    levelMatch.analyse (input, { layers[0], layers[1], layers[2] }, { true, params.ampOn, params.roomOn },
                        ampUnscale.data(), roomUnscale.data(), crossUnscale.data(), ! params.ampStereo, numOut == 1, n);

    // 8. Bars, Mute and Solo, Level match and Output, sample by sample, and the sum.
    const auto bars = barTargets (params);
    const auto heard = heardTargets (params);
    for (int k = 0; k < numLayers; ++k)
    {
        barGain[(size_t) k].setTargetValue (bars[(size_t) k]);
        heardGain[(size_t) k].setTargetValue (heard[(size_t) k]);
    }
    matchOn.setTargetValue (params.levelMatch ? 1.0f : 0.0f);
    outputGain.setTargetValue (dsp::dbToGain (params.outputDb));

    mix.clear (0, n);
    auto* mixL = mix.getWritePointer (0);
    auto* mixR = mix.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        std::array<float, numLayers> b {};
        for (int k = 0; k < numLayers; ++k)
            b[(size_t) k] = barGain[(size_t) k].getNextValue();

        const auto match = levelMatch.gainAt (b[0], b[1], b[2], ampGain[(size_t) i], roomGain[(size_t) i], ampCorrelation[(size_t) i]);
        const auto on = matchOn.getNextValue();
        const auto shared = (1.0f + on * (match - 1.0f)) * outputGain.getNextValue();

        for (int k = 0; k < numLayers; ++k)
        {
            const auto g = b[(size_t) k] * heardGain[(size_t) k].getNextValue() * shared;
            auto* l = layers[(size_t) k]->getWritePointer (0);
            auto* r = layers[(size_t) k]->getWritePointer (1);
            l[i] *= g;
            r[i] *= g;
            mixL[i] += l[i];
            mixR[i] += r[i];
        }
    }
    levelMatch.publish();

    // 9. Bypass, then out. Extra outputs carry what each layer adds to the mix.
    bypassMix.setTargetValue (params.bypass ? 1.0f : 0.0f);
    const auto* dryL = dry.getReadPointer (0);
    const auto* dryR = dry.getReadPointer (1);
    float peakL = 0.0f, peakR = 0.0f;
    const auto written = scopeWritten.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const auto m = bypassMix.getNextValue();
        const auto l = mixL[i] + m * (dryL[i] - mixL[i]);
        const auto r = mixR[i] + m * (dryR[i] - mixR[i]);

        // The display: each layer as heard (none while bypassed), and what goes out, in mono.
        const auto at = (written + (juce::uint32) i) & (juce::uint32) (scopeSize - 1);
        for (int k = 0; k < numLayers; ++k)
            (*scope)[(size_t) k][at].store ((1.0f - m) * 0.5f * (layers[(size_t) k]->getSample (0, i) + layers[(size_t) k]->getSample (1, i)),
                                         std::memory_order_relaxed);
        (*scope)[numLayers][at].store (0.5f * (l + r), std::memory_order_relaxed);

        if (numOut == 1)
        {
            const auto mono = 0.5f * (l + r);
            out[0][offset + i] = mono;
            peakL = juce::jmax (peakL, std::abs (mono));
        }
        else
        {
            out[0][offset + i] = l;
            out[1][offset + i] = r;
            peakL = juce::jmax (peakL, std::abs (l));
            peakR = juce::jmax (peakR, std::abs (r));
        }

        for (int k = 0; k < numLayers; ++k)
        {
            if (extra[(size_t) k] == nullptr)
                continue;
            extra[(size_t) k][0][offset + i] = (1.0f - m) * layers[(size_t) k]->getSample (0, i);
            extra[(size_t) k][1][offset + i] = (1.0f - m) * layers[(size_t) k]->getSample (1, i);
        }
    }

    scopeWritten.store (written + (juce::uint32) n, std::memory_order_release);

    // The Out meter shows what leaves the plugin.
    notePeak (outputPeak[0], peakL);
    notePeak (outputPeak[1], numOut == 1 ? peakL : peakR);
}
} // namespace splitmix
