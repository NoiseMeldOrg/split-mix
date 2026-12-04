#include "Engine.h"
#include "BuiltInSounds.h"

#include <cmath>

namespace splitmix
{
//==============================================================================
// Works off the audio thread for it: builds new impulse responses when the room, the room Size
// or the cabinet changes, makes the user's capture file ready, hands over the measured curve of
// the user's amp plugin, and deletes what the audio thread gives back. All through the stages'
// mailboxes, so the audio thread never takes memory, frees it or waits.
class Engine::IrWorker final : public juce::Thread
{
public:
    IrWorker (Engine& e) : juce::Thread ("Split Mix IR worker"), engine (e) {}
    ~IrWorker() override { stopThread (-1); }

    void request (const EngineParams& p) noexcept
    {
        wantedAmpVoice.store (p.ampVoice, std::memory_order_relaxed);
        wantedRoomVoice.store (p.roomVoice, std::memory_order_relaxed);
        wantedRoomSize.store (p.roomSize, std::memory_order_relaxed);
        wantedRoomStretch.store (p.roomStretch, std::memory_order_relaxed);
        wantedRoomFile.store (p.roomSource == Source::file, std::memory_order_relaxed);
        wantedCab.store (p.cab, std::memory_order_relaxed);
    }

    // Called by prepare, with the worker stopped: what the stages were just loaded with.
    void setBuilt (const EngineParams& p, const UserData& data)
    {
        builtAmpVoice = BuiltInSounds::get().clampAmpChoice (p.ampVoice);
        builtRoomVoice = p.roomVoice;
        builtRoomFile = p.roomSource == Source::file ? data.roomVersion : -1;
        builtRoomSize = p.roomSize;
        builtRoomStretch = p.roomStretch;
        builtCab = p.cab;
        builtCabFile = data.cabVersion;
        builtCapture = data.captureVersion;
        builtCurve = data.curveVersion;
        request (p);
    }

    void run() override
    {
        const auto& sounds = BuiltInSounds::get();

        while (! threadShouldExit())
        {
            wait (40);

            UserData data;
            {
                const juce::ScopedLock sl (engine.userLock);
                data = engine.user;
            }

            // The room: a built-in recording or the user's file, shaped by Size and Stretch.
            const auto rv = wantedRoomVoice.load (std::memory_order_relaxed);
            const auto rs = wantedRoomSize.load (std::memory_order_relaxed);
            const auto rst = juce::jlimit (0.5f, 2.0f, wantedRoomStretch.load (std::memory_order_relaxed));
            const auto fromFile = wantedRoomFile.load (std::memory_order_relaxed) && data.room != nullptr;
            const auto fileKey = fromFile ? data.roomVersion : -1;
            auto& roomBox = engine.roomStage.roomMailbox();
            if ((fileKey != builtRoomFile || (! fromFile && rv != builtRoomVoice)
                 || std::abs (rs - builtRoomSize) > 0.004f || std::abs (rst - builtRoomStretch) > 0.005f)
                && roomBox.state.load (std::memory_order_acquire) == dsp::IrMailbox::free)
            {
                const auto& ir = fromFile ? data.room->ir : sounds.room (rv);
                roomBox.buffer = RoomStage::shapeRoom (ir, rs, rst);
                roomBox.sampleRate = ir.sampleRate / (double) rst;
                roomBox.tailSeconds = (float) ((double) roomBox.buffer.getNumSamples() / roomBox.sampleRate);
                roomBox.state.store (dsp::IrMailbox::ready, std::memory_order_release);
                builtRoomVoice = rv;
                builtRoomFile = fileKey;
                builtRoomSize = rs;
                builtRoomStretch = rst;
            }

            // The cabinet: built in, or the user's cab file (choice 4).
            const auto cab = wantedCab.load (std::memory_order_relaxed);
            auto& cabBox = engine.amp.cabMailbox();
            const bool cabFileChanged = cab == 4 && data.cabVersion != builtCabFile;
            if ((cab != builtCab || cabFileChanged) && cabBox.state.load (std::memory_order_acquire) == dsp::IrMailbox::free)
            {
                const auto* ir = cab == 4 ? (data.cab != nullptr ? &data.cab->ir : nullptr) : sounds.cab (cab);
                if (ir != nullptr)
                {
                    cabBox.buffer = ir->buffer;
                    cabBox.sampleRate = ir->sampleRate;
                    cabBox.state.store (dsp::IrMailbox::ready, std::memory_order_release);
                }
                builtCab = cab;
                builtCabFile = data.cabVersion;
            }

            // The built-in amp voice: built off the audio thread so only one voice lives in RAM.
            const auto av = sounds.clampAmpChoice (wantedAmpVoice.load (std::memory_order_relaxed));
            auto& builtInBox = engine.amp.builtInVoiceBox();
            if (builtInBox.state.load (std::memory_order_acquire) == builtInBox.taken)
            {
                builtInBox.item.reset();
                builtInBox.state.store (builtInBox.empty, std::memory_order_release);
            }
            if (av != builtAmpVoice && builtInBox.state.load (std::memory_order_acquire) == builtInBox.empty)
            {
                builtInBox.item = engine.amp.makeBuiltInVoice (av);
                builtInBox.state.store (builtInBox.ready, std::memory_order_release);
                builtAmpVoice = av;
            }

            // The user's capture file, made ready for the DAW's rate. What comes back is deleted here.
            auto& voiceBox = engine.amp.userVoiceBox();
            if (voiceBox.state.load (std::memory_order_acquire) == voiceBox.taken)
            {
                voiceBox.item.reset();
                voiceBox.state.store (voiceBox.empty, std::memory_order_release);
            }
            if (data.captureVersion != builtCapture && voiceBox.state.load (std::memory_order_acquire) == voiceBox.empty)
            {
                voiceBox.item = engine.amp.makeUserVoice (data.capture);
                voiceBox.state.store (voiceBox.ready, std::memory_order_release);
                builtCapture = data.captureVersion;
            }

            // The measured curve of the user's amp plugin.
            auto& curveBox = engine.amp.pluginCurveBox();
            if (curveBox.state.load (std::memory_order_acquire) == curveBox.taken)
            {
                curveBox.item = {};
                curveBox.state.store (curveBox.empty, std::memory_order_release);
            }
            if (data.curveVersion != builtCurve && curveBox.state.load (std::memory_order_acquire) == curveBox.empty)
            {
                curveBox.item = data.pluginCurve;
                curveBox.state.store (curveBox.ready, std::memory_order_release);
                builtCurve = data.curveVersion;
            }
        }
    }

private:
    Engine& engine;
    std::atomic<int> wantedAmpVoice { 0 }, wantedRoomVoice { 0 }, wantedCab { 2 };
    std::atomic<bool> wantedRoomFile { false };
    std::atomic<float> wantedRoomSize { 0.5f }, wantedRoomStretch { 1.0f };
    int builtAmpVoice = -1, builtRoomVoice = -1, builtRoomFile = -1, builtCab = -1, builtCabFile = -1, builtCapture = -1, builtCurve = -1;
    float builtRoomSize = -1.0f, builtRoomStretch = -1.0f;
};

//==============================================================================
Engine::Unpredicted::Unpredicted (const EngineParams& p, int swapCount, bool ampCurveKnown) noexcept
    : blindDrive (ampCurveKnown ? 0.0f : p.driveDb), pan (p.pan), width (p.width),
      ampFilter (p.ampFilter), ampTone (p.ampTone), roomSize (p.roomSize), roomTone (p.roomTone),
      roomFilter (p.roomFilter), roomStretch (p.roomStretch),
      cab (p.cab), ampVoice (p.ampVoice), roomVoice (p.roomVoice), swaps (swapCount),
      ampSource (p.ampSource), roomSource (p.roomSource),
      cabFileLoaded (p.cabFileLoaded), ampFlip (p.ampFlip), ampStereo (p.ampStereo), roomFlip (p.roomFlip),
      roomHearsClean (p.roomHearsClean), ampOn (p.ampOn), roomOn (p.roomOn),
      soundStamp (p.soundStamp)
{
}

bool Engine::Unpredicted::operator== (const Unpredicted& o) const noexcept
{
    const auto same = [] (float a, float b) { return juce::exactlyEqual (a, b); };
    for (size_t k = 0; k < (size_t) numLayers; ++k)
        if (! same (pan[k], o.pan[k]) || ! same (width[k], o.width[k]))
            return false;
    return same (blindDrive, o.blindDrive) && same (ampFilter, o.ampFilter) && same (ampTone, o.ampTone) && same (roomSize, o.roomSize)
        && same (roomTone, o.roomTone) && same (roomFilter, o.roomFilter) && same (roomStretch, o.roomStretch)
        && cab == o.cab && ampVoice == o.ampVoice && roomVoice == o.roomVoice && swaps == o.swaps
        && ampSource == o.ampSource && roomSource == o.roomSource
        && cabFileLoaded == o.cabFileLoaded && ampFlip == o.ampFlip && ampStereo == o.ampStereo && roomFlip == o.roomFlip
        && roomHearsClean == o.roomHearsClean && ampOn == o.ampOn && roomOn == o.roomOn
        && soundStamp == o.soundStamp;
}

Engine::Engine() : worker (std::make_unique<IrWorker> (*this)), scope (std::make_unique<ScopeRing>()) {}

Engine::~Engine()
{
    worker->stopThread (-1);
}

void Engine::release()
{
    worker->stopThread (-1);
    prepared = false;
}

void Engine::setExternal (int layer, ExternalProcessor* plugin) noexcept
{
    if (layer == Layer::amp)
        amp.setExternal (plugin);
    else if (layer == Layer::room)
        roomStage.setExternal (plugin);
}

void Engine::setUserRoom (std::shared_ptr<const UserImpulse> file)
{
    const juce::ScopedLock sl (userLock);
    user.room = std::move (file);
    ++user.roomVersion;
}

void Engine::setUserCab (std::shared_ptr<const UserImpulse> file)
{
    const juce::ScopedLock sl (userLock);
    user.cab = std::move (file);
    ++user.cabVersion;
}

void Engine::setUserCapture (std::shared_ptr<const UserCapture> file)
{
    const juce::ScopedLock sl (userLock);
    user.capture = std::move (file);
    ++user.captureVersion;
}

void Engine::setPluginCurve (AmpCurve curve)
{
    const juce::ScopedLock sl (userLock);
    user.pluginCurve = std::move (curve);
    ++user.curveVersion;
}

void Engine::prepare (double sampleRate, int numInputChannels, int numOutputChannels, const EngineParams& params)
{
    worker->stopThread (-1);
    resetPending.store (false, std::memory_order_relaxed);
    wasAmpRunning = params.ampOn;
    wasRoomRunning = params.roomOn;

    rate = sampleRate;
    numIn = juce::jlimit (1, 2, numInputChannels);
    numOut = juce::jlimit (1, 2, numOutputChannels);

    UserData data;
    {
        const juce::ScopedLock sl (userLock);
        data = user;
    }

    const auto& sounds = BuiltInSounds::get();
    const auto* cabIr = params.cab == 4 ? (data.cab != nullptr ? &data.cab->ir : nullptr) : sounds.cab (params.cab);
    const auto& roomIr = params.roomSource == Source::file && data.room != nullptr ? data.room->ir : sounds.room (params.roomVoice);

    amp.prepare (rate, maxChunk, params, cabIr, data.capture);
    roomStage.prepare (rate, maxChunk, params, roomIr);
    levelMatch.prepare (rate);
    lastUnpredicted = Unpredicted (params, amp.getSwapCount() + roomStage.getSwapCount(), ! amp.activeCurve().isEmpty());

    for (auto* b : { &input, &dry, &cleanBuf, &cleanForRoom, &ampBuf, &roomBuf, &mix, &inputLate })
        b->setSize (2, maxChunk, false, true, false);

    // Room for each slot's delay, up to a second each.
    maxSlotDelay = (int) std::ceil (rate * maxSlotDelaySeconds);
    cleanDelay.prepare (2, 2 * maxSlotDelay);
    dryDelay.prepare (2, 2 * maxSlotDelay);
    ampWait.prepare (2, maxSlotDelay);
    ampPad.prepare (2, maxSlotDelay);
    roomPad.prepare (2, maxSlotDelay);
    driveWait.prepare (1, 2 * maxSlotDelay);
    driveWait.push (0, params.driveDb);
    for (int i = 0; i < driveWait.maxDelay(); ++i)
    {
        driveWait.push (0, params.driveDb);
        driveWait.advance();
    }

    const auto ownAmp = juce::jlimit (0, maxSlotDelay, amp.getLatencySamples (params));
    const auto ownRoom = params.roomSource == Source::plugin ? juce::jlimit (0, maxSlotDelay, params.roomPluginLatency) : 0;
    alignAmp = juce::jlimit (0, maxSlotDelay, juce::jmax (ownAmp, params.ampAlign));
    alignRoom = juce::jlimit (0, maxSlotDelay, juce::jmax (ownRoom, params.roomAlign));
    activePadAmp = alignAmp - ownAmp;
    activePadRoom = alignRoom - ownRoom;
    latencyNow.store (alignAmp + alignRoom, std::memory_order_relaxed);

    const auto setUp = [this] (auto& s, float value, double seconds = rampSeconds)
    {
        s.reset (rate, seconds);
        s.setCurrentAndTargetValue (value);
    };

    setUp (alignGain, 1.0f, 0.015);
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

    worker->setBuilt (params, data);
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

std::array<std::array<float, 2>, numLayers> Engine::takeLayerPeaks() noexcept
{
    std::array<std::array<float, 2>, numLayers> peaks {};
    for (size_t k = 0; k < (size_t) numLayers; ++k)
        for (size_t ch = 0; ch < 2; ++ch)
            peaks[k][ch] = layerPeak[k][ch].exchange (0.0f, std::memory_order_relaxed);
    return peaks;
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
    // Host transport reset: clear audio state without wiping Level match's loudness memory.
    if (resetPending.exchange (false, std::memory_order_acq_rel))
    {
        cleanDelay.reset();
        dryDelay.reset();
        ampWait.reset();
        ampPad.reset();
        roomPad.reset();
        amp.clearAudioState();
        roomStage.clearAudioState();
    }

    // 0. The delays to line up to: what the amp and the room add now, padded up to the larger
    //    delay of A and B. A change (including a pad-only change) dips the output to zero,
    //    switches, and comes back, so the jump in time is never heard as a click.
    {
        const auto ownAmp = juce::jlimit (0, maxSlotDelay, amp.getLatencySamples (params));
        const auto ownRoom = roomStage.isPluginActive() ? juce::jlimit (0, maxSlotDelay, params.roomPluginLatency) : 0;
        const auto wantAmp = juce::jlimit (0, maxSlotDelay, juce::jmax (ownAmp, params.ampAlign));
        const auto wantRoom = juce::jlimit (0, maxSlotDelay, juce::jmax (ownRoom, params.roomAlign));
        const auto wantPadAmp = wantAmp - ownAmp;
        const auto wantPadRoom = wantRoom - ownRoom;
        const bool changed = wantAmp != alignAmp || wantRoom != alignRoom
                          || wantPadAmp != activePadAmp || wantPadRoom != activePadRoom;
        if (changed && ! alignGain.isSmoothing() && alignGain.getCurrentValue() <= 0.0f)
        {
            alignAmp = wantAmp;
            alignRoom = wantRoom;
            activePadAmp = wantPadAmp;
            activePadRoom = wantPadRoom;
            latencyNow.store (alignAmp + alignRoom, std::memory_order_relaxed);
        }
        alignGain.setTargetValue (wantAmp != alignAmp || wantRoom != alignRoom
                                  || wantPadAmp != activePadAmp || wantPadRoom != activePadRoom ? 0.0f : 1.0f);
    }
    const auto total = alignAmp + alignRoom;

    // 1. Input, as two channels, with the Input trim.
    // Guard against NaN, Inf, and extreme spikes before anything enters delay lines or filters.
    input.copyFrom (0, 0, in[0] + offset, n);
    input.copyFrom (1, 0, in[numIn > 1 ? 1 : 0] + offset, n);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = input.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            const auto v = d[i];
            d[i] = std::isfinite (v) ? juce::jlimit (-16.0f, 16.0f, v) : 0.0f;
        }
    }

    // The untouched input, delayed like the processed sound, for bypass.
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            dryDelay.push (ch, input.getSample (ch, i));
            dry.setSample (ch, i, dryDelay.tap (ch, total));
        }
        dryDelay.advance();
    }

    inputGain.setTargetValue (dsp::dbToGain (params.inputDb));
    inputGain.applyGain (input, n);

    // The In meter shows the level after the Input trim.
    notePeak (inputPeak[0], input.getMagnitude (0, 0, n));
    notePeak (inputPeak[1], input.getMagnitude (1, 0, n));

    // 2. Clean: waits as long as the amp takes for the room's feed, and as long as the amp and
    //    the room take for the Clean layer.
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            cleanDelay.push (ch, input.getSample (ch, i));
            cleanForRoom.setSample (ch, i, cleanDelay.tap (ch, alignAmp));
            cleanBuf.setSample (ch, i, cleanDelay.tap (ch, total));
            inputLate.setSample (ch, i, cleanBuf.getSample (ch, i));
        }
        cleanDelay.advance();
    }

    // 3. Amp. Switched off, it stops (after its fade).
    ampPanel.setTargetValue (params.ampOn ? 1.0f : 0.0f);
    const bool ampRunning = params.ampOn || ampPanel.getCurrentValue() > 0.0f;
    ampPanel.skip (n);
    if (ampRunning)
    {
        ampBuf.copyFrom (0, 0, input, 0, 0, n);
        ampBuf.copyFrom (1, 0, input, 1, 0, n);
        amp.process (ampBuf, n, params, offset);
    }
    else
    {
        if (wasAmpRunning)
            amp.clearAudioState();
        ampBuf.clear (0, n);
    }
    wasAmpRunning = ampRunning;

    // Pad the amp output so a shorter side lines up with the other side's delay (before the room hears it).
    // Always pushed and advanced so stale audio never freezes when the amp is off.
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            ampPad.push (ch, ampBuf.getSample (ch, i));
            if (activePadAmp > 0)
                ampBuf.setSample (ch, i, ampPad.tap (ch, activePadAmp));
        }
        ampPad.advance();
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
                roomBuf.getWritePointer (ch)[i] = a * ampBuf.getSample (ch, i) + c * cleanForRoom.getSample (ch, i);
        }
        roomStage.process (roomBuf, n, params, offset);
    }
    else
    {
        if (wasRoomRunning)
            roomStage.clearAudioState();
        feedAmp.skip (n);
        feedClean.skip (n);
        roomBuf.clear (0, n);
    }
    wasRoomRunning = roomRunning;

    // Pad the room output so a shorter side lines up with the other side's delay.
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            roomPad.push (ch, roomBuf.getSample (ch, i));
            if (activePadRoom > 0)
                roomBuf.setSample (ch, i, roomPad.tap (ch, activePadRoom));
        }
        roomPad.advance();
    }

    // The Amp layer waits for the room (after the room heard it). Always written, so a new
    // wait has the sound that came before it.
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            ampWait.push (ch, ampBuf.getSample (ch, i));
            ampBuf.setSample (ch, i, ampWait.tap (ch, alignRoom));
        }
        ampWait.advance();
    }

    // 5. Each layer: Flip, Width, Pan.
    std::array<juce::AudioBuffer<float>*, numLayers> layers { &cleanBuf, &ampBuf, &roomBuf };
    for (int k = 0; k < numLayers; ++k)
    {
        shapeLayer (*layers[(size_t) k], k, n, params);
    }

    // 6. The amp's expected gain for each sample, from Drive (with the amp's own Drive ramp)
    //    and the voice's level curve. Level match uses it so a Drive move is matched at once.
    //    The Drive value waits as long as the Amp layer does, so it meets the sound it shaped.
    {
        const auto& voice = amp.activeCurve();
        const auto inputDb = levelMatch.ampInputLevelDb() > -99.0f ? levelMatch.ampInputLevelDb() : -18.0f;
        const auto scaleDb = amp.activeInputScaleDb();
        driveDb.setTargetValue (params.driveDb);
        for (int i = 0; i < n; ++i)
        {
            driveWait.push (0, driveDb.getNextValue());
            const auto d = driveWait.tap (0, total);
            driveWait.advance();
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

    // 7. Level match measures the layers before their bars, against the input as late as they
    //    are: with a plugin that adds delay, a phrase's start is not counted before it is heard.
    //    A change it cannot calculate (anything in `Unpredicted`) makes it catch up fast.
    {
        const Unpredicted now (params, amp.getSwapCount() + roomStage.getSwapCount(), ! amp.activeCurve().isEmpty());
        if (! (now == lastUnpredicted))
        {
            lastUnpredicted = now;
            levelMatch.soundChanged();
        }
    }
    levelMatch.analyse (inputLate, { layers[0], layers[1], layers[2] }, { true, params.ampOn, params.roomOn },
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
    std::array<std::array<float, 2>, numLayers> heardPeak {};   // each layer as heard, for its bar's meter
    const auto written = scopeWritten.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const auto m = bypassMix.getNextValue();
        const auto align = alignGain.getNextValue();
        const auto l = (mixL[i] + m * (dryL[i] - mixL[i])) * align;
        const auto r = (mixR[i] + m * (dryR[i] - mixR[i])) * align;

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
            // What this layer adds to the mix: its bar's meter shows it, and its extra output carries it.
            const auto heardL = (1.0f - m) * align * layers[(size_t) k]->getSample (0, i);
            const auto heardR = (1.0f - m) * align * layers[(size_t) k]->getSample (1, i);
            auto& loudest = heardPeak[(size_t) k];
            if (numOut == 1)
            {
                loudest[0] = juce::jmax (loudest[0], std::abs (0.5f * (heardL + heardR)));
            }
            else
            {
                loudest[0] = juce::jmax (loudest[0], std::abs (heardL));
                loudest[1] = juce::jmax (loudest[1], std::abs (heardR));
            }

            if (extra[(size_t) k] == nullptr)
                continue;
            extra[(size_t) k][0][offset + i] = heardL;
            extra[(size_t) k][1][offset + i] = heardR;
        }
    }

    scopeWritten.store (written + (juce::uint32) n, std::memory_order_release);

    // The Out meter shows what leaves the plugin. Each mix bar's meter shows its layer in it.
    notePeak (outputPeak[0], peakL);
    notePeak (outputPeak[1], numOut == 1 ? peakL : peakR);
    for (size_t k = 0; k < (size_t) numLayers; ++k)
    {
        notePeak (layerPeak[k][0], heardPeak[k][0]);
        notePeak (layerPeak[k][1], numOut == 1 ? heardPeak[k][0] : heardPeak[k][1]);
    }
}
} // namespace splitmix
