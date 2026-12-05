#include "Engine.h"
#include "BuiltInSounds.h"

#include <cmath>

namespace splitmix
{
//==============================================================================
// Works off the audio thread for both A and B sides: builds impulse responses, built-in amp voices
// lazily, user captures, and plugin curves, handing them over through lock-free mailboxes.
// Side B (index 1) stays completely unloaded until hasSideB is true and Side B diverges from Side A.
class Engine::IrWorker final : public juce::Thread
{
public:
    IrWorker (Engine& e) : juce::Thread ("Split Mix IR worker"), engine (e) {}
    ~IrWorker() override { stopThread (-1); }

    struct WantedSide
    {
        std::atomic<int> ampVoice { 0 }, roomVoice { 0 }, cab { 2 };
        std::atomic<int> ampSource { 0 }, roomSource { 0 };
        std::atomic<bool> roomFile { false };
        std::atomic<float> roomSize { 0.5f }, roomStretch { 1.0f };
    };

    struct BuiltSide
    {
        int ampVoice = -1, roomVoice = -1, roomFile = -1, cab = -1, cabFile = -1, capture = -1, curve = -1;
        float roomSize = -1.0f, roomStretch = -1.0f;
    };

    void request (const EngineParams& p) noexcept
    {
        wantedHasSideB.store (p.hasSideB, std::memory_order_relaxed);
        const bool sameBuiltInAmp = p.hasSideB && p.ampSource == Source::builtIn && p.sideB.ampSource == Source::builtIn
                                 && p.ampVoice == p.sideB.ampVoice && p.cab == p.sideB.cab
                                 && (p.cab != 4 || p.cabFileId == p.sideB.cabFileId);
        wantedNeedSideBAmpVoice.store (p.hasSideB && p.sideB.ampSource == Source::builtIn && ! sameBuiltInAmp,
                                       std::memory_order_relaxed);
        for (int s = 0; s < 2; ++s)
        {
            const auto& side = p.side (s);
            auto& w = wanted[(size_t) s];
            w.ampVoice.store (side.ampVoice, std::memory_order_relaxed);
            w.roomVoice.store (side.roomVoice, std::memory_order_relaxed);
            w.roomSize.store (side.roomSize, std::memory_order_relaxed);
            w.roomStretch.store (side.roomStretch, std::memory_order_relaxed);
            w.roomFile.store (side.roomSource == Source::file, std::memory_order_relaxed);
            w.cab.store (side.cab, std::memory_order_relaxed);
            w.ampSource.store ((int) side.ampSource, std::memory_order_relaxed);
            w.roomSource.store ((int) side.roomSource, std::memory_order_relaxed);
        }
    }

    // Called by prepare, with the worker stopped: what the stages were just loaded with.
    void setBuilt (const EngineParams& p, const std::array<UserData, 2>& data)
    {
        const auto& sounds = BuiltInSounds::get();
        for (int s = 0; s < 2; ++s)
        {
            const auto& side = p.side (s);
            auto& b = built[(size_t) s];
            // Only mark built[s].ampVoice as built if amp[s] actually holds a loaded built-in model!
            b.ampVoice = engine.amp[(size_t) s].hasBuiltInVoice() ? sounds.clampAmpChoice (side.ampVoice) : -1;
            b.roomVoice = side.roomVoice;
            b.roomFile = side.roomSource == Source::file ? data[(size_t) s].roomVersion : -1;
            b.roomSize = side.roomSize;
            b.roomStretch = side.roomStretch;
            b.cab = side.cab;
            b.cabFile = data[(size_t) s].cabVersion;
            b.capture = data[(size_t) s].captureVersion;
            b.curve = data[(size_t) s].curveVersion;
        }
        request (p);
    }

    void run() override
    {
        const auto& sounds = BuiltInSounds::get();

        while (! threadShouldExit())
        {
            wait (40);

            std::array<UserData, 2> data;
            {
                const juce::ScopedLock sl (engine.userLock);
                data = engine.user;
            }

            const bool sideBActive = wantedHasSideB.load (std::memory_order_relaxed);
            const int sidesToService = sideBActive ? 2 : 1;

            for (int s = 0; s < sidesToService; ++s)
            {
                auto& w = wanted[(size_t) s];
                auto& b = built[(size_t) s];
                const auto& d = data[(size_t) s];
                auto& ampStage = engine.amp[(size_t) s];
                auto& rStage = engine.roomStage[(size_t) s];

                // The room: a built-in recording or the user's file, shaped by Size and Stretch.
                const auto rv = w.roomVoice.load (std::memory_order_relaxed);
                const auto rs = w.roomSize.load (std::memory_order_relaxed);
                const auto rst = juce::jlimit (0.5f, 2.0f, w.roomStretch.load (std::memory_order_relaxed));
                const auto fromFile = w.roomFile.load (std::memory_order_relaxed) && d.room != nullptr;
                const auto fileKey = fromFile ? d.roomVersion : -1;
                auto& roomBox = rStage.roomMailbox();
                if ((fileKey != b.roomFile || (! fromFile && rv != b.roomVoice)
                     || std::abs (rs - b.roomSize) > 0.004f || std::abs (rst - b.roomStretch) > 0.005f)
                    && roomBox.state.load (std::memory_order_acquire) == dsp::IrMailbox::free)
                {
                    const auto& ir = fromFile ? d.room->ir : sounds.room (rv);
                    roomBox.buffer = RoomStage::shapeRoom (ir, rs, rst);
                    roomBox.sampleRate = ir.sampleRate / (double) rst;
                    roomBox.tailSeconds = (float) ((double) roomBox.buffer.getNumSamples() / roomBox.sampleRate);
                    roomBox.state.store (dsp::IrMailbox::ready, std::memory_order_release);
                    b.roomVoice = rv;
                    b.roomFile = fileKey;
                    b.roomSize = rs;
                    b.roomStretch = rst;
                }

                // The cabinet: built in, or the user's cab file (choice 4).
                const auto cab = w.cab.load (std::memory_order_relaxed);
                auto& cabBox = ampStage.cabMailbox();
                const bool cabFileChanged = cab == 4 && d.cabVersion != b.cabFile;
                if ((cab != b.cab || cabFileChanged) && cabBox.state.load (std::memory_order_acquire) == dsp::IrMailbox::free)
                {
                    const auto* ir = cab == 4 ? (d.cab != nullptr ? &d.cab->ir : nullptr) : sounds.cab (cab);
                    if (ir != nullptr)
                    {
                        cabBox.buffer = ir->buffer;
                        cabBox.sampleRate = ir->sampleRate;
                        cabBox.state.store (dsp::IrMailbox::ready, std::memory_order_release);
                    }
                    b.cab = cab;
                    b.cabFile = d.cabVersion;
                }

                // The built-in amp voice: built off-thread. Side B only loads a NAM model if it actually
                // uses a different built-in voice from Side A, keeping memory footprint small.
                const auto av = sounds.clampAmpChoice (w.ampVoice.load (std::memory_order_relaxed));
                auto& builtInBox = ampStage.builtInVoiceBox();
                if (builtInBox.state.load (std::memory_order_acquire) == builtInBox.taken)
                {
                    builtInBox.item.reset();
                    builtInBox.state.store (builtInBox.empty, std::memory_order_release);
                }
                const bool wantVoiceHere = (s == 0) || wantedNeedSideBAmpVoice.load (std::memory_order_relaxed);
                if (wantVoiceHere && av != b.ampVoice && builtInBox.state.load (std::memory_order_acquire) == builtInBox.empty)
                {
                    builtInBox.item = ampStage.makeBuiltInVoice (av);
                    builtInBox.state.store (builtInBox.ready, std::memory_order_release);
                    b.ampVoice = av;
                }

                // The user's capture file, made ready for the DAW's rate.
                auto& voiceBox = ampStage.userVoiceBox();
                if (voiceBox.state.load (std::memory_order_acquire) == voiceBox.taken)
                {
                    voiceBox.item.reset();
                    voiceBox.state.store (voiceBox.empty, std::memory_order_release);
                }
                if (d.captureVersion != b.capture && voiceBox.state.load (std::memory_order_acquire) == voiceBox.empty)
                {
                    voiceBox.item = ampStage.makeUserVoice (d.capture);
                    voiceBox.state.store (voiceBox.ready, std::memory_order_release);
                    b.capture = d.captureVersion;
                }

                // The measured curve of the user's amp plugin.
                auto& curveBox = ampStage.pluginCurveBox();
                if (curveBox.state.load (std::memory_order_acquire) == curveBox.taken)
                {
                    curveBox.item = {};
                    curveBox.state.store (curveBox.empty, std::memory_order_release);
                }
                if (d.curveVersion != b.curve && curveBox.state.load (std::memory_order_acquire) == curveBox.empty)
                {
                    curveBox.item = d.pluginCurve;
                    curveBox.state.store (curveBox.ready, std::memory_order_release);
                    b.curve = d.curveVersion;
                }
            }
        }
    }

private:
    Engine& engine;
    std::atomic<bool> wantedHasSideB { false }, wantedNeedSideBAmpVoice { false };
    std::array<WantedSide, 2> wanted;
    std::array<BuiltSide, 2> built;
};

//==============================================================================
Engine::Unpredicted::Unpredicted (const SideEngineParams& eff, const EngineParams& full, int swapCount,
                                  bool ampCurveKnown, int mBucket) noexcept
    : blindDrive (ampCurveKnown ? 0.0f : eff.driveDb), pan (eff.pan), width (eff.width),
      ampFilter (eff.ampFilter), ampTone (eff.ampTone), roomSize (eff.roomSize), roomTone (eff.roomTone),
      roomFilter (eff.roomFilter), roomStretch (eff.roomStretch),
      roomSendClean (eff.roomSendClean), roomSendAmp (eff.roomSendAmp),
      cab (eff.cab), ampVoice (eff.ampVoice), roomVoice (eff.roomVoice), swaps (swapCount), morphBucket (mBucket),
      ampSource (eff.ampSource), roomSource (eff.roomSource),
      cabFileLoaded (eff.cabFileLoaded), ampFlip (eff.ampFlip), ampStereo (eff.ampStereo), roomFlip (eff.roomFlip),
      ampOn (eff.ampOn), roomOn (eff.roomOn),
      soundStamp (full.soundStamp)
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
        && same (roomSendClean, o.roomSendClean) && same (roomSendAmp, o.roomSendAmp)
        && cab == o.cab && ampVoice == o.ampVoice && roomVoice == o.roomVoice && swaps == o.swaps && morphBucket == o.morphBucket
        && ampSource == o.ampSource && roomSource == o.roomSource
        && cabFileLoaded == o.cabFileLoaded && ampFlip == o.ampFlip && ampStereo == o.ampStereo && roomFlip == o.roomFlip
        && ampOn == o.ampOn && roomOn == o.roomOn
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
    for (size_t ch = 0; ch < 2; ++ch)
    {
        lastInputPeak[ch].store (0.0f, std::memory_order_relaxed);
        lastOutputPeak[ch].store (0.0f, std::memory_order_relaxed);
        for (size_t k = 0; k < (size_t) numLayers; ++k)
            lastLayerPeak[k][ch].store (0.0f, std::memory_order_relaxed);
    }
}

float Engine::getRoomTailSeconds() const noexcept
{
    const float t0 = roomStage[0].getTailSeconds();
    return hasSideBAtomic.load (std::memory_order_relaxed)
        ? juce::jmax (t0, roomStage[1].getTailSeconds())
        : t0;
}

float Engine::getRoomTailSeconds (int side) const noexcept
{
    return roomStage[(size_t) juce::jlimit (0, 1, side)].getTailSeconds();
}

void Engine::setExternal (int side, int layer, ExternalProcessor* plugin) noexcept
{
    const auto s = (size_t) juce::jlimit (0, 1, side);
    if (layer == Layer::amp)
        amp[s].setExternal (plugin);
    else if (layer == Layer::room)
        roomStage[s].setExternal (plugin);
}

void Engine::setUserRoom (int side, std::shared_ptr<const UserImpulse> file)
{
    const juce::ScopedLock sl (userLock);
    auto& u = user[(size_t) juce::jlimit (0, 1, side)];
    u.room = std::move (file);
    ++u.roomVersion;
}

void Engine::setUserCab (int side, std::shared_ptr<const UserImpulse> file)
{
    const juce::ScopedLock sl (userLock);
    auto& u = user[(size_t) juce::jlimit (0, 1, side)];
    u.cab = std::move (file);
    ++u.cabVersion;
}

void Engine::setUserCapture (int side, std::shared_ptr<const UserCapture> file)
{
    const juce::ScopedLock sl (userLock);
    auto& u = user[(size_t) juce::jlimit (0, 1, side)];
    u.capture = std::move (file);
    ++u.captureVersion;
}

void Engine::setPluginCurve (int side, AmpCurve curve)
{
    const juce::ScopedLock sl (userLock);
    auto& u = user[(size_t) juce::jlimit (0, 1, side)];
    u.pluginCurve = std::move (curve);
    ++u.curveVersion;
}

SideEngineParams Engine::blendParams (const SideEngineParams& a, const SideEngineParams& b, float m) noexcept
{
    const auto lerp = [m] (float x, float y) noexcept { return x + (y - x) * m; };
    SideEngineParams out = (m >= 0.5f) ? b : a;
    for (size_t k = 0; k < (size_t) numLayers; ++k)
    {
        out.level[k] = lerp (a.level[k], b.level[k]);
        out.pan[k]   = lerp (a.pan[k],   b.pan[k]);
        out.width[k] = lerp (a.width[k], b.width[k]);
    }
    out.inputDb        = lerp (a.inputDb,        b.inputDb);
    out.outputDb       = lerp (a.outputDb,       b.outputDb);
    out.ampFilter      = lerp (a.ampFilter,      b.ampFilter);
    out.driveDb        = lerp (a.driveDb,        b.driveDb);
    out.ampTone        = lerp (a.ampTone,        b.ampTone);
    out.roomSize       = lerp (a.roomSize,       b.roomSize);
    out.roomDistanceMs = lerp (a.roomDistanceMs, b.roomDistanceMs);
    out.roomTone       = lerp (a.roomTone,       b.roomTone);
    out.roomFilter     = lerp (a.roomFilter,     b.roomFilter);
    out.roomSendClean  = lerp (a.roomSendClean,  b.roomSendClean);
    out.roomSendAmp    = lerp (a.roomSendAmp,    b.roomSendAmp);

    const float logA = std::log2 (juce::jlimit (0.5f, 2.0f, a.roomStretch));
    const float logB = std::log2 (juce::jlimit (0.5f, 2.0f, b.roomStretch));
    out.roomStretch = std::pow (2.0f, lerp (logA, logB));
    return out;
}

void Engine::prepare (double sampleRate, int numInputChannels, int numOutputChannels, const EngineParams& params)
{
    worker->stopThread (-1);
    resetPending.store (false, std::memory_order_relaxed);
    hasSideBAtomic.store (params.hasSideB, std::memory_order_relaxed);
    sideBProcessCount.store (0, std::memory_order_relaxed);
    for (size_t ch = 0; ch < 2; ++ch)
    {
        lastInputPeak[ch].store (0.0f, std::memory_order_relaxed);
        lastOutputPeak[ch].store (0.0f, std::memory_order_relaxed);
        for (size_t k = 0; k < (size_t) numLayers; ++k)
            lastLayerPeak[k][ch].store (0.0f, std::memory_order_relaxed);
    }

    rate = sampleRate;
    numIn = juce::jlimit (1, 2, numInputChannels);
    numOut = juce::jlimit (1, 2, numOutputChannels);

    std::array<UserData, 2> data;
    {
        const juce::ScopedLock sl (userLock);
        data = user;
    }

    const auto& sounds = BuiltInSounds::get();
    const bool sameBuiltInAmp = params.hasSideB
        && params.ampSource == Source::builtIn && params.sideB.ampSource == Source::builtIn
        && params.ampVoice == params.sideB.ampVoice
        && params.cab == params.sideB.cab
        && (params.cab != 4 || params.cabFileId == params.sideB.cabFileId);
    for (int s = 0; s < 2; ++s)
    {
        const auto& side = params.side (s);
        const auto& d = data[(size_t) s];
        const auto* cabIr = side.cab == 4 ? (d.cab != nullptr ? &d.cab->ir : nullptr) : sounds.cab (side.cab);
        const auto& roomIr = side.roomSource == Source::file && d.room != nullptr ? d.room->ir : sounds.room (side.roomVoice);
        const bool loadBuiltInNow = (s == 0) || (params.hasSideB && side.ampSource == Source::builtIn && ! sameBuiltInAmp);
        amp[(size_t) s].prepare (rate, maxChunk, side, cabIr, d.capture, loadBuiltInNow);
        roomStage[(size_t) s].prepare (rate, maxChunk, side, roomIr);
    }

    const float initMorph = params.hasSideB ? juce::jlimit (0.0f, 1.0f, params.morph) : 0.0f;
    const auto initEff = params.hasSideB ? blendParams (params, params.sideB, initMorph)
                                         : static_cast<const SideEngineParams&> (params);

    wasAmpRunning = { initEff.ampOn && initMorph < 1.0f, initEff.ampOn && params.hasSideB && initMorph > 0.0f };
    wasRoomRunning = { initEff.roomOn && initMorph < 1.0f, initEff.roomOn && params.hasSideB && initMorph > 0.0f };
    roomDrainRemaining = { 0, 0 };
    roomSilentSamples = { 0, 0 };

    levelMatch.prepare (rate);
    lastUnpredicted = Unpredicted (initEff, params, getSwapCount(), ! amp[0].activeCurve().isEmpty(), 0);

    for (auto* b : { &input, &dry, &cleanBuf, &cleanForRoom, &ampBuf, &ampBufB, &roomBuf, &roomBufB, &mix, &inputLate })
        b->setSize (2, maxChunk, false, true, false);

    maxSlotDelay = (int) std::ceil (rate * maxSlotDelaySeconds);
    cleanDelay.prepare (2, 2 * maxSlotDelay);
    dryDelay.prepare (2, 2 * maxSlotDelay);
    ampWait.prepare (2, maxSlotDelay);
    for (int s = 0; s < 2; ++s)
    {
        ampPad[(size_t) s].prepare (2, maxSlotDelay);
        roomPad[(size_t) s].prepare (2, maxSlotDelay);
    }
    driveWait.prepare (1, 2 * maxSlotDelay);
    for (int i = 0; i < driveWait.maxDelay(); ++i)
    {
        driveWait.push (0, initEff.driveDb);
        driveWait.advance();
    }

    std::array<int, 2> ownAmp { 0, 0 }, ownRoom { 0, 0 };
    ownAmp[0] = juce::jlimit (0, maxSlotDelay, amp[0].getLatencySamples (params));
    ownAmp[1] = params.hasSideB ? juce::jlimit (0, maxSlotDelay, amp[1].getLatencySamples (params.sideB)) : ownAmp[0];
    ownRoom[0] = params.roomSource == Source::plugin ? juce::jlimit (0, maxSlotDelay, params.roomPluginLatency) : 0;
    ownRoom[1] = params.hasSideB && params.sideB.roomSource == Source::plugin
               ? juce::jlimit (0, maxSlotDelay, params.sideB.roomPluginLatency) : 0;
    alignAmp = juce::jlimit (0, maxSlotDelay, juce::jmax (juce::jmax (ownAmp[0], ownAmp[1]), params.ampAlign));
    alignRoom = juce::jlimit (0, maxSlotDelay, juce::jmax (juce::jmax (ownRoom[0], ownRoom[1]), params.roomAlign));
    for (size_t s = 0; s < 2; ++s)
    {
        activePadAmp[s] = juce::jmax (0, alignAmp - ownAmp[s]);
        activePadRoom[s] = juce::jmax (0, alignRoom - ownRoom[s]);
    }
    latencyNow.store (alignAmp + alignRoom, std::memory_order_relaxed);

    const auto setUp = [this] (auto& s, float value, double seconds = rampSeconds)
    {
        s.reset (rate, seconds);
        s.setCurrentAndTargetValue (value);
    };

    setUp (alignGain, 1.0f, 0.015);
    setUp (morphSmooth, initMorph, rampSeconds);
    smoothedMorphAtomic.store (initMorph, std::memory_order_relaxed);
    setUp (ampHandGain, 1.0f, 0.015);
    setUp (roomHandGain, 1.0f, 0.015);
    const bool ampNeedsSide1 = params.hasSideB && (
        params.ampSource != params.sideB.ampSource
        || params.ampSource == Source::plugin
        || params.cab != params.sideB.cab
        || (params.cab == 4 && params.cabFileId != params.sideB.cabFileId)
        || (params.ampSource == Source::builtIn && params.ampVoice != params.sideB.ampVoice)
        || (params.ampSource == Source::file && params.ampFileId != params.sideB.ampFileId));
    const bool roomNeedsSide1 = params.hasSideB && (
        params.roomSource != params.sideB.roomSource
        || params.roomSource == Source::plugin
        || (params.roomSource == Source::builtIn && params.roomVoice != params.sideB.roomVoice)
        || (params.roomSource == Source::file && params.roomFileId != params.sideB.roomFileId)
        || std::abs (params.roomSize - params.sideB.roomSize) > 0.004f
        || std::abs (params.roomStretch - params.sideB.roomStretch) > 0.005f);
    activeSingleAmp = (initMorph >= 0.9999f && ampNeedsSide1) ? 1 : 0;
    activeSingleRoom = (initMorph >= 0.9999f && roomNeedsSide1) ? 1 : 0;

    setUp (inputGain, dsp::dbToGain (initEff.inputDb));
    setUp (outputGain, dsp::dbToGain (initEff.outputDb));
    setUp (matchOn, initEff.levelMatch ? 1.0f : 0.0f);
    setUp (driveDb, initEff.driveDb);
    setUp (bypassMix, params.bypass ? 1.0f : 0.0f);
    setUp (ampPanel, initEff.ampOn ? 1.0f : 0.0f);
    setUp (roomPanel, initEff.roomOn ? 1.0f : 0.0f);
    setUp (feedAmp, initEff.ampOn ? initEff.roomSendAmp : 0.0f);
    setUp (feedClean, initEff.roomSendClean);

    const auto bars = barTargets (initEff);
    const auto heard = heardTargets (initEff);
    for (int k = 0; k < numLayers; ++k)
    {
        setUp (barGain[(size_t) k], bars[(size_t) k]);
        setUp (heardGain[(size_t) k], heard[(size_t) k]);
        setUp (flip[(size_t) k], 1.0f);
        setUp (panL[(size_t) k], 1.0f);
        setUp (panR[(size_t) k], 1.0f);
        setUp (width[(size_t) k], 1.0f);
    }

    morphBuf.assign ((size_t) maxChunk, initMorph);
    ampGain.assign ((size_t) maxChunk, 1.0f);
    ampUnscale.assign ((size_t) maxChunk, 1.0f);
    ampCorrelation.assign ((size_t) maxChunk, 1.0f);
    crossUnscale.assign ((size_t) maxChunk, 1.0f);
    roomGain.assign ((size_t) maxChunk, 1.0f);
    roomUnscale.assign ((size_t) maxChunk, 1.0f);
    roomAttackEase = 1.0f - std::exp (-1.0f / (0.03f * (float) rate));
    roomPower = -1.0f;

    for (int s = 0; s < 2; ++s)
        for (auto* box : { &amp[(size_t) s].cabMailbox(), &roomStage[(size_t) s].roomMailbox() })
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

    hasSideBAtomic.store (params.hasSideB, std::memory_order_relaxed);
    worker->request (params);

    for (int offset = 0; offset < numSamples; offset += maxChunk)
        processChunk (in, out, extra, offset, juce::jmin (maxChunk, numSamples - offset), params);
}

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

Engine::MetersSnapshot Engine::readMetersSnapshot() const noexcept
{
    MetersSnapshot s;
    for (size_t ch = 0; ch < 2; ++ch)
    {
        s.input[ch] = lastInputPeak[ch].load (std::memory_order_relaxed);
        s.output[ch] = lastOutputPeak[ch].load (std::memory_order_relaxed);
        for (size_t k = 0; k < (size_t) numLayers; ++k)
            s.layer[k][ch] = lastLayerPeak[k][ch].load (std::memory_order_relaxed);
    }
    s.levelMatchDb = getLevelMatchDb();
    return s;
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

std::array<float, numLayers> Engine::barTargets (const SideEngineParams& p) noexcept
{
    return { juce::jlimit (0.0f, 1.0f, p.level[0]),
             p.ampOn  ? juce::jlimit (0.0f, 1.0f, p.level[1]) : 0.0f,
             p.roomOn ? juce::jlimit (0.0f, 1.0f, p.level[2]) : 0.0f };
}

std::array<float, numLayers> Engine::heardTargets (const SideEngineParams& p) noexcept
{
    const bool anySolo = p.solo[0] || p.solo[1] || p.solo[2];
    std::array<float, numLayers> heard {};
    for (size_t k = 0; k < (size_t) numLayers; ++k)
        heard[k] = (! p.mute[k] && (! anySolo || p.solo[k])) ? 1.0f : 0.0f;
    return heard;
}

void Engine::shapeLayer (juce::AudioBuffer<float>& buf, int layer, int n, const SideEngineParams& params) noexcept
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
        roomDrainRemaining = { 0, 0 };
        roomSilentSamples = { 0, 0 };
        for (int s = 0; s < 2; ++s)
        {
            ampPad[(size_t) s].reset();
            roomPad[(size_t) s].reset();
            amp[(size_t) s].clearAudioState();
            roomStage[(size_t) s].clearAudioState();
        }
    }

    const SideEngineParams& sideA = params;
    const SideEngineParams& sideB = params.hasSideB ? params.sideB : sideA;

    // 0a. Morph trajectory across this chunk (30 ms ramp).
    const float targetMorph = params.hasSideB ? juce::jlimit (0.0f, 1.0f, params.morph) : 0.0f;
    morphSmooth.setTargetValue (targetMorph);
    float mMin = 1.0f, mMax = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float m = morphSmooth.getNextValue();
        morphBuf[(size_t) i] = m;
        mMin = juce::jmin (mMin, m);
        mMax = juce::jmax (mMax, m);
    }
    const float mMid = morphBuf[(size_t) (n / 2)];
    smoothedMorphAtomic.store (morphSmooth.getCurrentValue(), std::memory_order_relaxed);
    const bool needA = mMin < 1.0f - 1.0e-5f;
    const bool needB = params.hasSideB && mMax > 1.0e-5f;
    const bool morphing = needA && needB;

    const SideEngineParams eff = ! needB ? sideA
                               : ! needA ? sideB
                                         : blendParams (sideA, sideB, mMid);

    // Whether A and B need two distinct stages for Amp or Room.
    const bool ampDiffers = params.hasSideB && (
        sideA.ampSource != sideB.ampSource
        || sideA.cab != sideB.cab
        || (sideA.cab == 4 && sideA.cabFileId != sideB.cabFileId)
        || (sideA.ampSource == Source::builtIn && sideA.ampVoice != sideB.ampVoice)
        || (sideA.ampSource == Source::file && sideA.ampFileId != sideB.ampFileId)
        || (sideA.ampSource == Source::plugin && ! params.ampSamePlugin));
    const bool ampSamePlugin = params.hasSideB && sideA.ampSource == Source::plugin && sideB.ampSource == Source::plugin && params.ampSamePlugin;

    const bool roomDiffers = params.hasSideB && (
        sideA.roomSource != sideB.roomSource
        || (sideA.roomSource == Source::builtIn && sideA.roomVoice != sideB.roomVoice)
        || (sideA.roomSource == Source::file && sideA.roomFileId != sideB.roomFileId)
        || (sideA.roomSource != Source::plugin
            && (std::abs (sideA.roomSize - sideB.roomSize) > 0.004f
                || std::abs (sideA.roomStretch - sideB.roomStretch) > 0.005f))
        || (sideA.roomSource == Source::plugin && ! params.roomSamePlugin));
    const bool roomSamePlugin = params.hasSideB && sideA.roomSource == Source::plugin && sideB.roomSource == Source::plugin && params.roomSamePlugin;

    // Decide which stage(s) run for Amp and Room this chunk.
    // Non-plugin identical slots share stage 0 across 0..1 (zero extra RAM/CPU, zero +3 dB bump).
    // Plugin slots always route Side A -> stage 0 and Side B -> stage 1; identical plugins crossfade linearly.
    const bool ampDual = morphing && (ampDiffers || ampSamePlugin);
    const bool ampLinearFade = ampSamePlugin && ! ampDiffers;
    const int wantSingleAmp = (! needB) ? 0 : (ampDiffers || ampSamePlugin) ? 1 : 0;

    const bool roomDual = morphing && (roomDiffers || roomSamePlugin);
    const bool roomLinearFade = roomSamePlugin && ! roomDiffers;
    const int wantSingleRoom = (! needB) ? 0 : (roomDiffers || roomSamePlugin) ? 1 : 0;

    // 0b. Delays and per-side alignment pads.
    {
        std::array<int, 2> ownAmp { 0, 0 }, ownRoom { 0, 0 };
        ownAmp[0] = juce::jlimit (0, maxSlotDelay, amp[0].getLatencySamples (sideA));
        ownAmp[1] = params.hasSideB ? juce::jlimit (0, maxSlotDelay, amp[1].getLatencySamples (sideB)) : ownAmp[0];
        ownRoom[0] = roomStage[0].isPluginActive() ? juce::jlimit (0, maxSlotDelay, sideA.roomPluginLatency) : 0;
        ownRoom[1] = params.hasSideB && roomStage[1].isPluginActive() ? juce::jlimit (0, maxSlotDelay, sideB.roomPluginLatency) : 0;

        const int wantAmp = juce::jlimit (0, maxSlotDelay, juce::jmax (juce::jmax (ownAmp[0], params.hasSideB ? ownAmp[1] : 0), params.ampAlign));
        const int wantRoom = juce::jlimit (0, maxSlotDelay, juce::jmax (juce::jmax (ownRoom[0], params.hasSideB ? ownRoom[1] : 0), params.roomAlign));
        const std::array<int, 2> wantPadAmp { juce::jmax (0, wantAmp - ownAmp[0]), juce::jmax (0, wantAmp - ownAmp[1]) };
        const std::array<int, 2> wantPadRoom { juce::jmax (0, wantRoom - ownRoom[0]), juce::jmax (0, wantRoom - ownRoom[1]) };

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

    // 1. Input, as two channels, with NaN/Inf/spike guard and Input trim.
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

    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            dryDelay.push (ch, input.getSample (ch, i));
            dry.setSample (ch, i, dryDelay.tap (ch, total));
        }
        dryDelay.advance();
    }

    inputGain.setTargetValue (dsp::dbToGain (eff.inputDb));
    inputGain.applyGain (input, n);

    const float inPeakL = input.getMagnitude (0, 0, n);
    const float inPeakR = input.getMagnitude (1, 0, n);
    notePeak (inputPeak[0], inPeakL);
    notePeak (inputPeak[1], inPeakR);
    lastInputPeak[0].store (inPeakL, std::memory_order_relaxed);
    lastInputPeak[1].store (inPeakR, std::memory_order_relaxed);

    // 2. Clean: waits for the amp (for the room's feed) and for the amp + room (for Clean).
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

    // 3. Amp stage(s).
    ampPanel.setTargetValue (eff.ampOn ? 1.0f : 0.0f);
    const bool ampRunning = eff.ampOn || ampPanel.getCurrentValue() > 0.0f;
    ampPanel.skip (n);

    // Handle a single-side owner change (e.g. sitting at B while B diverges from A) with a 15 ms dip.
    if (! ampDual)
    {
        if (activeSingleAmp != wantSingleAmp && ! ampHandGain.isSmoothing() && ampHandGain.getCurrentValue() <= 0.0f)
            activeSingleAmp = wantSingleAmp;
        ampHandGain.setTargetValue (activeSingleAmp != wantSingleAmp ? 0.0f : 1.0f);
    }
    else
    {
        activeSingleAmp = mMid >= 0.5f ? 1 : 0;
        ampHandGain.setTargetValue (1.0f);
    }

    const bool runAmp0 = ampRunning && (ampDual || activeSingleAmp == 0);
    const bool runAmp1 = ampRunning && (ampDual || activeSingleAmp == 1);
    if (runAmp1)
        sideBProcessCount.fetch_add (1, std::memory_order_relaxed);

    // Build per-stage params: continuous amp controls (Filter, Drive, Tone) slide smoothly on both stages;
    // discrete identity (source, voice, cab, stereo, plugin latency) belongs to each side.
    SideEngineParams ampParamsA = sideA;
    ampParamsA.ampFilter = eff.ampFilter;
    ampParamsA.driveDb = eff.driveDb;
    ampParamsA.ampTone = eff.ampTone;
    ampParamsA.ampStereo = eff.ampStereo;

    SideEngineParams ampParamsB = sideB;
    ampParamsB.ampFilter = eff.ampFilter;
    ampParamsB.driveDb = eff.driveDb;
    ampParamsB.ampTone = eff.ampTone;
    ampParamsB.ampStereo = eff.ampStereo;

    if (runAmp0)
    {
        ampBuf.copyFrom (0, 0, input, 0, 0, n);
        ampBuf.copyFrom (1, 0, input, 1, 0, n);
        amp[0].process (ampBuf, n, ampParamsA, offset);
    }
    else
    {
        if (wasAmpRunning[0])
            amp[0].clearAudioState();
        amp[0].pollMailboxes (ampParamsA);
        ampBuf.clear (0, n);
    }
    wasAmpRunning[0] = runAmp0;

    if (runAmp1)
    {
        ampBufB.copyFrom (0, 0, input, 0, 0, n);
        ampBufB.copyFrom (1, 0, input, 1, 0, n);
        amp[1].process (ampBufB, n, ampParamsB, offset);
    }
    else
    {
        if (wasAmpRunning[1])
            amp[1].clearAudioState();
        if (params.hasSideB)
            amp[1].pollMailboxes (ampParamsB);
        ampBufB.clear (0, n);
    }
    wasAmpRunning[1] = runAmp1;

    // Pad EACH amp stage individually to alignAmp BEFORE crossfading. Always pushed and advanced.
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            ampPad[0].push (ch, ampBuf.getSample (ch, i));
            if (activePadAmp[0] > 0)
                ampBuf.setSample (ch, i, ampPad[0].tap (ch, activePadAmp[0]));

            ampPad[1].push (ch, ampBufB.getSample (ch, i));
            if (activePadAmp[1] > 0)
                ampBufB.setSample (ch, i, ampPad[1].tap (ch, activePadAmp[1]));
        }
        ampPad[0].advance();
        ampPad[1].advance();
    }

    // Combine aligned Amp A and Amp B into ampBuf.
    constexpr float halfPi = juce::MathConstants<float>::halfPi;
    if (ampDual)
    {
        auto* l0 = ampBuf.getWritePointer (0);
        auto* r0 = ampBuf.getWritePointer (1);
        const auto* l1 = ampBufB.getReadPointer (0);
        const auto* r1 = ampBufB.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float m = morphBuf[(size_t) i];
            const float gA = ampLinearFade ? (1.0f - m) : std::cos (m * halfPi);
            const float gB = ampLinearFade ? m : std::sin (m * halfPi);
            const float hg = ampHandGain.getNextValue();
            l0[i] = (gA * l0[i] + gB * l1[i]) * hg;
            r0[i] = (gA * r0[i] + gB * r1[i]) * hg;
        }
    }
    else
    {
        if (activeSingleAmp == 1)
        {
            ampBuf.copyFrom (0, 0, ampBufB, 0, 0, n);
            ampBuf.copyFrom (1, 0, ampBufB, 1, 0, n);
        }
        if (ampHandGain.isSmoothing() || ampHandGain.getCurrentValue() < 1.0f)
        {
            auto* l = ampBuf.getWritePointer (0);
            auto* r = ampBuf.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float hg = ampHandGain.getNextValue();
                l[i] *= hg;
                r[i] *= hg;
            }
        }
        else
        {
            ampHandGain.skip (n);
        }
    }

    // 4. Room stage(s): hears the aligned amp and clean signals via independent pre-fader throws.
    //    Input crossfade + output sum gives true reverb spillover across A/B switches and morphs:
    //    the departing room stops receiving new input and rings out naturally until silent (< -80 dBFS
    //    for 100 ms, capped at 6 s for hosted plugins or IR tail length), then parks at 0% CPU.
    roomPanel.setTargetValue (eff.roomOn ? 1.0f : 0.0f);
    const bool roomRunning = eff.roomOn || roomPanel.getCurrentValue() > 0.0f;
    roomPanel.skip (n);
    feedAmp.setTargetValue (eff.ampOn ? eff.roomSendAmp : 0.0f);
    feedClean.setTargetValue (eff.roomSendClean);

    if (! roomDual)
    {
        if (activeSingleRoom != wantSingleRoom && ! roomHandGain.isSmoothing() && roomHandGain.getCurrentValue() <= 0.0f)
            activeSingleRoom = wantSingleRoom;
        roomHandGain.setTargetValue (activeSingleRoom != wantSingleRoom ? 0.0f : 1.0f);
    }
    else
    {
        activeSingleRoom = mMid >= 0.5f ? 1 : 0;
        roomHandGain.setTargetValue (1.0f);
    }

    const bool heardRoom0 = roomRunning && (roomDual || activeSingleRoom == 0);
    const bool heardRoom1 = roomRunning && (roomDual || activeSingleRoom == 1);
    const int silentStopSamples = juce::jmax (1, (int) std::ceil (0.1 * rate));
    const int drainFadeSamples = juce::jmax (1, (int) std::ceil (0.05 * rate));
    const auto drainBudgetSamples = [this] (int side) noexcept
    {
        const float sec = roomStage[(size_t) side].isPluginActive()
                        ? 6.0f
                        : juce::jlimit (0.5f, 8.0f, roomStage[(size_t) side].getTailSeconds() + 0.15f);
        return (int) std::ceil (rate * (double) sec);
    };
    if (! roomRunning)
    {
        roomDrainRemaining = { 0, 0 };
        roomSilentSamples = { 0, 0 };
    }
    else
    {
        if (heardRoom0)
        {
            roomDrainRemaining[0] = drainBudgetSamples (0);
            roomSilentSamples[0] = 0;
        }
        if (heardRoom1)
        {
            roomDrainRemaining[1] = drainBudgetSamples (1);
            roomSilentSamples[1] = 0;
        }
    }
    const bool drainRoom0 = roomRunning && ! heardRoom0 && roomDrainRemaining[0] > 0;
    const bool drainRoom1 = roomRunning && ! heardRoom1 && roomDrainRemaining[1] > 0;
    const bool runRoom0 = heardRoom0 || drainRoom0;
    const bool runRoom1 = heardRoom1 || drainRoom1;
    if (runRoom1)
        sideBProcessCount.fetch_add (1, std::memory_order_relaxed);

    SideEngineParams roomParamsA = sideA;
    roomParamsA.roomDistanceMs = eff.roomDistanceMs;
    roomParamsA.roomTone = eff.roomTone;
    roomParamsA.roomFilter = eff.roomFilter;

    SideEngineParams roomParamsB = sideB;
    roomParamsB.roomDistanceMs = eff.roomDistanceMs;
    roomParamsB.roomTone = eff.roomTone;
    roomParamsB.roomFilter = eff.roomFilter;

    if (roomRunning)
    {
        for (int i = 0; i < n; ++i)
        {
            const auto a = feedAmp.getNextValue();
            const auto c = feedClean.getNextValue();
            const float m = morphBuf[(size_t) i];
            const float inA = roomDual ? (roomLinearFade ? (1.0f - m) : std::cos (m * halfPi))
                                       : (activeSingleRoom == 0 ? 1.0f : 0.0f);
            const float inB = roomDual ? (roomLinearFade ? m : std::sin (m * halfPi))
                                       : (activeSingleRoom == 1 ? 1.0f : 0.0f);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float sample = a * ampBuf.getSample (ch, i) + c * cleanForRoom.getSample (ch, i);
                roomBuf.getWritePointer (ch)[i] = runRoom0 ? (inA * sample) : 0.0f;
                if (runRoom1)
                    roomBufB.getWritePointer (ch)[i] = inB * sample;
            }
        }
    }
    else
    {
        feedAmp.skip (n);
        feedClean.skip (n);
        roomBuf.clear (0, n);
        roomBufB.clear (0, n);
    }

    if (runRoom0)
    {
        roomStage[0].process (roomBuf, n, roomParamsA, offset);
    }
    else
    {
        if (wasRoomRunning[0])
        {
            roomStage[0].clearAudioState();
            roomPad[0].reset();
        }
        roomStage[0].pollMailbox (roomParamsA);
        roomBuf.clear (0, n);
    }

    if (runRoom1)
    {
        roomStage[1].process (roomBufB, n, roomParamsB, offset);
    }
    else
    {
        if (wasRoomRunning[1])
        {
            roomStage[1].clearAudioState();
            roomPad[1].reset();
        }
        if (params.hasSideB)
            roomStage[1].pollMailbox (roomParamsB);
        roomBufB.clear (0, n);
    }

    // Pad EACH room stage individually to alignRoom BEFORE summing.
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            roomPad[0].push (ch, roomBuf.getSample (ch, i));
            if (activePadRoom[0] > 0)
                roomBuf.setSample (ch, i, roomPad[0].tap (ch, activePadRoom[0]));

            roomPad[1].push (ch, roomBufB.getSample (ch, i));
            if (activePadRoom[1] > 0)
                roomBufB.setSample (ch, i, roomPad[1].tap (ch, activePadRoom[1]));
        }
        roomPad[0].advance();
        roomPad[1].advance();
    }

    // Track post-pad tail decay for any draining room; fade smoothly at the hard cap so an infinite
    // reverb never clicks, and park cleanly once silent.
    constexpr float drainSilenceThreshold = 1.0e-4f;   // -80 dBFS
    const auto updateDrain = [&] (int side, bool draining, juce::AudioBuffer<float>& buf) noexcept
    {
        if (! draining)
            return;
        if (roomDrainRemaining[(size_t) side] < drainFadeSamples)
        {
            auto* l = buf.getWritePointer (0);
            auto* r = buf.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float g = (float) juce::jmax (0, roomDrainRemaining[(size_t) side] - i) / (float) drainFadeSamples;
                l[i] *= g;
                r[i] *= g;
            }
        }
        const float peak = juce::jmax (buf.getMagnitude (0, 0, n), buf.getMagnitude (1, 0, n));
        roomSilentSamples[(size_t) side] = peak < drainSilenceThreshold ? roomSilentSamples[(size_t) side] + n : 0;
        roomDrainRemaining[(size_t) side] -= n;
        if (roomSilentSamples[(size_t) side] >= silentStopSamples || roomDrainRemaining[(size_t) side] <= 0)
        {
            roomDrainRemaining[(size_t) side] = 0;
            roomSilentSamples[(size_t) side] = 0;
            roomStage[(size_t) side].clearAudioState();
            roomPad[(size_t) side].reset();
        }
    };
    updateDrain (0, drainRoom0, roomBuf);
    updateDrain (1, drainRoom1, roomBufB);
    wasRoomRunning[0] = runRoom0 && (! drainRoom0 || roomDrainRemaining[0] > 0);
    wasRoomRunning[1] = runRoom1 && (! drainRoom1 || roomDrainRemaining[1] > 0);

    if (runRoom0 && runRoom1)
    {
        auto* l0 = roomBuf.getWritePointer (0);
        auto* r0 = roomBuf.getWritePointer (1);
        const auto* l1 = roomBufB.getReadPointer (0);
        const auto* r1 = roomBufB.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float hg = roomHandGain.getNextValue();
            l0[i] = (l0[i] + l1[i]) * hg;
            r0[i] = (r0[i] + r1[i]) * hg;
        }
    }
    else
    {
        if (runRoom1)
        {
            roomBuf.copyFrom (0, 0, roomBufB, 0, 0, n);
            roomBuf.copyFrom (1, 0, roomBufB, 1, 0, n);
        }
        if (roomHandGain.isSmoothing() || roomHandGain.getCurrentValue() < 1.0f)
        {
            auto* l = roomBuf.getWritePointer (0);
            auto* r = roomBuf.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float hg = roomHandGain.getNextValue();
                l[i] *= hg;
                r[i] *= hg;
            }
        }
        else
        {
            roomHandGain.skip (n);
        }
    }

    // The Amp layer waits for the room (after the room heard it).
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
        shapeLayer (*layers[(size_t) k], k, n, eff);

    // 6. Expected amp gain for Level match (blends both amp curves during dual-amp morphs).
    bool ampCurveKnown = false;
    {
        const auto& voiceA = amp[0].activeCurve();
        const auto& voiceB = amp[1].activeCurve();
        const auto scaleA = amp[0].activeInputScaleDb();
        const auto scaleB = amp[1].activeInputScaleDb();
        const auto inputDb = levelMatch.ampInputLevelDb() > -99.0f ? levelMatch.ampInputLevelDb() : -18.0f;

        if (ampDual)
            ampCurveKnown = ! voiceA.isEmpty() && ! voiceB.isEmpty();
        else
            ampCurveKnown = ! amp[(size_t) activeSingleAmp].activeCurve().isEmpty();

        driveDb.setTargetValue (eff.driveDb);
        const float sa = eff.ampOn ? eff.roomSendAmp : 0.0f;
        const float sc = eff.roomSendClean;
        const float tailSec = juce::jlimit (0.15f, 1.5f, getRoomTailSeconds() * 0.35f);
        const float roomReleaseEase = 1.0f - std::exp (-1.0f / (tailSec * (float) rate));
        for (int i = 0; i < n; ++i)
        {
            driveWait.push (0, driveDb.getNextValue());
            const auto d = driveWait.tap (0, total);
            driveWait.advance();

            float g = 1.0f, rho = 1.0f;
            if (ampDual)
            {
                const float m = morphBuf[(size_t) i];
                const float wA = ampLinearFade ? (1.0f - m) : std::cos (m * halfPi);
                const float wB = ampLinearFade ? m : std::sin (m * halfPi);
                const float atA = inputDb + d + scaleA;
                const float atB = inputDb + d + scaleB;
                const float gA = std::exp ((d + voiceA.gainDbAt (atA)) * 0.11512925f);
                const float gB = std::exp ((d + voiceB.gainDbAt (atB)) * 0.11512925f);
                const float rhoA = voiceA.correlationAt (atA);
                const float rhoB = voiceB.correlationAt (atB);
                g = ampLinearFade ? (wA * gA + wB * gB) : std::sqrt (wA * wA * gA * gA + wB * wB * gB * gB);
                rho = (wA * gA * rhoA + wB * gB * rhoB) / juce::jmax (g, 1.0e-4f);
            }
            else
            {
                const auto& voice = amp[(size_t) activeSingleAmp].activeCurve();
                const auto scaleDb = amp[(size_t) activeSingleAmp].activeInputScaleDb();
                const auto at = inputDb + d + scaleDb;
                g = std::exp ((d + voice.gainDbAt (at)) * 0.11512925f);
                rho = voice.correlationAt (at);
            }

            if (std::abs (rho) < 0.1f)
                rho = rho < 0.0f ? -0.1f : 0.1f;
            ampGain[(size_t) i] = g;
            ampUnscale[(size_t) i] = 1.0f / juce::jmax (g, 1.0e-4f);
            ampCorrelation[(size_t) i] = rho;
            crossUnscale[(size_t) i] = 1.0f / rho;

            const float target = juce::jmax (sa * sa * g * g + sc * sc, 0.01f);
            const float ease = target > roomPower ? roomAttackEase : roomReleaseEase;
            roomPower = roomPower < 0.0f ? target : roomPower + ease * (target - roomPower);
            const auto rg = std::sqrt (juce::jmax (roomPower, 1.0e-4f));
            roomGain[(size_t) i] = rg;
            roomUnscale[(size_t) i] = 1.0f / rg;
        }
    }

    // 7. Level match measures layers before their bars. Only quantize morph into Unpredicted when
    //    dual-stage morphing involves an unmeasured amp plugin (so 8-bar built-in morphs stay smooth).
    {
        const int mBucket = ((ampDual && ! ampCurveKnown) || (roomDual && (sideA.roomSource == Source::plugin || sideB.roomSource == Source::plugin)))
                          ? juce::roundToInt (mMid * 8.0f)
                          : (params.hasSideB ? (mMid >= 0.5f ? 1 : 0) : 0);
        const Unpredicted now (eff, params, getSwapCount(), ampCurveKnown, mBucket);
        if (! (now == lastUnpredicted))
        {
            lastUnpredicted = now;
            levelMatch.soundChanged();
        }
    }
    levelMatch.analyse (inputLate, { layers[0], layers[1], layers[2] }, { true, eff.ampOn, eff.roomOn },
                        ampUnscale.data(), roomUnscale.data(), crossUnscale.data(), ! eff.ampStereo, numOut == 1, n);

    // 8. Bars, Mute and Solo, Level match and Output, sample by sample, and the sum.
    const auto bars = barTargets (eff);
    const auto heard = heardTargets (eff);
    for (int k = 0; k < numLayers; ++k)
    {
        barGain[(size_t) k].setTargetValue (bars[(size_t) k]);
        heardGain[(size_t) k].setTargetValue (heard[(size_t) k]);
    }
    matchOn.setTargetValue (eff.levelMatch ? 1.0f : 0.0f);
    outputGain.setTargetValue (dsp::dbToGain (eff.outputDb));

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
    std::array<std::array<float, 2>, numLayers> heardPeak {};
    const auto written = scopeWritten.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const auto m = bypassMix.getNextValue();
        const auto align = alignGain.getNextValue();
        const auto l = (mixL[i] + m * (dryL[i] - mixL[i])) * align;
        const auto r = (mixR[i] + m * (dryR[i] - mixR[i])) * align;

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

    const float outPeakR = numOut == 1 ? peakL : peakR;
    notePeak (outputPeak[0], peakL);
    notePeak (outputPeak[1], outPeakR);
    lastOutputPeak[0].store (peakL, std::memory_order_relaxed);
    lastOutputPeak[1].store (outPeakR, std::memory_order_relaxed);
    for (size_t k = 0; k < (size_t) numLayers; ++k)
    {
        const float lpR = numOut == 1 ? heardPeak[k][0] : heardPeak[k][1];
        notePeak (layerPeak[k][0], heardPeak[k][0]);
        notePeak (layerPeak[k][1], lpR);
        lastLayerPeak[k][0].store (heardPeak[k][0], std::memory_order_relaxed);
        lastLayerPeak[k][1].store (lpR, std::memory_order_relaxed);
    }
}
} // namespace splitmix
