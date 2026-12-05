#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "StateReader.h"

#include <cstring>

namespace
{
const juce::Identifier stateTag { "SplitMix" };
const juce::Identifier stateVersionKey { "stateVersion" };
const juce::Identifier pluginVersionKey { "pluginVersion" };

namespace id = splitmix::params::id;

// The extra output switches, as properties of the saved state.
const juce::Identifier extraOutputKeys[] { "extraOutClean", "extraOutAmp", "extraOutRoom" };

// The slots in the saved state (phase 4) and A/B sides + presets (phase 5).
const juce::Identifier slotTag { "SLOT" }, cabFileTag { "CABFILE" }, linkTag { "LINK" }, pluginTag { "PLUGIN" },
                       sideTag { "SIDE" }, paramTag { "PARAM" }, idKey { "id" }, valueKey { "value" },
                       heardKey { "heard" }, presetTag { "SplitMixPreset" }, presetVersionKey { "presetVersion" },
                       presetNameKey { "presetName" }, presetEditedKey { "presetEdited" },
                       sameAmpUnlinkedKey { "sameAmpUnlinked" }, sameRoomUnlinkedKey { "sameRoomUnlinked" },
                       layerKey { "layer" }, sourceKey { "source" }, partKey { "part" }, statePartKey { "statePart" },
                       nameKey { "name" }, cabKeepKey { "cabKeep" }, knobKey { "knob" }, paramKey { "param" };

struct ScopedAtomicCounter
{
    std::atomic<int>& counter;
    explicit ScopedAtomicCounter (std::atomic<int>& c) noexcept : counter (c)
    {
        counter.fetch_add (1, std::memory_order_relaxed);
    }
    ~ScopedAtomicCounter() noexcept
    {
        counter.fetch_sub (1, std::memory_order_relaxed);
    }
};

struct ScopedIntCounter
{
    int& counter;
    explicit ScopedIntCounter (int& c) noexcept : counter (c) { ++counter; }
    ~ScopedIntCounter() noexcept { --counter; }
};

int addOrReusePart (juce::Array<juce::MemoryBlock>& parts, const juce::MemoryBlock& block)
{
    for (int i = 0; i < parts.size(); ++i)
        if (parts.getReference (i).getSize() == block.getSize()
            && (block.getSize() == 0 || std::memcmp (parts.getReference (i).getData(), block.getData(), block.getSize()) == 0))
            return i;
    const auto idx = parts.size();
    parts.add (block);
    return idx;
}

// A project from phase 4 on starts with these four bytes, then the XML and the binary parts.
constexpr char partsMagic[4] { 'S', 'M', 'X', '1' };

// The project keeps a copy of each file the user loaded, compressed.
constexpr size_t bigFileBytes = 20u * 1024u * 1024u;

juce::MemoryBlock pack (const juce::MemoryBlock& raw)
{
    juce::MemoryOutputStream out;
    {
        juce::GZIPCompressorOutputStream gz (out, 6);
        gz.write (raw.getData(), raw.getSize());
    }
    return out.getMemoryBlock();
}

// Unpacks a file kept in the project, in chunks, and stops at the biggest file Split Mix reads:
// a broken or hostile project cannot make it take all the memory (review finding 5). A part
// that is too big comes back empty, so the file is refused as missing.
juce::MemoryBlock unpack (const juce::MemoryBlock& packed)
{
    juce::MemoryInputStream in (packed, false);
    juce::GZIPDecompressorInputStream gz (in);
    juce::MemoryBlock raw;
    juce::MemoryOutputStream out (raw, false);
    char chunk[65536];
    for (;;)
    {
        const auto got = gz.read (chunk, (int) sizeof (chunk));
        if (got <= 0)
            break;
        if (out.getDataSize() + (size_t) got > splitmix::user::maxFileBytes)
            return {};
        out.write (chunk, (size_t) got);
    }
    out.flush();
    return raw;
}

const char* sourceName (splitmix::Source s)
{
    switch (s)
    {
        case splitmix::Source::builtIn: return "builtIn";
        case splitmix::Source::plugin:  return "plugin";
        case splitmix::Source::file:    return "file";
        case splitmix::Source::nothing: break;
    }
    return "nothing";
}

splitmix::Source sourceFrom (const juce::String& name)
{
    if (name == "plugin")  return splitmix::Source::plugin;
    if (name == "file")    return splitmix::Source::file;
    if (name == "nothing") return splitmix::Source::nothing;
    return splitmix::Source::builtIn;
}
} // namespace

// The main mix, plus one extra stereo output per layer, off until the user turns it on.
juce::AudioProcessor::BusesProperties SplitMixProcessor::makeBuses()
{
    return BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Clean",  juce::AudioChannelSet::stereo(), false)
        .withOutput ("Amp",    juce::AudioChannelSet::stereo(), false)
        .withOutput ("Room",   juce::AudioChannelSet::stereo(), false);
}

SplitMixProcessor::SplitMixProcessor()
    : AudioProcessor (makeBuses()),
      state (*this, nullptr, stateTag, splitmix::params::createLayout()),
      sides { std::make_unique<Side> (*pluginList), std::make_unique<Side> (*pluginList) }
{
    bypass = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (id::bypass));
    jassert (bypass != nullptr);
    if (bypass != nullptr)
        bypassParamIndex = bypass->getParameterIndex();

    const auto raw = [this] (const juce::String& paramId)
    {
        auto* p = state.getRawParameterValue (paramId);
        jassert (p != nullptr);
        return p;
    };

    const char* levelIds[] { id::cleanLevel, id::ampLevel, id::roomLevel };
    const char* muteIds[]  { id::cleanMute,  id::ampMute,  id::roomMute };
    const char* soloIds[]  { id::cleanSolo,  id::ampSolo,  id::roomSolo };
    const char* panIds[]   { id::cleanPan,   id::ampPan,   id::roomPan };
    const char* widthIds[] { id::cleanWidth, id::ampWidth, id::roomWidth };
    for (size_t k = 0; k < 3; ++k)
    {
        raws.level[k] = raw (levelIds[k]);
        raws.mute[k]  = raw (muteIds[k]);
        raws.solo[k]  = raw (soloIds[k]);
        raws.pan[k]   = raw (panIds[k]);
        raws.width[k] = raw (widthIds[k]);
    }

    raws.input = raw (id::input);
    raws.output = raw (id::output);
    raws.levelMatch = raw (id::levelMatch);
    raws.bypass = raw (id::bypass);
    raws.ampOn = raw (id::ampOn);
    raws.roomOn = raw (id::roomOn);
    raws.ampFilter = raw (id::ampFilter);
    raws.drive = raw (id::ampDrive);
    raws.ampTone = raw (id::ampTone);
    raws.cab = raw (id::ampCab);
    raws.ampFlip = raw (id::ampFlip);
    raws.ampStereo = raw (id::ampStereo);
    raws.ampModel = raw (id::ampModel);
    raws.roomSize = raw (id::roomSize);
    raws.roomDistance = raw (id::roomDistance);
    raws.roomTone = raw (id::roomTone);
    raws.roomFlip = raw (id::roomFlip);
    raws.roomModel = raw (id::roomModel);
    raws.roomFilter = raw (id::roomFilter);
    raws.roomStretch = raw (id::roomStretch);
    raws.abMorph = raw (id::abMorph);
    raws.roomSendClean = raw (id::roomSendClean);
    raws.roomSendAmp = raw (id::roomSendAmp);
    for (int k = 0; k < splitmix::host::HostedSlot::numKnobs; ++k)
    {
        raws.ampKnob[(size_t) k]  = raw (splitmix::params::knobId (true, k + 1));
        raws.roomKnob[(size_t) k] = raw (splitmix::params::knobId (false, k + 1));
    }

    // Both sides' slots live for the processor's full lifetime; Side B starts inactive until used.
    sides[0]->amp.setActive (true);
    sides[0]->room.setActive (true);
    sides[1]->amp.setActive (false);
    sides[1]->room.setActive (false);
    captureSideParams (*sides[0]);
    sides[1]->params = sides[0]->params;
    syncSideAtomicParams (*sides[1]);

    for (int s = 0; s < 2; ++s)
    {
        auto& side = *sides[(size_t) s];
        for (int i = 0; i < 2; ++i)
        {
            auto& slot = side.slot (i);
            std::array<juce::RangedAudioParameter*, splitmix::host::HostedSlot::numKnobs> knobs {};
            for (int k = 0; k < splitmix::host::HostedSlot::numKnobs; ++k)
                knobs[(size_t) k] = state.getParameter (splitmix::params::knobId (i == 0, k + 1));
            slot.setKnobs (knobs);
            slot.onChange = [this, s, &slot]
            {
                if (s == heardSide.load() && slot.getStatus() == splitmix::host::HostedSlot::Status::failed && slot.getError().isNotEmpty())
                    message (slot.getError());
                updateSideAtomics (*sides[(size_t) s]);
                if (pendingSide == s && s == 1)
                {
                    using S = splitmix::host::HostedSlot::Status;
                    if (sides[1]->amp.getStatus() != S::loading && sides[1]->room.getStatus() != S::loading)
                    {
                        finishHearSide (1, pendingSnapMorph);
                        return;
                    }
                }
                slotChanged();
            };
            slot.onSettingsChanged = [this]
            {
                markProjectChanged();
                markPresetEdited();
            };
            slot.onUnlinkedChange = [this, s, i]
            {
                sides[(size_t) s]->unlinkedStateToken[(size_t) i] = ++nextUnlinkedToken;
                updateEngineSlots();
                rebuildRecord();
            };
            slot.onBeforeLinkCreated = [this, s]
            {
                if (suppressHistory == 0 && s == heardSide.load())
                    history.beginGroup (s, true,
                                        [this] { return captureCurrentParams(); },
                                        [this, s] { return captureFullSideSnapshot (s); });
            };
            slot.onLinkCreated = [this, s]
            {
                if (suppressHistory == 0 && s == heardSide.load() && history.isInGroup())
                {
                    if (history.endGroup (s,
                                          [this] { return captureCurrentParams(); },
                                          [this, s] { return captureFullSideSnapshot (s); }))
                        ++sessionChanges;
                }
                markPresetEdited();
            };
        }
        side.amp.onCurve = [this, s] (splitmix::AmpCurve curve)
        {
            sides[(size_t) s]->pluginCurve = curve;
            engine.setPluginCurve (s, std::move (curve));
        };
    }

    for (int s = 0; s < 2; ++s)
    {
        engine.setExternal (s, splitmix::amp, &sides[(size_t) s]->amp);
        engine.setExternal (s, splitmix::room, &sides[(size_t) s]->room);
    }

    updateEngineSlots();
    rebuildRecord();
    addListener (this);
    localControl = std::make_unique<splitmix::control::LocalControl> (*this);
    startTimerHz (30);
}

SplitMixProcessor::~SplitMixProcessor()
{
    localControl.reset();
    removeListener (this);
    midiRouter.endAllGestures (state);
    alive->store (false);
    stopTimer();
    fileReader.removeAllJobs (true, 20000);
    closePluginWindows();
    for (int s = 0; s < 2; ++s)
    {
        engine.setExternal (s, splitmix::amp, nullptr);
        engine.setExternal (s, splitmix::room, nullptr);
    }
}

splitmix::EngineParams SplitMixProcessor::readParams (int* outLiveSide) const noexcept
{
    const auto get = [] (const std::atomic<float>* p) { return p->load (std::memory_order_relaxed); };
    const auto on = [&] (const std::atomic<float>* p) { return get (p) >= 0.5f; };
    const auto index = [&] (const std::atomic<float>* p) { return juce::roundToInt (get (p)); };

    const auto fillFromRaws = [&] (splitmix::SideEngineParams& dst) noexcept
    {
        for (size_t k = 0; k < 3; ++k)
        {
            dst.level[k] = get (raws.level[k]) / 100.0f;
            dst.mute[k]  = on (raws.mute[k]);
            dst.solo[k]  = on (raws.solo[k]);
            dst.pan[k]   = get (raws.pan[k]) / 100.0f;
            dst.width[k] = get (raws.width[k]) / 100.0f;
        }
        dst.inputDb = get (raws.input);
        dst.outputDb = get (raws.output);
        dst.levelMatch = on (raws.levelMatch);
        dst.ampOn = on (raws.ampOn);
        dst.roomOn = on (raws.roomOn);
        dst.ampFilter = get (raws.ampFilter);
        dst.driveDb = get (raws.drive);
        dst.ampTone = get (raws.ampTone) / 100.0f;
        dst.cab = index (raws.cab);
        dst.ampFlip = on (raws.ampFlip);
        dst.ampStereo = on (raws.ampStereo);
        dst.ampVoice = index (raws.ampModel);
        dst.roomSize = get (raws.roomSize) / 100.0f;
        dst.roomDistanceMs = get (raws.roomDistance);
        dst.roomTone = get (raws.roomTone) / 100.0f;
        dst.roomFlip = on (raws.roomFlip);
        dst.roomVoice = index (raws.roomModel);
        dst.roomFilter = get (raws.roomFilter);
        dst.roomStretch = get (raws.roomStretch) / 100.0f;
        dst.roomSendClean = juce::jlimit (0.0f, 1.0f, get (raws.roomSendClean) / 100.0f);
        dst.roomSendAmp = juce::jlimit (0.0f, 1.0f, get (raws.roomSendAmp) / 100.0f);
    };

    const auto fillFromAtomics = [] (splitmix::SideEngineParams& dst, const Side::AtomicParams& a) noexcept
    {
        const auto g = [] (const std::atomic<float>& v) { return v.load (std::memory_order_relaxed); };
        const auto b = [&] (const std::atomic<float>& v) { return g (v) >= 0.5f; };
        const auto idx = [&] (const std::atomic<float>& v) { return juce::roundToInt (g (v)); };
        for (size_t k = 0; k < 3; ++k)
        {
            dst.level[k] = g (a.level[k]) / 100.0f;
            dst.mute[k]  = b (a.mute[k]);
            dst.solo[k]  = b (a.solo[k]);
            dst.pan[k]   = g (a.pan[k]) / 100.0f;
            dst.width[k] = g (a.width[k]) / 100.0f;
        }
        dst.inputDb = g (a.input);
        dst.outputDb = g (a.output);
        dst.levelMatch = b (a.levelMatch);
        dst.ampOn = b (a.ampOn);
        dst.roomOn = b (a.roomOn);
        dst.ampFilter = g (a.ampFilter);
        dst.driveDb = g (a.drive);
        dst.ampTone = g (a.ampTone) / 100.0f;
        dst.cab = idx (a.cab);
        dst.ampFlip = b (a.ampFlip);
        dst.ampStereo = b (a.ampStereo);
        dst.ampVoice = idx (a.ampModel);
        dst.roomSize = g (a.roomSize) / 100.0f;
        dst.roomDistanceMs = g (a.roomDistance);
        dst.roomTone = g (a.roomTone) / 100.0f;
        dst.roomFlip = b (a.roomFlip);
        dst.roomVoice = idx (a.roomModel);
        dst.roomFilter = g (a.roomFilter);
        dst.roomStretch = g (a.roomStretch) / 100.0f;
        dst.roomSendClean = juce::jlimit (0.0f, 1.0f, g (a.roomSendClean) / 100.0f);
        dst.roomSendAmp = juce::jlimit (0.0f, 1.0f, g (a.roomSendAmp) / 100.0f);
    };

    const auto attachSlots = [] (splitmix::SideEngineParams& dst, const Side& side) noexcept
    {
        dst.ampSource = (splitmix::Source) side.atomicSource[0].load (std::memory_order_relaxed);
        dst.roomSource = (splitmix::Source) side.atomicSource[1].load (std::memory_order_relaxed);
        dst.ampOn = dst.ampOn && side.atomicPlays[0].load (std::memory_order_relaxed);
        dst.roomOn = dst.roomOn && side.atomicPlays[1].load (std::memory_order_relaxed);
        dst.ampPluginLatency = side.amp.getActiveLatency();
        dst.roomPluginLatency = side.room.getActiveLatency();
        dst.cabFileLoaded = side.cabFileReady.load (std::memory_order_relaxed);
        dst.ampFileId = side.atomicFileId[0].load (std::memory_order_relaxed);
        dst.roomFileId = side.atomicFileId[1].load (std::memory_order_relaxed);
        dst.cabFileId = side.atomicCabFileId.load (std::memory_order_relaxed);
    };

    splitmix::EngineParams e;
    e.bypass = on (raws.bypass);
    const int liveSide = liveParamSide.load (std::memory_order_acquire);
    if (outLiveSide != nullptr)
        *outLiveSide = liveSide;
    const bool hasB = sideBReady.load (std::memory_order_acquire);
    e.hasSideB = hasB;
    e.morph = hasB ? juce::jlimit (0.0f, 1.0f, get (raws.abMorph) / 100.0f) : 0.0f;
    e.ampSamePlugin = hasB && atomicSamePlugin[0].load (std::memory_order_relaxed);
    e.roomSamePlugin = hasB && atomicSamePlugin[1].load (std::memory_order_relaxed);

    if (liveSide == 0)
    {
        fillFromRaws (e);
        if (hasB)
            fillFromAtomics (e.sideB, sides[1]->atomicParams);
        else
            e.sideB = static_cast<const splitmix::SideEngineParams&> (e);
    }
    else if (liveSide == 1)
    {
        fillFromAtomics (e, sides[0]->atomicParams);
        fillFromRaws (e.sideB);
    }
    else
    {
        fillFromAtomics (e, sides[0]->atomicParams);
        if (hasB)
            fillFromAtomics (e.sideB, sides[1]->atomicParams);
        else
            e.sideB = static_cast<const splitmix::SideEngineParams&> (e);
    }

    attachSlots (e, *sides[0]);
    if (hasB)
        attachSlots (e.sideB, *sides[1]);
    else
        attachSlots (e.sideB, *sides[0]);

    const auto mixIn = [] (unsigned int stamp, unsigned int count) noexcept { return (stamp ^ count) * 16777619u; };
    unsigned int stamp = mixIn (2166136261u, (unsigned int) soundSlotChanges.load (std::memory_order_relaxed));
    stamp = mixIn (stamp, sides[0]->amp.getSoundChangeCount());
    stamp = mixIn (stamp, sides[0]->room.getSoundChangeCount());
    if (hasB)
    {
        stamp = mixIn (stamp, sides[1]->amp.getSoundChangeCount());
        stamp = mixIn (stamp, sides[1]->room.getSoundChangeCount());
    }
    e.soundStamp = stamp;

    // Alignment across A and B: both sides line up to the larger delay for each slot, so
    // switching or morphing between A and B never shifts timing or reported DAW latency.
    const auto sideAmpLatency = [this] (const Side& s) noexcept -> int
    {
        const auto src = (splitmix::Source) s.atomicSource[0].load (std::memory_order_relaxed);
        if (src == splitmix::Source::builtIn) return builtInAmpLatency.load (std::memory_order_relaxed);
        if (src == splitmix::Source::file)    return s.captureLatency.load (std::memory_order_relaxed);
        if (src == splitmix::Source::plugin)  return s.amp.getActiveLatency();
        return 0;
    };
    const auto sideRoomLatency = [] (const Side& s) noexcept -> int
    {
        const auto src = (splitmix::Source) s.atomicSource[1].load (std::memory_order_relaxed);
        return src == splitmix::Source::plugin ? s.room.getActiveLatency() : 0;
    };
    if (hasB)
    {
        e.ampAlign = juce::jmax (sideAmpLatency (*sides[0]), sideAmpLatency (*sides[1]));
        e.roomAlign = juce::jmax (sideRoomLatency (*sides[0]), sideRoomLatency (*sides[1]));
    }
    else
    {
        e.ampAlign = sideAmpLatency (*sides[0]);
        e.roomAlign = sideRoomLatency (*sides[0]);
    }
    return e;
}

void SplitMixProcessor::prepareToPlay (double sampleRate, int)
{
    // Prepare all four slots first, so the engine lines up to their delays.
    for (auto& side : sides)
    {
        side->amp.prepare (sampleRate, isNonRealtime());
        side->room.prepare (sampleRate, isNonRealtime());
    }

    engine.prepare (sampleRate, getMainBusNumInputChannels(), getMainBusNumOutputChannels(), readParams());
    builtInAmpLatency.store (engine.getBuiltInAmpLatency(), std::memory_order_relaxed);
    if (juce::MessageManager::existsAndIsCurrentThread())
        updateCaptureLatencies();
    else
        juce::MessageManager::callAsync ([this, a = alive] { if (a->load()) updateCaptureLatencies(); });

    // Re-prepare alignment if built-in or capture latency changed at this sample rate, so the
    // very first block and reported DAW delay match immediately.
    const auto refreshed = readParams();
    const auto expectedLatency = refreshed.ampAlign + refreshed.roomAlign;
    if (expectedLatency != engine.getLatencySamples())
        engine.prepare (sampleRate, getMainBusNumInputChannels(), getMainBusNumOutputChannels(), refreshed);

    // The delay: the amp's (its rate conversion, or the user's plugin) plus the room plugin's.
    // When it changes while sound plays, the timer tells the DAW.
    setLatencySamples (engine.getLatencySamples());

    for (int k = 0; k < splitmix::numLayers; ++k)
    {
        extraOutputGain[(size_t) k].reset (sampleRate, splitmix::Engine::rampSeconds);
        extraOutputGain[(size_t) k].setCurrentAndTargetValue (isExtraOutputOn (k) ? 1.0f : 0.0f);
    }
}

void SplitMixProcessor::releaseResources()
{
    engine.release();
}

void SplitMixProcessor::reset()
{
    engine.requestReset();
    for (auto& side : sides)
    {
        side->amp.requestReset();
        side->room.requestReset();
    }
}

// Main: mono in with mono out, mono in with stereo out, stereo in with stereo out.
// Each extra output: stereo, or off.
bool SplitMixProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    const auto monoOrStereo = [] (const juce::AudioChannelSet& s)
    {
        return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo();
    };

    if (! monoOrStereo (in) || ! monoOrStereo (out))
        return false;

    // Stereo in with mono out would throw half the sound away.
    if (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono())
        return false;

    if (layouts.inputBuses.size() != 1 || layouts.outputBuses.size() != 4)
        return false;

    for (int bus = 1; bus < layouts.outputBuses.size(); ++bus)
    {
        const auto& set = layouts.outputBuses.getReference (bus);
        if (! (set == juce::AudioChannelSet::stereo() || set.isDisabled()))
            return false;
    }

    return true;
}

void SplitMixProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midiRouter.processMidi (midi, *midiMap);
    midi.clear();

    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);

    // An extra output plays when the DAW shows it and its switch in the settings is on.
    // The switch fades, so the output keeps playing for a moment after it is switched off.
    std::array<juce::AudioBuffer<float>, splitmix::numLayers> extraBuffers;
    std::array<float* const*, splitmix::numLayers> extra {};
    std::array<bool, splitmix::numLayers> playing {};
    for (int k = 0; k < splitmix::numLayers; ++k)
    {
        const auto i = (size_t) k;
        auto& gain = extraOutputGain[i];
        extraBuffers[i] = getBusBuffer (buffer, false, k + 1);
        gain.setTargetValue (extraOutputOn[i].load (std::memory_order_relaxed) ? 1.0f : 0.0f);

        const bool shown = extraBuffers[i].getNumChannels() == 2;
        playing[i] = shown && (gain.getTargetValue() > 0.0f || gain.isSmoothing());
        if (playing[i])
        {
            extra[i] = extraBuffers[i].getArrayOfWritePointers();
        }
        else
        {
            extraBuffers[i].clear();
            gain.setCurrentAndTargetValue (gain.getTargetValue());   // nothing to fade on an output that is not there
        }
    }

    // The DAW's position, for all four hosted slots.
    if (auto* head = getPlayHead())
    {
        const auto position = head->getPosition();
        for (auto& side : sides)
        {
            side->amp.setBlockPosition (position);
            side->room.setBlockPosition (position);
        }
    }

    int liveSide = 0;
    const auto params = readParams (&liveSide);

    // Same-plugin linked-knob morphing (audio thread, lock-free).
    // Uses the engine's smoothed morph trajectory so linked knobs stay smooth through the 30 ms fade.
    {
        const float sm = engine.getSmoothedMorph();
        const bool targetMid = params.morph > 1.0e-4f && params.morph < 1.0f - 1.0e-4f;
        const bool smoothMid = sm > 1.0e-4f && sm < 1.0f - 1.0e-4f;
        const bool midMorph = params.hasSideB && (targetMid || smoothMid);
        const float effectiveM = juce::jlimit (0.0f, 1.0f, sm);
        for (int layer = 0; layer < 2; ++layer)
        {
            std::array<float, splitmix::host::HostedSlot::numKnobs> knobA {}, knobB {};
            const auto& rawKnobs = layer == 0 ? raws.ampKnob : raws.roomKnob;
            const auto& atomA = layer == 0 ? sides[0]->atomicParams.ampKnob : sides[0]->atomicParams.roomKnob;
            const auto& atomB = layer == 0 ? sides[1]->atomicParams.ampKnob : sides[1]->atomicParams.roomKnob;
            for (size_t k = 0; k < (size_t) splitmix::host::HostedSlot::numKnobs; ++k)
            {
                knobA[k] = (liveSide == 0 ? rawKnobs[k]->load (std::memory_order_relaxed)
                                          : atomA[k].load (std::memory_order_relaxed)) / 100.0f;
                knobB[k] = (liveSide == 1 ? rawKnobs[k]->load (std::memory_order_relaxed)
                                          : atomB[k].load (std::memory_order_relaxed)) / 100.0f;
            }
            const auto mask = atomicSharedLinkMask[(size_t) layer].load (std::memory_order_relaxed);
            if (midMorph && mask != 0)
            {
                std::array<float, splitmix::host::HostedSlot::numKnobs> morphed {};
                for (size_t k = 0; k < (size_t) splitmix::host::HostedSlot::numKnobs; ++k)
                    morphed[k] = knobA[k] + (knobB[k] - knobA[k]) * effectiveM;
                sides[0]->slot (layer).setMorphKnobs (morphed, mask, knobA);
                sides[1]->slot (layer).setMorphKnobs (morphed, mask, knobB);
            }
            else
            {
                sides[0]->slot (layer).clearMorphKnobs (knobA);
                sides[1]->slot (layer).clearMorphKnobs (knobB);
            }
        }
    }

    engine.process (mainIn.getArrayOfReadPointers(), mainOut.getArrayOfWritePointers(), extra,
                    buffer.getNumSamples(), params);

    for (size_t i = 0; i < (size_t) splitmix::numLayers; ++i)
        if (playing[i])
            extraOutputGain[i].applyGain (extraBuffers[i], buffer.getNumSamples());
}

juce::AudioProcessorEditor* SplitMixProcessor::createEditor()
{
    return new SplitMixEditor (*this);
}

void SplitMixProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty (stateVersionKey, stateVersion, nullptr);
    tree.setProperty (pluginVersionKey, SPLIT_MIX_VERSION_STRING, nullptr);
    for (int k = 0; k < splitmix::numLayers; ++k)
        tree.setProperty (extraOutputKeys[k], isExtraOutputOn (k), nullptr);

    auto xml = tree.createXml();
    if (xml == nullptr)
        return;

    // The slots and the unheard side: the record, plus each plugin's own settings, read now.
    juce::Array<juce::MemoryBlock> parts;
    int savedHeard = 0;
    juce::String savedPresetName;
    bool savedPresetEdited = false;
    {
        const juce::ScopedLock sl (recordLock);
        savedHeard = recordHeardSide;
        savedPresetName = recordPresetName;
        savedPresetEdited = recordPresetEdited;
        if (slotsRecord != nullptr)
            for (auto* child : slotsRecord->getChildIterator())
                xml->addChildElement (new juce::XmlElement (*child));
        parts = recordParts;
    }
    xml->setAttribute (heardKey.toString(), savedHeard == 1 ? "B" : "A");
    if (savedPresetName.isNotEmpty())
        xml->setAttribute (presetNameKey.toString(), savedPresetName);
    xml->setAttribute (presetEditedKey.toString(), savedPresetEdited);
    if (atomicSamePlugin[0].load (std::memory_order_relaxed))
        xml->setAttribute (sameAmpUnlinkedKey.toString(), true);
    if (atomicSamePlugin[1].load (std::memory_order_relaxed))
        xml->setAttribute (sameRoomUnlinkedKey.toString(), true);

    const auto attachPluginStates = [&] (juce::XmlElement& parent, Side& side)
    {
        for (auto* slotXml : parent.getChildWithTagNameIterator (slotTag.toString()))
            if (slotXml->getStringAttribute (sourceKey.toString()) == "plugin" && ! slotXml->hasAttribute (statePartKey.toString()))
            {
                auto& slot = slotXml->getStringAttribute (layerKey.toString()) == "room" ? side.room : side.amp;
                slotXml->setAttribute (statePartKey.toString(), parts.size());
                parts.add (slot.getStateForProject());
            }
    };
    attachPluginStates (*xml, *sides[(size_t) savedHeard]);
    if (auto* otherXml = xml->getChildByName (sideTag.toString()))
        attachPluginStates (*otherXml, *sides[(size_t) (1 - savedHeard)]);

    // "SMX1", the XML's size and the XML, the number of parts, then each part's size and bytes.
    juce::MemoryOutputStream out (destData, false);
    out.write (partsMagic, sizeof (partsMagic));
    const auto text = xml->toString (juce::XmlElement::TextFormat().withoutHeader().singleLine());
    out.writeInt ((int) text.getNumBytesAsUTF8());
    out.write (text.toRawUTF8(), text.getNumBytesAsUTF8());
    out.writeInt (parts.size());
    for (const auto& part : parts)
    {
        out.writeInt ((int) part.getSize());
        out.write (part.getData(), part.getSize());
    }
}

std::unique_ptr<juce::XmlElement> SplitMixProcessor::readProject (const void* data, int sizeInBytes,
                                                                  juce::Array<juce::MemoryBlock>* parts)
{
    if (sizeInBytes < 12 || std::memcmp (data, partsMagic, sizeof (partsMagic)) != 0)
        return getXmlFromBinary (data, sizeInBytes);   // a project from before phase 4

    juce::MemoryInputStream in (data, (size_t) sizeInBytes, false);
    in.skipNextBytes (sizeof (partsMagic));
    const auto textSize = in.readInt();
    if (textSize <= 0 || textSize > in.getNumBytesRemaining())
        return nullptr;
    juce::MemoryBlock text;
    in.readIntoMemoryBlock (text, textSize);
    auto xml = juce::parseXML (text.toString());
    if (xml == nullptr || in.getNumBytesRemaining() < 4)
        return nullptr;

    const auto count = in.readInt();
    if (count < 0 || count > 64)
        return nullptr;

    for (int i = 0; i < count; ++i)
    {
        if (in.getNumBytesRemaining() < 4)
            return nullptr;
        const auto size = in.readInt();
        if (size < 0 || size > in.getNumBytesRemaining())
            return nullptr;
        juce::MemoryBlock part;
        if (size > 0)
            in.readIntoMemoryBlock (part, size);
        if (parts != nullptr)
            parts->add (std::move (part));
    }
    return xml;
}

void SplitMixProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::Array<juce::MemoryBlock> parts;
    auto xml = readProject (data, sizeInBytes, &parts);

    if (xml == nullptr || ! xml->hasTagName (stateTag.toString()))
        return;

    const int savedVersion = xml->getIntAttribute (stateVersionKey.toString(), 0);
    if (savedVersion > stateVersion)
    {
        const auto warn = [this]
        {
            message ("This session was saved by a newer version of Split Mix. Some newer settings may not load.");
        };
        if (juce::MessageManager::existsAndIsCurrentThread())
            warn();
        else
            juce::MessageManager::callAsync ([a = alive, warn] { if (a->load()) warn(); });
    }

    // The slots and the unheard side are not APVTS parameters: strip them before ValueTree::fromXml.
    auto slots = std::make_unique<juce::XmlElement> ("SLOTS");
    if (xml->hasAttribute (heardKey.toString()))
        slots->setAttribute (heardKey.toString(), xml->getStringAttribute (heardKey.toString()));
    if (xml->hasAttribute (presetNameKey.toString()))
        slots->setAttribute (presetNameKey.toString(), xml->getStringAttribute (presetNameKey.toString()));
    if (xml->hasAttribute (presetEditedKey.toString()))
        slots->setAttribute (presetEditedKey.toString(), xml->getBoolAttribute (presetEditedKey.toString(), false));
    if (xml->hasAttribute (sameAmpUnlinkedKey.toString()))
        slots->setAttribute (sameAmpUnlinkedKey.toString(), xml->getBoolAttribute (sameAmpUnlinkedKey.toString(), false));
    if (xml->hasAttribute (sameRoomUnlinkedKey.toString()))
        slots->setAttribute (sameRoomUnlinkedKey.toString(), xml->getBoolAttribute (sameRoomUnlinkedKey.toString(), false));
    for (auto* child = xml->getFirstChildElement(); child != nullptr;)
    {
        auto* next = child->getNextElement();
        if (child->hasTagName (slotTag.toString()) || child->hasTagName (cabFileTag.toString())
            || child->hasTagName (sideTag.toString()))
        {
            xml->removeChildElement (child, false);
            slots->addChildElement (child);
        }
        child = next;
    }

    auto tree = juce::ValueTree::fromXml (*xml);

    // A host with a decimal comma may have saved "0,7". Read every value with either mark.
    splitmix::cleanStateNumbers (tree);

    // A newer Split Mix may have saved this. Its known parameters still load; the rest is ignored.
    for (int k = 0; k < splitmix::numLayers; ++k)
        extraOutputOn[(size_t) k].store ((bool) tree.getProperty (extraOutputKeys[k], false), std::memory_order_relaxed);

    // An older project lacks the parameters added since (Room filter, phase 3b; Room stretch, phase 5)
    // and may hold the one removed parameter (phase 1's "amp_low_cut"). Drop only "amp_low_cut";
    // unknown parameters from a newer Split Mix are kept untouched so re-saving does not erase them.
    // Any missing known parameter loads at its default.
    const auto known = splitmix::params::allIdsInOrder();
    for (int i = tree.getNumChildren(); --i >= 0;)
    {
        const auto child = tree.getChild (i);
        if (child.hasType (paramTag) && child.getProperty (idKey).toString() == "amp_low_cut")
            tree.removeChild (i, nullptr);
    }
    const bool savedHeardB = slots->getStringAttribute (heardKey.toString()) == "B";
    const auto savedLegacyRoomClean = [&] () -> bool
    {
        const auto rh = tree.getChildWithProperty (idKey, id::roomHears);
        const auto ao = tree.getChildWithProperty (idKey, id::ampOn);
        const bool hearsClean = rh.isValid() && rh.hasProperty (valueKey) && (double) rh.getProperty (valueKey) >= 0.5;
        const bool ampOff = ao.isValid() && ao.hasProperty (valueKey) && (double) ao.getProperty (valueKey) < 0.5;
        return hearsClean || ampOff;
    }();
    for (const auto& paramId : known)
    {
        auto child = tree.getChildWithProperty (idKey, paramId);
        if (! child.isValid())
        {
            child = juce::ValueTree (paramTag);
            child.setProperty (idKey, paramId, nullptr);
            tree.appendChild (child, nullptr);
        }
        if (! child.hasProperty (valueKey))
        {
            if (paramId == id::abMorph && savedHeardB)
                child.setProperty (valueKey, 100.0, nullptr);
            else if (paramId == id::roomSendClean && savedLegacyRoomClean)
                child.setProperty (valueKey, 100.0, nullptr);
            else if (auto* p = state.getParameter (paramId))
                child.setProperty (valueKey, p->convertFrom0to1 (p->getDefaultValue()), nullptr);
        }
    }

    {
        const ScopedAtomicCounter suppressEd (suppressPresetEdited);
        state.replaceState (tree);
        presetDirtyFromParam.store (false, std::memory_order_relaxed);
    }

    const int gen = restoreGeneration.fetch_add (1, std::memory_order_acq_rel) + 1;

    // The slots load on the message thread (a plugin must be made there).
    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        restoreSlots (*slots, parts);
        return;
    }

    {
        // Until then, a save keeps what the project had.
        const juce::ScopedLock sl (recordLock);
        slotsRecord = std::make_unique<juce::XmlElement> (*slots);
        recordParts = parts;
        recordHeardSide = slots->getStringAttribute (heardKey.toString()) == "B" ? 1 : 0;
        recordSideBCreated = slots->getChildByName (sideTag.toString()) != nullptr || recordHeardSide == 1;
        recordPresetName = slots->getStringAttribute (presetNameKey.toString());
        recordPresetEdited = slots->getBoolAttribute (presetEditedKey.toString(), false);
        restorePending = true;
    }
    std::shared_ptr<juce::XmlElement> shared (slots.release());
    juce::MessageManager::callAsync ([this, a = alive, gen, shared, parts]
    {
        if (a->load() && restoreGeneration.load (std::memory_order_acquire) == gen)
            restoreSlots (*shared, parts);
    });
}

//==============================================================================
// The slots (phase 4). All on the message thread.

juce::String SplitMixProcessor::takeSlotMessage()
{
    if (messages.isEmpty())
        return {};
    const auto m = messages[0];
    messages.remove (0);
    return m;
}

void SplitMixProcessor::message (const juce::String& text)
{
    messages.add (text);
    ++slotChanges;
}

void SplitMixProcessor::updateSideAtomics (Side& side)
{
    for (int i = 0; i < 2; ++i)
    {
        const auto source = side.sources[(size_t) i];
        const auto& slot = side.slot (i);
        const bool plays = source == splitmix::Source::builtIn
                        || (source == splitmix::Source::plugin && slot.isPlaying())
                        || (source == splitmix::Source::file && (i == 0 ? side.files[0].capture != nullptr : side.files[1].impulse != nullptr));
        side.atomicSource[(size_t) i].store ((int) source, std::memory_order_relaxed);
        side.atomicPlays[(size_t) i].store (plays, std::memory_order_relaxed);
    }
    side.cabFileReady.store (side.cabFile.impulse != nullptr, std::memory_order_relaxed);
}

void SplitMixProcessor::updateCaptureLatencies()
{
    for (auto& side : sides)
    {
        const auto cap = side->files[0].capture;
        side->captureLatency.store (cap != nullptr ? engine.getCaptureLatencyForRate (cap->rate) : 0,
                                    std::memory_order_relaxed);
    }
}

void SplitMixProcessor::updateEngineSlots()
{
    for (auto& side : sides)
        updateSideAtomics (*side);

    using S = splitmix::host::HostedSlot::Status;
    const bool hasB = sideBCreated.load (std::memory_order_relaxed);
    const bool bLoading = sides[1]->amp.getStatus() == S::loading || sides[1]->room.getStatus() == S::loading;
    if (! bLoading || heardSide.load (std::memory_order_relaxed) == 1)
        sideBInitialLoading = false;
    for (int i = 0; i < 2; ++i)
    {
        const auto idx = (size_t) i;
        bool samePlugin = false;
        uint8_t sharedMask = 0;
        if (hasB && ! bLoading
            && sides[0]->sources[idx] == splitmix::Source::plugin
            && sides[1]->sources[idx] == splitmix::Source::plugin
            && sides[0]->slot (i).isPlaying()
            && sides[1]->slot (i).isPlaying()
            && sides[0]->slot (i).getDescription().createIdentifierString()
                == sides[1]->slot (i).getDescription().createIdentifierString()
            && sides[0]->unlinkedStateToken[idx] == sides[1]->unlinkedStateToken[idx])
        {
            samePlugin = true;
            const auto& linksA = sides[0]->slot (i).getLinks();
            const auto& linksB = sides[1]->slot (i).getLinks();
            for (int k = 0; k < splitmix::host::HostedSlot::numKnobs; ++k)
                if (linksA[(size_t) k].isLinked() && linksA[(size_t) k].paramId == linksB[(size_t) k].paramId)
                    sharedMask |= (uint8_t) (1u << k);
        }
        atomicSamePlugin[idx].store (samePlugin, std::memory_order_relaxed);
        atomicSharedLinkMask[idx].store (sharedMask, std::memory_order_relaxed);
    }
    // Publish sideBReady AFTER all side slot atomics and same-plugin flags are written.
    // Only defer during initial lazy Side B cloning so loading a plugin while on Side B stays on Side B.
    sideBReady.store (hasB && ! sideBInitialLoading, std::memory_order_release);
}

void SplitMixProcessor::slotChanged()
{
    updateEngineSlots();
    rebuildRecord();
    ++slotChanges;
}

void SplitMixProcessor::markProjectChanged()
{
    // The user changed a slot: the DAW offers to save the project. (Not on a project's own load.)
    updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
}

std::vector<float> SplitMixProcessor::captureCurrentParams() const
{
    const auto ids = splitmix::params::allIdsInOrder();
    std::vector<float> out ((size_t) ids.size(), 0.0f);
    for (int i = 0; i < ids.size(); ++i)
        if (auto* p = state.getParameter (ids[i]))
            out[(size_t) i] = p->convertFrom0to1 (p->getValue());
    return out;
}

void SplitMixProcessor::applyParamsVector (const std::vector<float>& values, bool includeAbMorph)
{
    const auto ids = splitmix::params::allIdsInOrder();
    if ((int) values.size() != ids.size())
        return;
    for (int i = 0; i < ids.size(); ++i)
    {
        if (ids[i] == id::bypass || (! includeAbMorph && ids[i] == id::abMorph))
            continue;
        if (auto* p = state.getParameter (ids[i]))
        {
            const auto norm = p->convertTo0to1 (values[(size_t) i]);
            if (std::abs (p->getValue() - norm) > 1.0e-6f)
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (norm);
                p->endChangeGesture();
            }
        }
    }
}

void SplitMixProcessor::syncSideAtomicParams (Side& side) const
{
    const auto ids = splitmix::params::allIdsInOrder();
    if ((int) side.params.size() != ids.size())
        return;
    const auto at = [&] (const char* paramId) -> float
    {
        const auto idx = ids.indexOf (paramId);
        return idx >= 0 ? side.params[(size_t) idx] : 0.0f;
    };
    auto& a = side.atomicParams;
    const char* levelIds[] { id::cleanLevel, id::ampLevel, id::roomLevel };
    const char* muteIds[]  { id::cleanMute,  id::ampMute,  id::roomMute };
    const char* soloIds[]  { id::cleanSolo,  id::ampSolo,  id::roomSolo };
    const char* panIds[]   { id::cleanPan,   id::ampPan,   id::roomPan };
    const char* widthIds[] { id::cleanWidth, id::ampWidth, id::roomWidth };
    for (size_t k = 0; k < 3; ++k)
    {
        a.level[k].store (at (levelIds[k]), std::memory_order_relaxed);
        a.mute[k].store  (at (muteIds[k]),  std::memory_order_relaxed);
        a.solo[k].store  (at (soloIds[k]),  std::memory_order_relaxed);
        a.pan[k].store   (at (panIds[k]),   std::memory_order_relaxed);
        a.width[k].store (at (widthIds[k]), std::memory_order_relaxed);
    }
    a.input.store (at (id::input), std::memory_order_relaxed);
    a.output.store (at (id::output), std::memory_order_relaxed);
    a.levelMatch.store (at (id::levelMatch), std::memory_order_relaxed);
    a.ampOn.store (at (id::ampOn), std::memory_order_relaxed);
    a.roomOn.store (at (id::roomOn), std::memory_order_relaxed);
    a.ampFilter.store (at (id::ampFilter), std::memory_order_relaxed);
    a.drive.store (at (id::ampDrive), std::memory_order_relaxed);
    a.ampTone.store (at (id::ampTone), std::memory_order_relaxed);
    a.cab.store (at (id::ampCab), std::memory_order_relaxed);
    a.ampFlip.store (at (id::ampFlip), std::memory_order_relaxed);
    a.ampStereo.store (at (id::ampStereo), std::memory_order_relaxed);
    a.ampModel.store (at (id::ampModel), std::memory_order_relaxed);
    a.roomSize.store (at (id::roomSize), std::memory_order_relaxed);
    a.roomDistance.store (at (id::roomDistance), std::memory_order_relaxed);
    a.roomTone.store (at (id::roomTone), std::memory_order_relaxed);
    a.roomFlip.store (at (id::roomFlip), std::memory_order_relaxed);
    a.roomModel.store (at (id::roomModel), std::memory_order_relaxed);
    a.roomFilter.store (at (id::roomFilter), std::memory_order_relaxed);
    a.roomStretch.store (at (id::roomStretch), std::memory_order_relaxed);
    a.roomSendClean.store (at (id::roomSendClean), std::memory_order_relaxed);
    a.roomSendAmp.store (at (id::roomSendAmp), std::memory_order_relaxed);
    for (int k = 0; k < splitmix::host::HostedSlot::numKnobs; ++k)
    {
        const auto aIdx = ids.indexOf (splitmix::params::knobId (true, k + 1));
        const auto rIdx = ids.indexOf (splitmix::params::knobId (false, k + 1));
        a.ampKnob[(size_t) k].store  (aIdx >= 0 ? side.params[(size_t) aIdx] : 0.0f, std::memory_order_relaxed);
        a.roomKnob[(size_t) k].store (rIdx >= 0 ? side.params[(size_t) rIdx] : 0.0f, std::memory_order_relaxed);
    }
}

void SplitMixProcessor::captureSideParams (Side& side) const
{
    side.params = captureCurrentParams();
    syncSideAtomicParams (side);
}

void SplitMixProcessor::applySideParams (const Side& side)
{
    applyParamsVector (side.params, false);
}

void SplitMixProcessor::snapAbMorphToSide (int sideIndex)
{
    if (auto* p = state.getParameter (id::abMorph))
    {
        const float targetNorm = sideIndex == 1 ? 1.0f : 0.0f;
        if (std::abs (p->getValue() - targetNorm) > 1.0e-5f)
        {
            const ScopedIntCounter suppressHist (suppressHistory);
            const ScopedAtomicCounter suppressEd (suppressPresetEdited);
            p->beginChangeGesture();
            p->setValueNotifyingHost (targetNorm);
            p->endChangeGesture();
            presetDirtyFromParam.store (false, std::memory_order_relaxed);
        }
    }
}

void SplitMixProcessor::ensureSideB()
{
    if (sideBCreated.load (std::memory_order_relaxed))
        return;

    auto& a = *sides[0];
    auto& b = *sides[1];
    if (heardSide.load (std::memory_order_relaxed) == 0)
        captureSideParams (a);

    b.params = a.params;
    syncSideAtomicParams (b);
    b.sources = a.sources;
    b.files = a.files;
    b.cabFile = a.cabFile;
    b.cabKeep = a.cabKeep;
    b.pluginCurve = a.pluginCurve;
    b.captureLatency.store (a.captureLatency.load (std::memory_order_relaxed), std::memory_order_relaxed);
    b.atomicFileId[0].store (a.atomicFileId[0].load (std::memory_order_relaxed), std::memory_order_relaxed);
    b.atomicFileId[1].store (a.atomicFileId[1].load (std::memory_order_relaxed), std::memory_order_relaxed);
    b.atomicCabFileId.store (a.atomicCabFileId.load (std::memory_order_relaxed), std::memory_order_relaxed);
    b.unlinkedStateToken = a.unlinkedStateToken;

    engine.setUserCapture (1, b.sources[0] == splitmix::Source::file ? b.files[0].capture : nullptr);
    engine.setUserRoom (1, b.sources[1] == splitmix::Source::file ? b.files[1].impulse : nullptr);
    engine.setUserCab (1, b.cabFile.impulse);
    engine.setPluginCurve (1, b.sources[0] == splitmix::Source::plugin ? b.pluginCurve : splitmix::AmpCurve {});

    for (int i = 0; i < 2; ++i)
    {
        if (a.sources[(size_t) i] == splitmix::Source::plugin)
        {
            const auto settings = a.slot (i).getStateForProject();
            const auto links = a.slot (i).getLinks();
            b.slot (i).load (a.slot (i).getDescription(), settings, links, false,
                             i == 0 ? a.pluginCurve : splitmix::AmpCurve {}, true);
        }
        else
        {
            b.slot (i).unload();
        }
    }

    // Populate all Side B atomics and start any plugin clones BEFORE publishing sideBCreated/sideBReady.
    using S = splitmix::host::HostedSlot::Status;
    sideBInitialLoading = (b.amp.getStatus() == S::loading || b.room.getStatus() == S::loading);
    updateSideAtomics (b);
    sideBCreated.store (true, std::memory_order_release);
    updateEngineSlots();
    rebuildRecord();
}

void SplitMixProcessor::setEditSide (int sideIndex, bool snapMorph)
{
    sideIndex = juce::jlimit (0, 1, sideIndex);
    const int cur = heardSide.load();
    if (sideIndex == cur)
    {
        pendingSide = -1;
        if (snapMorph)
        {
            snapAbMorphToSide (sideIndex);
            ++sessionChanges;
        }
        return;
    }
    using S = splitmix::host::HostedSlot::Status;
    if (pendingSide == sideIndex
        || sides[(size_t) sideIndex]->amp.getStatus() == S::loading
        || sides[(size_t) sideIndex]->room.getStatus() == S::loading)
        return;

    // Store the currently edited side's parameters before leaving it.
    captureSideParams (*sides[(size_t) cur]);

    // Side B is created lazily on first use as a copy of A, so a plugin loads a second time
    // only when B is actually used.
    if (sideIndex == 1 && ! sideBCreated.load())
    {
        ensureSideB();

        if (sides[1]->amp.getStatus() == S::loading || sides[1]->room.getStatus() == S::loading)
        {
            // Keep A active until B's async plugins are ready or failed.
            pendingSide = 1;
            pendingSnapMorph = snapMorph;
            slotChanged();
            return;
        }
    }

    finishHearSide (sideIndex, snapMorph);
    markProjectChanged();
}

void SplitMixProcessor::finishHearSide (int sideIndex, bool snapMorph)
{
    pendingSide = -1;
    const int prev = heardSide.load();
    if (sideIndex == prev)
        return;

    auto& oldSide = *sides[(size_t) prev];
    auto& newSide = *sides[(size_t) sideIndex];

    // Cancel any in-flight file reads from the previous side so they cannot overwrite the new side.
    for (int k = 0; k < 3; ++k)
        dropFileReads (k);

    // Snapshot both sides into atomicParams and switch audio thread to reading both sides from
    // atomicParams (-1) while APVTS is rewritten, so oldSide never sees newSide's half-written APVTS.
    captureSideParams (oldSide);
    syncSideAtomicParams (newSide);
    liveParamSide.store (-1, std::memory_order_release);

    oldSide.amp.setActive (false);
    oldSide.room.setActive (false);

    {
        const ScopedIntCounter suppressHist (suppressHistory);
        const ScopedAtomicCounter suppressEd (suppressPresetEdited);
        applySideParams (newSide);
        newSide.amp.syncKnobsToHost();
        newSide.room.syncKnobsToHost();
        if (snapMorph)
            snapAbMorphToSide (sideIndex);
        captureSideParams (newSide);
        presetDirtyFromParam.store (false, std::memory_order_relaxed);
    }

    heardSide.store (sideIndex, std::memory_order_release);
    liveParamSide.store (sideIndex, std::memory_order_release);

    newSide.amp.setActive (true);
    newSide.room.setActive (true);

    slotChanged();
    ++sessionChanges;
}

float SplitMixProcessor::getSideParamValue (int side, const juce::String& paramId) const
{
    side = juce::jlimit (0, 1, side);
    if (side == heardSide.load (std::memory_order_relaxed) || ! sideBCreated.load (std::memory_order_relaxed))
    {
        if (auto* p = state.getParameter (paramId))
            return p->convertFrom0to1 (p->getValue());
        return 0.0f;
    }
    const auto ids = splitmix::params::allIdsInOrder();
    const auto idx = ids.indexOf (paramId);
    const auto& params = sides[(size_t) side]->params;
    if (idx >= 0 && idx < (int) params.size())
        return params[(size_t) idx];
    if (auto* p = state.getParameter (paramId))
        return p->convertFrom0to1 (p->getDefaultValue());
    return 0.0f;
}

juce::String SplitMixProcessor::getOtherSlotName (int layer) const
{
    if (! sideBCreated.load (std::memory_order_relaxed))
        return {};
    const int otherIdx = 1 - heardSide.load (std::memory_order_relaxed);
    const auto& other = *sides[(size_t) otherIdx];
    const auto i = (size_t) slotIndex (layer);
    switch (other.sources[i])
    {
        case splitmix::Source::builtIn:
        {
            const auto ids = splitmix::params::allIdsInOrder();
            const auto pIdx = ids.indexOf (i == 0 ? id::ampModel : id::roomModel);
            const int choice = (pIdx >= 0 && pIdx < (int) other.params.size())
                             ? juce::roundToInt (other.params[(size_t) pIdx]) : 0;
            const auto list = i == 0 ? splitmix::params::ampModelChoices() : splitmix::params::roomModelChoices();
            const int limit = i == 0 ? splitmix::params::numBuiltInAmps : splitmix::params::numBuiltInRooms;
            return list[juce::jlimit (0, limit - 1, choice)];
        }
        case splitmix::Source::plugin:
            return other.slot ((int) i).isPlaying() ? other.slot ((int) i).getDescription().name : juce::String();
        case splitmix::Source::file:
            return other.files[i].name;
        case splitmix::Source::nothing:
            break;
    }
    return {};
}

void SplitMixProcessor::appendSideXml (juce::XmlElement& parent, const Side& side,
                                       juce::Array<juce::MemoryBlock>& parts, bool includeParams,
                                       bool includeAbMorph) const
{
    if (includeParams)
    {
        const auto ids = splitmix::params::allIdsInOrder();
        for (int i = 0; i < ids.size() && i < (int) side.params.size(); ++i)
        {
            if (ids[i] == id::bypass || (! includeAbMorph && ids[i] == id::abMorph))
                continue;
            auto* p = parent.createNewChildElement (paramTag.toString());
            p->setAttribute (idKey.toString(), ids[i]);
            p->setAttribute (valueKey.toString(), (double) side.params[(size_t) i]);
        }
    }

    for (int i = 0; i < 2; ++i)
    {
        const auto source = side.sources[(size_t) i];
        auto* e = parent.createNewChildElement (slotTag.toString());
        e->setAttribute (layerKey.toString(), i == 0 ? "amp" : "room");
        e->setAttribute (sourceKey.toString(), sourceName (source));

        if (source == splitmix::Source::plugin)
        {
            const auto& slot = side.slot (i);
            if (auto desc = slot.getDescription().createXml())
            {
                desc->setTagName (pluginTag.toString());
                e->addChildElement (desc.release());
            }
            const auto& links = slot.getLinks();
            for (int k = 0; k < splitmix::host::HostedSlot::numKnobs; ++k)
                if (links[(size_t) k].isLinked())
                {
                    auto* l = e->createNewChildElement (linkTag.toString());
                    l->setAttribute (knobKey.toString(), k + 1);
                    l->setAttribute (paramKey.toString(), links[(size_t) k].paramId);
                    l->setAttribute (nameKey.toString(), links[(size_t) k].name);
                }
        }
        else if (source == splitmix::Source::file && side.files[(size_t) i].packed.getSize() > 0)
        {
            e->setAttribute (nameKey.toString(), side.files[(size_t) i].name);
            e->setAttribute (partKey.toString(), addOrReusePart (parts, side.files[(size_t) i].packed));
        }

        if (i == 0 && side.cabKeep >= 0.0f)
            e->setAttribute (cabKeepKey.toString(), side.cabKeep);
    }

    if (side.cabFile.packed.getSize() > 0)
    {
        auto* c = parent.createNewChildElement (cabFileTag.toString());
        c->setAttribute (nameKey.toString(), side.cabFile.name);
        c->setAttribute (partKey.toString(), addOrReusePart (parts, side.cabFile.packed));
    }
}

void SplitMixProcessor::rebuildRecord()
{
    auto record = std::make_unique<juce::XmlElement> ("SLOTS");
    juce::Array<juce::MemoryBlock> parts;

    const int h = heardSide.load();
    const bool hasB = sideBCreated.load();
    appendSideXml (*record, *sides[(size_t) h], parts, false);
    if (hasB)
    {
        auto* other = record->createNewChildElement (sideTag.toString());
        appendSideXml (*other, *sides[(size_t) (1 - h)], parts, true);
    }

    const auto curPresetName = presets.currentName();
    const auto curPresetEdited = presets.isCurrentEdited();

    const juce::ScopedLock sl (recordLock);
    if (restorePending)
        return;   // a project's slots are still to be restored: its record stays
    slotsRecord = std::move (record);
    recordParts = std::move (parts);
    recordHeardSide = h;
    recordSideBCreated = hasB;
    recordPresetName = curPresetName;
    recordPresetEdited = curPresetEdited;
}

void SplitMixProcessor::restoreOneSide (int sideIdx, Side& side, const juce::XmlElement& container,
                                        const juce::Array<juce::MemoryBlock>& parts, bool isHeard, bool quiet)
{
    const auto partAt = [&parts] (const juce::XmlElement& e, const juce::Identifier& key) -> juce::MemoryBlock
    {
        const auto index = e.getIntAttribute (key.toString(), -1);
        return juce::isPositiveAndBelow (index, parts.size()) ? parts.getReference (index) : juce::MemoryBlock();
    };

    if (! isHeard)
    {
        // Clean decimal-comma numbers on the unheard side's parameters too.
        auto sideTree = juce::ValueTree::fromXml (container);
        splitmix::cleanStateNumbers (sideTree);
        const auto ids = splitmix::params::allIdsInOrder();
        const auto rh = sideTree.getChildWithProperty (idKey, id::roomHears);
        const auto ao = sideTree.getChildWithProperty (idKey, id::ampOn);
        const bool legacyClean = (rh.isValid() && rh.hasProperty (valueKey) && (double) rh.getProperty (valueKey) >= 0.5)
                              || (ao.isValid() && ao.hasProperty (valueKey) && (double) ao.getProperty (valueKey) < 0.5);
        side.params.resize ((size_t) ids.size(), 0.0f);
        for (int i = 0; i < ids.size(); ++i)
        {
            if (auto* p = state.getParameter (ids[i]))
            {
                auto child = sideTree.getChildWithProperty (idKey, ids[i]);
                if (child.isValid() && child.hasProperty (valueKey))
                    side.params[(size_t) i] = (float) (double) child.getProperty (valueKey);
                else if (ids[i] == id::roomSendClean && legacyClean)
                    side.params[(size_t) i] = 100.0f;
                else
                    side.params[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
            }
        }
        syncSideAtomicParams (side);
    }

    for (int i = 0; i < 2; ++i)
    {
        auto& slot = side.slot (i);
        const juce::XmlElement* e = nullptr;
        for (auto* s : container.getChildWithTagNameIterator (slotTag.toString()))
            if (s->getStringAttribute (layerKey.toString()) == (i == 0 ? "amp" : "room"))
                e = s;

        // An older project, or a slot it did not save: built in.
        const auto source = e != nullptr ? sourceFrom (e->getStringAttribute (sourceKey.toString())) : splitmix::Source::builtIn;
        if (i == 0)
            side.cabKeep = e != nullptr ? (float) e->getDoubleAttribute (cabKeepKey.toString(), -1.0) : -1.0f;

        if (source != splitmix::Source::plugin)
            slot.unload();
        if (source != splitmix::Source::file)
        {
            side.files[(size_t) i] = {};
            side.atomicFileId[(size_t) i].store (0, std::memory_order_relaxed);
            if (i == 0)
            {
                side.captureLatency.store (0, std::memory_order_relaxed);
                engine.setUserCapture (sideIdx, nullptr);
            }
            else
            {
                engine.setUserRoom (sideIdx, nullptr);
            }
        }

        if (source == splitmix::Source::plugin && e != nullptr)
        {
            juce::PluginDescription description;
            if (auto* p = e->getChildByName (pluginTag.toString()))
                description.loadFromXml (*p);
            std::array<splitmix::host::HostedSlot::Link, splitmix::host::HostedSlot::numKnobs> links;
            for (auto* l : e->getChildWithTagNameIterator (linkTag.toString()))
            {
                const auto k = l->getIntAttribute (knobKey.toString()) - 1;
                if (juce::isPositiveAndBelow (k, splitmix::host::HostedSlot::numKnobs))
                    links[(size_t) k] = { l->getStringAttribute (paramKey.toString()), l->getStringAttribute (nameKey.toString()) };
            }
            const auto settings = partAt (*e, statePartKey);
            side.sources[(size_t) i] = splitmix::Source::plugin;
            side.unlinkedStateToken[(size_t) i] = ++nextUnlinkedToken;
            if (! slot.applyState (description, settings, links))
            {
                if (i == 0)
                {
                    side.pluginCurve = {};
                    engine.setPluginCurve (sideIdx, {});   // the old plugin's curve is not this one's
                }
                slot.load (description, settings, links, true, {}, quiet);
            }
        }
        else if (source == splitmix::Source::file && e != nullptr)
        {
            // Read here, at once, so the project sounds right from its first block.
            auto& f = side.files[(size_t) i];
            f = {};
            f.name = e->getStringAttribute (nameKey.toString());
            f.packed = partAt (*e, partKey);
            const auto raw = unpack (f.packed);
            juce::String problem;
            if (i == 0)
            {
                f.capture = splitmix::user::readCapture (raw, f.name, problem);
                side.captureLatency.store (f.capture != nullptr ? engine.getCaptureLatencyForRate (f.capture->rate) : 0,
                                           std::memory_order_relaxed);
                engine.setUserCapture (sideIdx, f.capture);
            }
            else
            {
                f.impulse = splitmix::user::readImpulse (raw, f.name, true, problem);
                engine.setUserRoom (sideIdx, f.impulse);
            }
            f.problem = problem;
            side.atomicFileId[(size_t) i].store (++nextFileId, std::memory_order_relaxed);
            side.sources[(size_t) i] = splitmix::Source::file;
            if (problem.isNotEmpty() && isHeard)
                message (f.name + ": " + problem);
        }
        else
        {
            side.sources[(size_t) i] = source;
        }
    }

    side.cabFile = {};
    side.atomicCabFileId.store (0, std::memory_order_relaxed);
    if (auto* c = container.getChildByName (cabFileTag.toString()))
    {
        side.cabFile.name = c->getStringAttribute (nameKey.toString());
        side.cabFile.packed = partAt (*c, partKey);
        juce::String problem;
        side.cabFile.impulse = splitmix::user::readImpulse (unpack (side.cabFile.packed), side.cabFile.name, false, problem);
        side.cabFile.problem = problem;
        if (side.cabFile.impulse != nullptr)
            side.atomicCabFileId.store (++nextFileId, std::memory_order_relaxed);
    }
    engine.setUserCab (sideIdx, side.cabFile.impulse);
}

void SplitMixProcessor::restoreSlots (const juce::XmlElement& slots, const juce::Array<juce::MemoryBlock>& parts)
{
    const ScopedIntCounter suppressHist (suppressHistory);
    const ScopedAtomicCounter suppressEd (suppressPresetEdited);

    {
        const juce::ScopedLock sl (recordLock);
        restorePending = false;
    }
    pendingSide = -1;
    for (int k = 0; k < 3; ++k)
        dropFileReads (k);

    history.clearAll();
    presets.clearEditedMemory();
    presets.setProjectSelection (slots.getStringAttribute (presetNameKey.toString()),
                                 slots.getBoolAttribute (presetEditedKey.toString(), false));

    const int h = slots.getStringAttribute (heardKey.toString()) == "B" ? 1 : 0;
    const auto* otherXml = slots.getChildByName (sideTag.toString());
    const bool hasB = otherXml != nullptr || h == 1;

    // Hold audio thread on clean atomic snapshots while both sides are restored.
    sideBReady.store (false, std::memory_order_release);
    liveParamSide.store (-1, std::memory_order_release);

    // Set active flags BEFORE loading plugins so the unheard side's resolveLink never touches DAW knobs.
    sides[(size_t) h]->amp.setActive (true);
    sides[(size_t) h]->room.setActive (true);
    sides[(size_t) (1 - h)]->amp.setActive (false);
    sides[(size_t) (1 - h)]->room.setActive (false);

    heardSide.store (h, std::memory_order_release);

    restoreOneSide (h, *sides[(size_t) h], slots, parts, true, true);
    if (otherXml != nullptr)
    {
        restoreOneSide (1 - h, *sides[(size_t) (1 - h)], *otherXml, parts, false, true);
        // Share fileId / unlinkedStateToken when A and B hold identical binary payloads or flags.
        const auto sameBytes = [] (const juce::MemoryBlock& a, const juce::MemoryBlock& b)
        {
            return a.getSize() > 0 && a.getSize() == b.getSize() && std::memcmp (a.getData(), b.getData(), a.getSize()) == 0;
        };
        for (int i = 0; i < 2; ++i)
        {
            if (sides[0]->sources[(size_t) i] == splitmix::Source::file
                && sides[1]->sources[(size_t) i] == splitmix::Source::file
                && sameBytes (sides[0]->files[(size_t) i].packed, sides[1]->files[(size_t) i].packed))
                sides[1]->atomicFileId[(size_t) i].store (sides[0]->atomicFileId[(size_t) i].load (std::memory_order_relaxed), std::memory_order_relaxed);
            const bool flagSame = slots.getBoolAttribute (i == 0 ? sameAmpUnlinkedKey.toString() : sameRoomUnlinkedKey.toString(), false);
            if (sides[0]->sources[(size_t) i] == splitmix::Source::plugin
                && sides[1]->sources[(size_t) i] == splitmix::Source::plugin
                && (flagSame || sameBytes (sides[0]->slot (i).getStateForProject(), sides[1]->slot (i).getStateForProject())))
                sides[1]->unlinkedStateToken[(size_t) i] = sides[0]->unlinkedStateToken[(size_t) i];
        }
        if (sameBytes (sides[0]->cabFile.packed, sides[1]->cabFile.packed))
            sides[1]->atomicCabFileId.store (sides[0]->atomicCabFileId.load (std::memory_order_relaxed), std::memory_order_relaxed);
    }
    else
    {
        auto& other = *sides[(size_t) (1 - h)];
        other.amp.unload();
        other.room.unload();
        other.sources = { splitmix::Source::builtIn, splitmix::Source::builtIn };
        other.files = {};
        other.cabFile = {};
        other.cabKeep = -1.0f;
        other.pluginCurve = {};
        other.captureLatency.store (0, std::memory_order_relaxed);
        other.atomicFileId[0].store (0, std::memory_order_relaxed);
        other.atomicFileId[1].store (0, std::memory_order_relaxed);
        other.atomicCabFileId.store (0, std::memory_order_relaxed);
        engine.setUserCapture (1 - h, nullptr);
        engine.setUserRoom (1 - h, nullptr);
        engine.setUserCab (1 - h, nullptr);
        engine.setPluginCurve (1 - h, {});
        captureSideParams (other);
    }

    captureSideParams (*sides[(size_t) h]);
    sideBCreated.store (hasB, std::memory_order_release);
    presetDirtyFromParam.store (false, std::memory_order_relaxed);
    slotChanged();   // updates all slot atomics and publishes sideBReady
    liveParamSide.store (h, std::memory_order_release);
    ++sessionChanges;
}

splitmix::host::Slots::Info SplitMixProcessor::getSlotInfo (int layer) const
{
    const auto i = (size_t) slotIndex (layer);
    const auto& side = currentSide();
    Info info;
    info.source = side.sources[i];
    info.loadingFile = side.files[i].reading;

    switch (info.source)
    {
        case splitmix::Source::builtIn:
            info.status = Status::playing;
            break;

        case splitmix::Source::plugin:
        {
            const auto& slot = side.slot ((int) i);
            using S = splitmix::host::HostedSlot::Status;
            const auto s = slot.getStatus();
            info.status = s == S::playing ? Status::playing : s == S::loading ? Status::loading
                        : s == S::missing ? Status::missing : s == S::failed ? Status::failed : Status::empty;
            info.name = slot.getDescription().name;
            info.maker = slot.getDescription().manufacturerName;
            info.problem = slot.getError();
            info.latencyMs = slot.getLatencyMs();
            info.windowOpen = slot.isWindowOpen();
            break;
        }

        case splitmix::Source::file:
        {
            const auto& f = side.files[i];
            info.name = f.name;
            info.status = (i == 0 ? f.capture != nullptr : f.impulse != nullptr) ? Status::playing : Status::failed;
            info.problem = f.problem;
            break;
        }

        case splitmix::Source::nothing:
            info.status = Status::empty;
            break;
    }
    return info;
}

void SplitMixProcessor::cabOffForPlugin()
{
    // Most amp plugins have their own cabinet. Cab comes back when the amp is built in again.
    auto& side = currentSide();
    auto* cab = state.getParameter (id::ampCab);
    if (side.cabKeep < 0.0f)
        side.cabKeep = cab->convertFrom0to1 (cab->getValue());
    if (cab->convertFrom0to1 (cab->getValue()) != 0.0f)
    {
        cab->beginChangeGesture();
        cab->setValueNotifyingHost (cab->convertTo0to1 (0.0f));
        cab->endChangeGesture();
        message ("Cab is now off, because most amp plugins have their own cabinet. Tap Cab to turn it back on.");
    }
}

void SplitMixProcessor::cabBackFromPlugin()
{
    auto& side = currentSide();
    if (side.cabKeep < 0.0f)
        return;
    auto* cab = state.getParameter (id::ampCab);
    cab->beginChangeGesture();
    cab->setValueNotifyingHost (cab->convertTo0to1 (side.cabKeep));
    cab->endChangeGesture();
    side.cabKeep = -1.0f;
}

void SplitMixProcessor::dropFileReads (int which)
{
    ++fileRequests[(size_t) which];
    for (auto& side : sides)
        (which == 2 ? side->cabFile : side->files[(size_t) which]).reading = false;
}

void SplitMixProcessor::useBuiltIn (int layer)
{
    const auto h = heardSide.load();
    const bool record = suppressHistory == 0;
    if (record)
        history.beginGroup (h, true,
                            [this] { return captureCurrentParams(); },
                            [this, h] { return captureFullSideSnapshot (h); });

    const auto i = (size_t) slotIndex (layer);
    auto& side = currentSide();
    dropFileReads ((int) i);
    if (side.sources[i] == splitmix::Source::plugin)
    {
        side.slot ((int) i).unload();
        if (layer == splitmix::amp)
            cabBackFromPlugin();
    }
    if (side.sources[i] == splitmix::Source::file)
    {
        side.files[i] = {};
        side.atomicFileId[i].store (0, std::memory_order_relaxed);
        if (layer == splitmix::amp)
        {
            side.captureLatency.store (0, std::memory_order_relaxed);
            engine.setUserCapture (h, nullptr);
        }
        else
        {
            engine.setUserRoom (h, nullptr);
        }
    }
    side.sources[i] = splitmix::Source::builtIn;
    ++soundSlotChanges;
    if (record && history.endGroup (h, [this] { return captureCurrentParams(); },
                                    [this, h] { return captureFullSideSnapshot (h); }))
        ++sessionChanges;
    markPresetEdited();
    slotChanged();
    markProjectChanged();
}

void SplitMixProcessor::loadPlugin (int layer, const juce::PluginDescription& description)
{
    if (splitmix::host::PluginList::isSplitMix (description))
    {
        message ("Split Mix cannot load itself.");
        return;
    }

    const auto h = heardSide.load();
    const bool record = suppressHistory == 0;
    if (record)
        history.beginGroup (h, true,
                            [this] { return captureCurrentParams(); },
                            [this, h] { return captureFullSideSnapshot (h); });

    const auto i = (size_t) slotIndex (layer);
    auto& side = currentSide();
    dropFileReads ((int) i);
    if (layer == splitmix::amp && side.sources[i] != splitmix::Source::plugin)
        cabOffForPlugin();
    if (side.sources[i] == splitmix::Source::file)
    {
        side.files[i] = {};
        side.atomicFileId[i].store (0, std::memory_order_relaxed);
        if (layer == splitmix::amp)
        {
            side.captureLatency.store (0, std::memory_order_relaxed);
            engine.setUserCapture (h, nullptr);
        }
        else
        {
            engine.setUserRoom (h, nullptr);
        }
    }
    side.sources[i] = splitmix::Source::plugin;
    side.unlinkedStateToken[i] = ++nextUnlinkedToken;
    if (layer == splitmix::amp)
    {
        side.pluginCurve = {};
        engine.setPluginCurve (h, {});   // the new plugin is measured; until then, the slow catch-up
    }
    auto& targetSlot = side.slot ((int) i);
    const auto priorStatus = targetSlot.getStatus();
    const bool sameMissingOrFailed = (priorStatus == splitmix::host::HostedSlot::Status::missing
                                      || priorStatus == splitmix::host::HostedSlot::Status::failed)
                                     && targetSlot.getDescription().name.equalsIgnoreCase (description.name)
                                     && targetSlot.getDescription().manufacturerName.equalsIgnoreCase (description.manufacturerName);
    if (sameMissingOrFailed)
    {
        const auto preservedState = targetSlot.getStateForProject();
        const auto preservedLinks = targetSlot.getLinks();
        targetSlot.load (description, preservedState, preservedLinks, false);
    }
    else
    {
        targetSlot.load (description);
    }
    if (record && history.endGroup (h, [this] { return captureCurrentParams(); },
                                    [this, h] { return captureFullSideSnapshot (h); }))
        ++sessionChanges;
    markPresetEdited();
    slotChanged();
    markProjectChanged();
}

void SplitMixProcessor::loadFile (int layer, const juce::File& file)
{
    readFileInBackground (layer, file, false);
}

void SplitMixProcessor::loadCabFile (const juce::File& file)
{
    readFileInBackground (splitmix::amp, file, true);
}

void SplitMixProcessor::readFileInBackground (int layer, const juce::File& file, bool cab)
{
    const auto sideIdx = heardSide.load();
    const auto which = cab ? 2 : slotIndex (layer);
    const auto request = ++fileRequests[(size_t) which];
    auto& side = *sides[(size_t) sideIdx];
    auto& target = cab ? side.cabFile : side.files[(size_t) which];
    target.reading = true;
    ++filesReading;
    ++slotChanges;

    fileReader.addJob ([this, a = alive, sideIdx, layer, file, cab, which, request]
    {
        juce::MemoryBlock bytes;
        juce::String problem;
        std::shared_ptr<const splitmix::UserCapture> capture;
        std::shared_ptr<const splitmix::UserImpulse> impulse;
        const auto name = file.getFileName();

        if (file.getSize() > (juce::int64) splitmix::user::maxFileBytes)
            problem = name + " is too big to load.";
        else if (! file.loadFileAsData (bytes))
            problem = "Split Mix could not open " + name + ".";
        else if (! cab && layer == splitmix::amp)
            capture = splitmix::user::readCapture (bytes, name, problem);
        else
            impulse = splitmix::user::readImpulse (bytes, name, ! cab, problem);

        auto compressed = problem.isEmpty() ? pack (bytes) : juce::MemoryBlock();
        const auto size = bytes.getSize();

        juce::MessageManager::callAsync ([this, a, sideIdx, layer, cab, name, capture, impulse, problem, size, which, request,
                                          packed = std::move (compressed)]() mutable
        {
            if (! a->load())
                return;
            --filesReading;
            if (request != fileRequests[(size_t) which] || sideIdx != heardSide.load())
            {
                slotChanged();   // a later choice or side switch won: this read is dropped
                return;
            }
            auto& s = *sides[(size_t) sideIdx];
            (cab ? s.cabFile : s.files[(size_t) slotIndex (layer)]).reading = false;

            if (problem.isNotEmpty())
            {
                message (problem.startsWith (name) ? problem : name + ": " + problem);
                slotChanged();
                return;
            }
            if (size > bigFileBytes)
                message (name + " is big. The project keeps a copy of it, so the project grows by "
                         + juce::String ((double) packed.getSize() / (1024.0 * 1024.0), 1) + " MB.");

            if (cab)
                setCabFile (sideIdx, impulse, name, std::move (packed));
            else
                setFile (sideIdx, layer, capture, impulse, name, std::move (packed));
        });
    });
}

void SplitMixProcessor::setFile (int sideIdx, int layer, std::shared_ptr<const splitmix::UserCapture> capture,
                                 std::shared_ptr<const splitmix::UserImpulse> impulse,
                                 const juce::String& name, juce::MemoryBlock packed)
{
    const auto i = (size_t) slotIndex (layer);
    auto& side = *sides[(size_t) sideIdx];
    const bool isHeard = sideIdx == heardSide.load();
    const bool record = isHeard && suppressHistory == 0;
    if (record)
        history.beginGroup (sideIdx, true,
                            [this] { return captureCurrentParams(); },
                            [this, sideIdx] { return captureFullSideSnapshot (sideIdx); });

    if (side.sources[i] == splitmix::Source::plugin)
    {
        side.slot ((int) i).unload();
        if (layer == splitmix::amp && isHeard)
            cabBackFromPlugin();
    }

    auto& f = side.files[i];
    f.capture = std::move (capture);
    f.impulse = std::move (impulse);
    f.name = name;
    f.packed = std::move (packed);
    f.problem.clear();
    if (layer == splitmix::amp)
    {
        side.captureLatency.store (f.capture != nullptr ? engine.getCaptureLatencyForRate (f.capture->rate) : 0,
                                   std::memory_order_relaxed);
        engine.setUserCapture (sideIdx, f.capture);
    }
    else
    {
        engine.setUserRoom (sideIdx, f.impulse);
    }
    side.atomicFileId[i].store (++nextFileId, std::memory_order_relaxed);
    side.sources[i] = splitmix::Source::file;
    ++soundSlotChanges;
    if (record && history.endGroup (sideIdx, [this] { return captureCurrentParams(); },
                                    [this, sideIdx] { return captureFullSideSnapshot (sideIdx); }))
        ++sessionChanges;
    markPresetEdited();
    slotChanged();
    markProjectChanged();
}

void SplitMixProcessor::setCabFile (int sideIdx, std::shared_ptr<const splitmix::UserImpulse> impulse,
                                    const juce::String& name, juce::MemoryBlock packed)
{
    auto& side = *sides[(size_t) sideIdx];
    const bool isHeard = sideIdx == heardSide.load();
    const bool record = isHeard && suppressHistory == 0;
    if (record)
        history.beginGroup (sideIdx, true,
                            [this] { return captureCurrentParams(); },
                            [this, sideIdx] { return captureFullSideSnapshot (sideIdx); });

    side.cabFile.impulse = std::move (impulse);
    side.cabFile.name = name;
    side.cabFile.packed = std::move (packed);
    side.cabFile.problem.clear();
    side.atomicCabFileId.store (side.cabFile.impulse != nullptr ? ++nextFileId : 0, std::memory_order_relaxed);
    engine.setUserCab (sideIdx, side.cabFile.impulse);
    ++soundSlotChanges;
    updateEngineSlots();

    if (isHeard)
    {
        // Loading a cab file chooses it: Cab "Your cab file".
        auto* cab = state.getParameter (id::ampCab);
        cab->beginChangeGesture();
        cab->setValueNotifyingHost (cab->convertTo0to1 (4.0f));
        cab->endChangeGesture();
        side.cabKeep = -1.0f;
    }
    if (record && history.endGroup (sideIdx, [this] { return captureCurrentParams(); },
                                    [this, sideIdx] { return captureFullSideSnapshot (sideIdx); }))
        ++sessionChanges;
    markPresetEdited();
    slotChanged();
    markProjectChanged();
}

juce::String SplitMixProcessor::getCabFileName() const
{
    const auto& cabFile = currentSide().cabFile;
    return cabFile.impulse != nullptr ? cabFile.name : juce::String();
}

void SplitMixProcessor::removeFromSlot (int layer)
{
    const auto h = heardSide.load();
    const bool record = suppressHistory == 0;
    if (record)
        history.beginGroup (h, true,
                            [this] { return captureCurrentParams(); },
                            [this, h] { return captureFullSideSnapshot (h); });

    const auto i = (size_t) slotIndex (layer);
    auto& side = currentSide();
    dropFileReads ((int) i);
    if (side.sources[i] == splitmix::Source::plugin)
    {
        side.slot ((int) i).unload();
        if (layer == splitmix::amp)
            cabBackFromPlugin();
    }
    side.files[i] = {};
    side.atomicFileId[i].store (0, std::memory_order_relaxed);
    if (layer == splitmix::amp)
    {
        side.captureLatency.store (0, std::memory_order_relaxed);
        engine.setUserCapture (h, nullptr);
    }
    else
    {
        engine.setUserRoom (h, nullptr);
    }
    side.sources[i] = splitmix::Source::nothing;
    ++soundSlotChanges;
    if (record && history.endGroup (h, [this] { return captureCurrentParams(); },
                                    [this, h] { return captureFullSideSnapshot (h); }))
        ++sessionChanges;
    markPresetEdited();
    slotChanged();
    markProjectChanged();
}

void SplitMixProcessor::openPluginWindow (int layer)
{
    const auto i = (size_t) slotIndex (layer);
    if (currentSide().sources[i] == splitmix::Source::plugin)
        slotFor (layer).openWindow();
}

void SplitMixProcessor::closePluginWindows()
{
    for (auto& side : sides)
    {
        side->amp.closeWindow();
        side->room.closeWindow();
    }
}

splitmix::host::Slots::KnobInfo SplitMixProcessor::getKnobInfo (int layer, int knob) const
{
    KnobInfo info;
    const auto& slot = slotFor (layer);
    if (! juce::isPositiveAndBelow (knob, splitmix::host::HostedSlot::numKnobs))
        return info;
    const auto& link = slot.getLinks()[(size_t) knob];
    info.linked = link.isLinked();
    info.control = link.name;
    info.linking = slot.getLinkingKnob() == knob;
    return info;
}

void SplitMixProcessor::startLinking (int layer, int knob)  { slotFor (layer).startLinking (knob); }
void SplitMixProcessor::cancelLinking (int layer)           { slotFor (layer).cancelLinking(); }
void SplitMixProcessor::clearLink (int layer, int knob)
{
    const auto h = heardSide.load();
    const bool record = suppressHistory == 0;
    if (record)
        history.beginGroup (h, true,
                            [this] { return captureCurrentParams(); },
                            [this, h] { return captureFullSideSnapshot (h); });

    slotFor (layer).clearLink (knob);

    if (record && history.endGroup (h, [this] { return captureCurrentParams(); },
                                    [this, h] { return captureFullSideSnapshot (h); }))
        ++sessionChanges;
    markPresetEdited();
    slotChanged();
    markProjectChanged();
}

//==============================================================================
// Undo and redo, presets and MIDI learn (phase 5). Message thread unless noted.

void SplitMixProcessor::audioProcessorParameterChanged (juce::AudioProcessor*, int index, float)
{
    // Runs on the audio thread during DAW automation: only touch atomics here.
    if (index == bypassParamIndex)
        return;
    if (sides[0]->amp.isQuietKnobSync() || sides[0]->room.isQuietKnobSync()
        || sides[1]->amp.isQuietKnobSync() || sides[1]->room.isQuietKnobSync())
        return;
    if (suppressPresetEdited.load (std::memory_order_relaxed) == 0)
        presetDirtyFromParam.store (true, std::memory_order_relaxed);
}

void SplitMixProcessor::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index)
{
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;
    if (index == bypassParamIndex || suppressHistory > 0)
        return;
    const auto h = heardSide.load (std::memory_order_relaxed);
    if (sides[(size_t) h]->amp.isSyncingFromPlugin() || sides[(size_t) h]->room.isSyncingFromPlugin())
        return;

    history.gestureBegin (h, index, [this] { return captureCurrentParams(); });
}

void SplitMixProcessor::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index)
{
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;
    if (index == bypassParamIndex || suppressHistory > 0)
        return;
    const auto h = heardSide.load (std::memory_order_relaxed);
    if (sides[(size_t) h]->amp.isSyncingFromPlugin() || sides[(size_t) h]->room.isSyncingFromPlugin())
        return;

    if (history.gestureEnd (h, index, [this] { return captureCurrentParams(); }))
        ++sessionChanges;
}

splitmix::History::Snapshot SplitMixProcessor::captureFullSideSnapshot (int sideIdx)
{
    splitmix::History::Snapshot snap;
    auto& side = *sides[(size_t) sideIdx];
    snap.params = sideIdx == heardSide.load() ? captureCurrentParams() : side.params;
    auto xml = std::make_unique<juce::XmlElement> ("SLOTS");
    appendSideXml (*xml, side, snap.parts, false);
    for (auto* slotXml : xml->getChildWithTagNameIterator (slotTag.toString()))
        if (slotXml->getStringAttribute (sourceKey.toString()) == "plugin" && ! slotXml->hasAttribute (statePartKey.toString()))
        {
            auto& slot = slotXml->getStringAttribute (layerKey.toString()) == "room" ? side.room : side.amp;
            slotXml->setAttribute (statePartKey.toString(), snap.parts.size());
            snap.parts.add (slot.getStateForProject());
        }
    snap.slots.reset (xml.release());
    snap.hasSlots = true;
    return snap;
}

void SplitMixProcessor::applyHistorySnapshot (const splitmix::History::Snapshot& snap)
{
    const ScopedIntCounter suppressHist (suppressHistory);
    const auto h = heardSide.load();
    applyParamsVector (snap.params, true);
    if (snap.hasSlots && snap.slots != nullptr)
    {
        for (int k = 0; k < 3; ++k)
            dropFileReads (k);
        restoreOneSide (h, *sides[(size_t) h], *snap.slots, snap.parts, true, true);
        ++soundSlotChanges;
        slotChanged();
    }
    markPresetEdited();
    markProjectChanged();
    ++sessionChanges;
}

bool SplitMixProcessor::canUndo() const { return history.canUndo (heardSide.load()); }
bool SplitMixProcessor::canRedo() const { return history.canRedo (heardSide.load()); }

void SplitMixProcessor::undo()
{
    if (history.undo (heardSide.load(), [this] (const splitmix::History::Snapshot& s) { applyHistorySnapshot (s); }))
        ++sessionChanges;
}

void SplitMixProcessor::redo()
{
    if (history.redo (heardSide.load(), [this] (const splitmix::History::Snapshot& s) { applyHistorySnapshot (s); }))
        ++sessionChanges;
}

void SplitMixProcessor::beginUndoGroup()
{
    const auto h = heardSide.load();
    if (suppressHistory == 0)
        history.beginGroup (h, false,
                            [this] { return captureCurrentParams(); },
                            [this, h] { return captureFullSideSnapshot (h); });
}

void SplitMixProcessor::endUndoGroup()
{
    const auto h = heardSide.load();
    if (suppressHistory == 0 && history.endGroup (h,
                                                  [this] { return captureCurrentParams(); },
                                                  [this, h] { return captureFullSideSnapshot (h); }))
        ++sessionChanges;
}

//------------------------------------------------------------------------------
void SplitMixProcessor::markPresetEdited()
{
    if (suppressPresetEdited.load (std::memory_order_relaxed) > 0)
        return;
    if (! presets.isCurrentEdited())
    {
        presets.markEdited();
        rebuildRecord();
        ++sessionChanges;
    }
}

juce::MemoryBlock SplitMixProcessor::capturePresetPayload()
{
    const int h = heardSide.load();
    const bool hasB = sideBCreated.load();
    captureSideParams (*sides[(size_t) h]);

    auto xml = std::make_unique<juce::XmlElement> (presetTag.toString());
    xml->setAttribute (presetVersionKey.toString(), splitmix::Presets::presetFormatVersion);
    xml->setAttribute (pluginVersionKey.toString(), SPLIT_MIX_VERSION_STRING);
    xml->setAttribute (heardKey.toString(), h == 1 ? "B" : "A");
    if (atomicSamePlugin[0].load (std::memory_order_relaxed))
        xml->setAttribute (sameAmpUnlinkedKey.toString(), true);
    if (atomicSamePlugin[1].load (std::memory_order_relaxed))
        xml->setAttribute (sameRoomUnlinkedKey.toString(), true);

    juce::Array<juce::MemoryBlock> parts;
    appendSideXml (*xml, *sides[(size_t) h], parts, true, true);
    if (hasB)
    {
        auto* other = xml->createNewChildElement (sideTag.toString());
        appendSideXml (*other, *sides[(size_t) (1 - h)], parts, true, false);
    }

    const auto attachPluginStates = [&] (juce::XmlElement& parent, Side& side)
    {
        for (auto* slotXml : parent.getChildWithTagNameIterator (slotTag.toString()))
            if (slotXml->getStringAttribute (sourceKey.toString()) == "plugin" && ! slotXml->hasAttribute (statePartKey.toString()))
            {
                auto& slot = slotXml->getStringAttribute (layerKey.toString()) == "room" ? side.room : side.amp;
                slotXml->setAttribute (statePartKey.toString(), parts.size());
                parts.add (slot.getStateForProject());
            }
    };
    attachPluginStates (*xml, *sides[(size_t) h]);
    if (auto* otherXml = xml->getChildByName (sideTag.toString()))
        attachPluginStates (*otherXml, *sides[(size_t) (1 - h)]);

    juce::MemoryBlock dest;
    juce::MemoryOutputStream out (dest, false);
    out.write (partsMagic, sizeof (partsMagic));
    const auto text = xml->toString (juce::XmlElement::TextFormat().withoutHeader().singleLine());
    out.writeInt ((int) text.getNumBytesAsUTF8());
    out.write (text.toRawUTF8(), text.getNumBytesAsUTF8());
    out.writeInt (parts.size());
    for (const auto& part : parts)
    {
        out.writeInt ((int) part.getSize());
        out.write (part.getData(), part.getSize());
    }
    return dest;
}

bool SplitMixProcessor::applyPresetPayload (const juce::MemoryBlock& payload, juce::String& error)
{
    if (payload.getSize() < 12 || payload.getSize() > 128u * 1024u * 1024u)
    {
        error = "That preset file is damaged.";
        return false;
    }

    juce::Array<juce::MemoryBlock> parts;
    auto xml = readProject (payload.getData(), (int) payload.getSize(), &parts);
    if (xml == nullptr)
    {
        error = "That preset file is damaged.";
        return false;
    }
    if (! splitmix::Presets::validatePresetXml (*xml, state, error))
        return false;

    // Verify every referenced binary part index exists before mutating any state.
    const auto validatePartRefs = [&] (const juce::XmlElement& container) -> bool
    {
        for (auto* s : container.getChildWithTagNameIterator (slotTag.toString()))
        {
            if (s->hasAttribute (partKey.toString()))
            {
                const int idx = s->getIntAttribute (partKey.toString(), -1);
                if (! juce::isPositiveAndBelow (idx, parts.size()))
                    return false;
            }
            if (s->hasAttribute (statePartKey.toString()))
            {
                const int idx = s->getIntAttribute (statePartKey.toString(), -1);
                if (! juce::isPositiveAndBelow (idx, parts.size()))
                    return false;
            }
        }
        if (auto* c = container.getChildByName (cabFileTag.toString()))
        {
            if (c->hasAttribute (partKey.toString()))
            {
                const int idx = c->getIntAttribute (partKey.toString(), -1);
                if (! juce::isPositiveAndBelow (idx, parts.size()))
                    return false;
            }
        }
        return true;
    };
    if (! validatePartRefs (*xml)
        || (xml->getChildByName (sideTag.toString()) != nullptr && ! validatePartRefs (*xml->getChildByName (sideTag.toString()))))
    {
        error = "That preset file is damaged.";
        return false;
    }

    const int h = xml->getStringAttribute (heardKey.toString()) == "B" ? 1 : 0;

    // Parse the heard side's parameters BEFORE mutating anything, so any error leaves sound untouched.
    const auto ids = splitmix::params::allIdsInOrder();
    std::vector<float> heardValues ((size_t) ids.size(), 0.0f);
    {
        auto paramTree = juce::ValueTree::fromXml (*xml);
        splitmix::cleanStateNumbers (paramTree);
        const auto rh = paramTree.getChildWithProperty (idKey, id::roomHears);
        const auto ao = paramTree.getChildWithProperty (idKey, id::ampOn);
        const bool legacyClean = (rh.isValid() && rh.hasProperty (valueKey) && (double) rh.getProperty (valueKey) >= 0.5)
                              || (ao.isValid() && ao.hasProperty (valueKey) && (double) ao.getProperty (valueKey) < 0.5);
        for (int i = 0; i < ids.size(); ++i)
            if (auto* p = state.getParameter (ids[i]))
            {
                auto child = paramTree.getChildWithProperty (idKey, ids[i]);
                if (child.isValid() && child.hasProperty (valueKey))
                    heardValues[(size_t) i] = (float) (double) child.getProperty (valueKey);
                else if (ids[i] == id::abMorph && h == 1)
                    heardValues[(size_t) i] = 100.0f;
                else if (ids[i] == id::roomSendClean && legacyClean)
                    heardValues[(size_t) i] = 100.0f;
                else
                    heardValues[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
            }
    }

    const ScopedIntCounter suppressHist (suppressHistory);
    const ScopedAtomicCounter suppressEd (suppressPresetEdited);
    restoreGeneration.fetch_add (1, std::memory_order_acq_rel);

    pendingSide = -1;
    for (int k = 0; k < 3; ++k)
        dropFileReads (k);

    const auto* otherXml = xml->getChildByName (sideTag.toString());
    const bool hasB = otherXml != nullptr || h == 1;

    // Hold audio thread on clean atomic snapshots while APVTS and both sides are replaced.
    captureSideParams (*sides[(size_t) heardSide.load (std::memory_order_relaxed)]);
    sideBReady.store (false, std::memory_order_release);
    liveParamSide.store (-1, std::memory_order_release);

    sides[(size_t) h]->amp.setActive (true);
    sides[(size_t) h]->room.setActive (true);
    sides[(size_t) (1 - h)]->amp.setActive (false);
    sides[(size_t) (1 - h)]->room.setActive (false);

    heardSide.store (h, std::memory_order_release);

    applyParamsVector (heardValues, true);
    restoreOneSide (h, *sides[(size_t) h], *xml, parts, true, true);
    if (otherXml != nullptr)
    {
        restoreOneSide (1 - h, *sides[(size_t) (1 - h)], *otherXml, parts, false, true);
        const auto sameBytes = [] (const juce::MemoryBlock& a, const juce::MemoryBlock& b)
        {
            return a.getSize() > 0 && a.getSize() == b.getSize() && std::memcmp (a.getData(), b.getData(), a.getSize()) == 0;
        };
        for (int i = 0; i < 2; ++i)
        {
            if (sides[0]->sources[(size_t) i] == splitmix::Source::file
                && sides[1]->sources[(size_t) i] == splitmix::Source::file
                && sameBytes (sides[0]->files[(size_t) i].packed, sides[1]->files[(size_t) i].packed))
                sides[1]->atomicFileId[(size_t) i].store (sides[0]->atomicFileId[(size_t) i].load (std::memory_order_relaxed), std::memory_order_relaxed);
            const bool flagSame = xml->getBoolAttribute (i == 0 ? sameAmpUnlinkedKey.toString() : sameRoomUnlinkedKey.toString(), false);
            if (sides[0]->sources[(size_t) i] == splitmix::Source::plugin
                && sides[1]->sources[(size_t) i] == splitmix::Source::plugin
                && (flagSame || sameBytes (sides[0]->slot (i).getStateForProject(), sides[1]->slot (i).getStateForProject())))
                sides[1]->unlinkedStateToken[(size_t) i] = sides[0]->unlinkedStateToken[(size_t) i];
        }
        if (sameBytes (sides[0]->cabFile.packed, sides[1]->cabFile.packed))
            sides[1]->atomicCabFileId.store (sides[0]->atomicCabFileId.load (std::memory_order_relaxed), std::memory_order_relaxed);
    }
    else
    {
        auto& other = *sides[(size_t) (1 - h)];
        other.amp.unload();
        other.room.unload();
        other.sources = { splitmix::Source::builtIn, splitmix::Source::builtIn };
        other.files = {};
        other.cabFile = {};
        other.cabKeep = -1.0f;
        other.pluginCurve = {};
        other.captureLatency.store (0, std::memory_order_relaxed);
        other.atomicFileId[0].store (0, std::memory_order_relaxed);
        other.atomicFileId[1].store (0, std::memory_order_relaxed);
        other.atomicCabFileId.store (0, std::memory_order_relaxed);
        engine.setUserCapture (1 - h, nullptr);
        engine.setUserRoom (1 - h, nullptr);
        engine.setUserCab (1 - h, nullptr);
        engine.setPluginCurve (1 - h, {});
        captureSideParams (other);
    }

    captureSideParams (*sides[(size_t) h]);
    sideBCreated.store (hasB, std::memory_order_release);
    history.clearAll();
    presetDirtyFromParam.store (false, std::memory_order_relaxed);
    slotChanged();   // updates all slot atomics and publishes sideBReady
    liveParamSide.store (h, std::memory_order_release);
    markProjectChanged();
    ++sessionChanges;
    return true;
}

void SplitMixProcessor::applyBuiltInPreset (const splitmix::Presets::BuiltIn& builtIn)
{
    const ScopedIntCounter suppressHist (suppressHistory);
    const ScopedAtomicCounter suppressEd (suppressPresetEdited);
    restoreGeneration.fetch_add (1, std::memory_order_acq_rel);

    pendingSide = -1;
    for (int k = 0; k < 3; ++k)
        dropFileReads (k);

    captureSideParams (*sides[(size_t) heardSide.load (std::memory_order_relaxed)]);
    sideBReady.store (false, std::memory_order_release);
    liveParamSide.store (-1, std::memory_order_release);

    for (int s = 0; s < 2; ++s)
    {
        auto& side = *sides[(size_t) s];
        side.amp.setActive (false);
        side.room.setActive (false);
        side.amp.unload();
        side.room.unload();
        side.sources = { splitmix::Source::builtIn, splitmix::Source::builtIn };
        side.files = {};
        side.cabFile = {};
        side.cabKeep = -1.0f;
        side.pluginCurve = {};
        side.captureLatency.store (0, std::memory_order_relaxed);
        side.atomicFileId[0].store (0, std::memory_order_relaxed);
        side.atomicFileId[1].store (0, std::memory_order_relaxed);
        side.atomicCabFileId.store (0, std::memory_order_relaxed);
        engine.setUserCapture (s, nullptr);
        engine.setUserRoom (s, nullptr);
        engine.setUserCab (s, nullptr);
        engine.setPluginCurve (s, {});
    }

    heardSide.store (0, std::memory_order_release);
    sideBCreated.store (false, std::memory_order_release);
    sides[0]->amp.setActive (true);
    sides[0]->room.setActive (true);

    const auto ids = splitmix::params::allIdsInOrder();
    std::vector<float> values ((size_t) ids.size(), 0.0f);
    for (int i = 0; i < ids.size(); ++i)
        if (auto* p = state.getParameter (ids[i]))
            values[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());

    for (const auto& [paramId, val] : builtIn.values)
    {
        const auto idx = ids.indexOf (paramId);
        if (idx >= 0)
            values[(size_t) idx] = val;
    }

    applyParamsVector (values, true);
    captureSideParams (*sides[0]);
    sides[1]->params = sides[0]->params;
    syncSideAtomicParams (*sides[1]);

    history.clearAll();
    presetDirtyFromParam.store (false, std::memory_order_relaxed);
    slotChanged();
    liveParamSide.store (0, std::memory_order_release);
    markProjectChanged();
    ++sessionChanges;
}

std::vector<splitmix::Session::PresetEntry> SplitMixProcessor::getPresets() const { return presets.list(); }
juce::String SplitMixProcessor::getCurrentPresetName() const { return presets.currentName(); }
bool SplitMixProcessor::isCurrentPresetEdited() const { return presets.isCurrentEdited(); }

void SplitMixProcessor::loadPreset (const juce::String& targetId)
{
    juce::String msg;
    const bool ok = presets.load (targetId,
                                  [this] { return capturePresetPayload(); },
                                  [this] (const juce::MemoryBlock& bytes, juce::String& err) { return applyPresetPayload (bytes, err); },
                                  [this] (const splitmix::Presets::BuiltIn& b) { applyBuiltInPreset (b); },
                                  msg);
    if (! ok && msg.isNotEmpty())
        message (msg);
    rebuildRecord();
    ++sessionChanges;
}

void SplitMixProcessor::stepPreset (int delta)
{
    juce::String msg;
    const bool ok = presets.step (delta,
                                  [this] { return capturePresetPayload(); },
                                  [this] (const juce::MemoryBlock& bytes, juce::String& err) { return applyPresetPayload (bytes, err); },
                                  [this] (const splitmix::Presets::BuiltIn& b) { applyBuiltInPreset (b); },
                                  msg);
    if (! ok && msg.isNotEmpty())
        message (msg);
    rebuildRecord();
    ++sessionChanges;
}

juce::String SplitMixProcessor::savePreset()
{
    const auto msg = presets.save ([this] { return capturePresetPayload(); });
    rebuildRecord();
    markProjectChanged();
    ++sessionChanges;
    return msg;
}

juce::String SplitMixProcessor::savePresetAsNew()
{
    const auto msg = presets.saveAsNew ([this] { return capturePresetPayload(); });
    rebuildRecord();
    markProjectChanged();
    ++sessionChanges;
    return msg;
}

juce::String SplitMixProcessor::renamePreset (const juce::String& targetId, const juce::String& newName)
{
    const auto err = presets.rename (targetId, newName);
    if (err.isEmpty())
    {
        rebuildRecord();
        markProjectChanged();
        ++sessionChanges;
    }
    return err;
}

bool SplitMixProcessor::deletePreset (const juce::String& targetId, juce::String& outMessage)
{
    const bool ok = presets.remove (targetId, outMessage);
    if (ok)
    {
        rebuildRecord();
        markProjectChanged();
        ++sessionChanges;
    }
    return ok;
}

bool SplitMixProcessor::undoDeletePreset()
{
    const bool ok = presets.undoRemove ([this] (const juce::MemoryBlock& bytes, juce::String& err)
    {
        return applyPresetPayload (bytes, err);
    });
    if (ok)
    {
        rebuildRecord();
        markProjectChanged();
        ++sessionChanges;
    }
    return ok;
}

void SplitMixProcessor::revealPresetFolder() { presets.revealFolder(); }

void SplitMixProcessor::refreshPresets()
{
    presets.refresh();
    ++sessionChanges;
}

//------------------------------------------------------------------------------
std::vector<splitmix::Session::MidiLinkInfo> SplitMixProcessor::getMidiLinks() const
{
    midiMap->reloadIfChanged();
    return midiMap->listLinks();
}

juce::String SplitMixProcessor::getMidiLinkLabel (const juce::String& paramId) const
{
    const auto idx = splitmix::midi::indexForParam (paramId);
    return idx >= 0 ? midiMap->getLink (idx).label() : juce::String();
}

juce::String SplitMixProcessor::getMidiLearningParam() const { return midiRouter.getLearningParam(); }
bool SplitMixProcessor::isMidiLearnHintDue() const { return midiRouter.isLearnHintDue(); }

void SplitMixProcessor::startMidiLearn (const juce::String& paramId)
{
    midiRouter.startLearn (paramId, *midiMap);
    ++sessionChanges;
}

void SplitMixProcessor::cancelMidiLearn()
{
    midiRouter.cancelLearn();
    ++sessionChanges;
}

void SplitMixProcessor::clearMidiLink (const juce::String& paramId)
{
    const auto idx = splitmix::midi::indexForParam (paramId);
    if (idx >= 0)
    {
        midiMap->clearLink (idx);
        ++sessionChanges;
    }
}

void SplitMixProcessor::clearAllMidiLinks()
{
    midiMap->clearAll();
    ++sessionChanges;
}

double SplitMixProcessor::getTailLengthSeconds() const
{
    // Called from any thread: only atomic fields are read.
    double tail = 0.0;
    const int count = sideBReady.load (std::memory_order_relaxed) ? 2 : 1;
    for (int s = 0; s < count; ++s)
    {
        const auto& side = *sides[(size_t) s];
        auto sideTail = (double) engine.getRoomTailSeconds (s) + 0.06 + 0.04;
        if (side.room.isPlaying())
            sideTail = juce::jmax (sideTail, side.room.getTailSeconds() + 0.06);
        if (side.amp.isPlaying())
            sideTail += side.amp.getTailSeconds();
        tail = juce::jmax (tail, sideTail);
    }
    return juce::jmin (tail, 60.0);
}

void SplitMixProcessor::timerCallback()
{
    // Lazily create Side B if DAW automation or MIDI moved A/B morph off A before B was ever opened.
    if (! sideBCreated.load (std::memory_order_relaxed)
        && raws.abMorph->load (std::memory_order_relaxed) > 0.05f)
    {
        ensureSideB();
        ++sessionChanges;
    }

    // A loaded plugin changed its delay: the engine lined up to it, so the DAW is told.
    const auto latency = engine.getLatencySamples();
    if (latency != getLatencySamples())
        setLatencySamples (latency);

    // If a plugin scan just finished, auto-retry any missing slots that are now installed.
    const bool scanningNow = pluginList->isScanning();
    if (wasScanningPlugins && ! scanningNow)
    {
        for (int s = 0; s < 2; ++s)
            for (int i = 0; i < 2; ++i)
            {
                auto& slot = sides[(size_t) s]->slot (i);
                if (slot.getStatus() == splitmix::host::HostedSlot::Status::missing
                    && pluginList->find (slot.getDescription()).has_value())
                {
                    const auto savedState = slot.getStateForProject();
                    const auto savedLinks = slot.getLinks();
                    slot.load (slot.getDescription(), savedState, savedLinks, true);
                }
            }
    }
    wasScanningPlugins = scanningNow;

    // Incoming MIDI controls and Learn completion (message thread, 30 Hz).
    if (midiRouter.tick (state, *midiMap))
        ++sessionChanges;

    // Any parameter change (including DAW automation) sets the Edited dot on the preset.
    if (presetDirtyFromParam.exchange (false, std::memory_order_relaxed))
        markPresetEdited();

    // Opt-in local CLI/MCP control bridge (mtime-cached 1 Hz check, message thread only).
    if (localControl != nullptr)
        localControl->tick();
}

void SplitMixProcessor::updateTrackProperties (const TrackProperties& properties)
{
    if (properties.name.has_value())
    {
        const juce::SpinLock::ScopedLockType sl (trackNameLock);
        trackName = *properties.name;
    }
}

juce::String SplitMixProcessor::getTrackName() const
{
    const juce::SpinLock::ScopedLockType sl (trackNameLock);
    return trackName;
}

void SplitMixProcessor::syncInactiveSideKnob (int sideIdx, int layer, int knobIndex, float normalizedValue)
{
    if (! juce::isPositiveAndBelow (sideIdx, 2) || sideIdx == heardSide.load (std::memory_order_relaxed))
        return;
    if (! juce::isPositiveAndBelow (knobIndex, splitmix::host::HostedSlot::numKnobs))
        return;

    auto& side = *sides[(size_t) sideIdx];
    const auto pid = splitmix::params::knobId (layer == splitmix::amp, knobIndex + 1);
    const auto ids = splitmix::params::allIdsInOrder();
    const int pos = ids.indexOf (pid);
    const float v = juce::jlimit (0.0f, 1.0f, normalizedValue);
    if (pos >= 0 && pos < (int) side.params.size())
        side.params[(size_t) pos] = v * 100.0f;

    auto& arr = layer == splitmix::amp ? side.atomicParams.ampKnob : side.atomicParams.roomKnob;
    arr[(size_t) knobIndex].store (v * 100.0f, std::memory_order_relaxed);
    rebuildRecord();
}

void SplitMixProcessor::setExtraOutputOn (int layer, bool shouldBeOn)
{
    if (! juce::isPositiveAndBelow (layer, splitmix::numLayers) || isExtraOutputOn (layer) == shouldBeOn)
        return;

    // The switches live in these atomics only. getStateInformation writes them into the saved copy.
    extraOutputOn[(size_t) layer].store (shouldBeOn, std::memory_order_relaxed);
    // Tell the DAW that the project has changed, so it offers to save.
    updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
}


juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SplitMixProcessor();
}
