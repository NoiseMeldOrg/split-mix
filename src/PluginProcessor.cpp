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

// The slots in the saved state (phase 4).
const juce::Identifier slotTag { "SLOT" }, cabFileTag { "CABFILE" }, linkTag { "LINK" }, pluginTag { "PLUGIN" },
                       layerKey { "layer" }, sourceKey { "source" }, partKey { "part" }, statePartKey { "statePart" },
                       nameKey { "name" }, cabKeepKey { "cabKeep" }, knobKey { "knob" }, paramKey { "param" };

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

int layerOfIndex (int i) { return i == 0 ? splitmix::amp : splitmix::room; }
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
      ampSlot ("Amp", true, *pluginList),
      roomSlot ("Room", false, *pluginList)
{
    bypass = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (id::bypass));
    jassert (bypass != nullptr);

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
    raws.roomHears = raw (id::roomHears);
    raws.roomFilter = raw (id::roomFilter);
    raws.roomStretch = raw (id::roomStretch);

    // The slots: the engine calls them on the audio thread for the user's plugins.
    for (int i = 0; i < 2; ++i)
    {
        auto& slot = i == 0 ? ampSlot : roomSlot;
        std::array<juce::RangedAudioParameter*, splitmix::host::HostedSlot::numKnobs> knobs {};
        for (int k = 0; k < splitmix::host::HostedSlot::numKnobs; ++k)
            knobs[(size_t) k] = state.getParameter (splitmix::params::knobId (i == 0, k + 1));
        slot.setKnobs (knobs);
        slot.onChange = [this, &slot]
        {
            if (slot.getStatus() == splitmix::host::HostedSlot::Status::failed && slot.getError().isNotEmpty())
                message (slot.getError());
            slotChanged();
        };
    }
    ampSlot.onCurve = [this] (splitmix::AmpCurve curve) { engine.setPluginCurve (std::move (curve)); };
    ampSlot.onSettingsChanged = roomSlot.onSettingsChanged = [this] { markProjectChanged(); };
    engine.setExternal (splitmix::amp, &ampSlot);
    engine.setExternal (splitmix::room, &roomSlot);

    rebuildRecord();
    startTimerHz (10);
}

SplitMixProcessor::~SplitMixProcessor()
{
    alive->store (false);
    stopTimer();
    fileReader.removeAllJobs (true, 20000);
    closePluginWindows();
    engine.setExternal (splitmix::amp, nullptr);
    engine.setExternal (splitmix::room, nullptr);
}

splitmix::EngineParams SplitMixProcessor::readParams() const noexcept
{
    const auto get = [] (const std::atomic<float>* p) { return p->load (std::memory_order_relaxed); };
    const auto on = [&] (const std::atomic<float>* p) { return get (p) >= 0.5f; };
    const auto index = [&] (const std::atomic<float>* p) { return juce::roundToInt (get (p)); };

    splitmix::EngineParams e;
    for (size_t k = 0; k < 3; ++k)
    {
        e.level[k] = get (raws.level[k]) / 100.0f;
        e.mute[k]  = on (raws.mute[k]);
        e.solo[k]  = on (raws.solo[k]);
        e.pan[k]   = get (raws.pan[k]) / 100.0f;
        e.width[k] = get (raws.width[k]) / 100.0f;
    }
    e.inputDb = get (raws.input);
    e.outputDb = get (raws.output);
    e.levelMatch = on (raws.levelMatch);
    e.bypass = on (raws.bypass);
    e.ampOn = on (raws.ampOn);
    e.roomOn = on (raws.roomOn);
    e.ampFilter = get (raws.ampFilter);
    e.driveDb = get (raws.drive);
    e.ampTone = get (raws.ampTone) / 100.0f;
    e.cab = index (raws.cab);
    e.ampFlip = on (raws.ampFlip);
    e.ampStereo = on (raws.ampStereo);
    e.ampVoice = index (raws.ampModel);
    e.roomSize = get (raws.roomSize) / 100.0f;
    e.roomDistanceMs = get (raws.roomDistance);
    e.roomTone = get (raws.roomTone) / 100.0f;
    e.roomFlip = on (raws.roomFlip);
    e.roomVoice = index (raws.roomModel);
    e.roomHearsClean = index (raws.roomHears) == 1;
    e.roomFilter = get (raws.roomFilter);
    e.roomStretch = get (raws.roomStretch) / 100.0f;

    // The slots: a slot with nothing playing (empty, missing, not loaded) acts as switched off.
    e.ampSource = (splitmix::Source) engineSource[0].load (std::memory_order_relaxed);
    e.roomSource = (splitmix::Source) engineSource[1].load (std::memory_order_relaxed);
    e.ampOn = e.ampOn && slotPlays[0].load (std::memory_order_relaxed);
    e.roomOn = e.roomOn && slotPlays[1].load (std::memory_order_relaxed);
    e.ampPluginLatency = ampSlot.getActiveLatency();
    e.roomPluginLatency = roomSlot.getActiveLatency();
    e.cabFileLoaded = cabFileReady.load (std::memory_order_relaxed);
    return e;
}

void SplitMixProcessor::prepareToPlay (double sampleRate, int)
{
    // The user's plugins first, so the engine lines up to their delays.
    ampSlot.prepare (sampleRate, isNonRealtime());
    roomSlot.prepare (sampleRate, isNonRealtime());

    engine.prepare (sampleRate, getMainBusNumInputChannels(), getMainBusNumOutputChannels(), readParams());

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

    // The DAW's position, for the user's plugins (a delay synced to the tempo, say).
    if (auto* head = getPlayHead())
    {
        const auto position = head->getPosition();
        ampSlot.setBlockPosition (position);
        roomSlot.setBlockPosition (position);
    }

    engine.process (mainIn.getArrayOfReadPointers(), mainOut.getArrayOfWritePointers(), extra,
                    buffer.getNumSamples(), readParams());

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

    // The slots: the record, plus each plugin's own settings, read now.
    juce::Array<juce::MemoryBlock> parts;
    {
        const juce::ScopedLock sl (recordLock);
        if (slotsRecord != nullptr)
            for (auto* child : slotsRecord->getChildIterator())
                xml->addChildElement (new juce::XmlElement (*child));
        parts = recordParts;
    }
    for (auto* slotXml : xml->getChildWithTagNameIterator (slotTag.toString()))
        if (slotXml->getStringAttribute (sourceKey.toString()) == "plugin" && ! slotXml->hasAttribute (statePartKey.toString()))
        {
            auto& slot = slotXml->getStringAttribute (layerKey.toString()) == "room" ? roomSlot : ampSlot;
            slotXml->setAttribute (statePartKey.toString(), parts.size());
            parts.add (slot.getStateForProject());
        }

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

    const auto count = in.readInt();
    for (int i = 0; parts != nullptr && i < count && ! in.isExhausted(); ++i)
    {
        const auto size = in.readInt();
        juce::MemoryBlock part;
        if (size > 0 && size <= in.getNumBytesRemaining())
            in.readIntoMemoryBlock (part, size);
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

    // The slots are not parameters: they come out before the parameters are read.
    auto slots = std::make_unique<juce::XmlElement> ("SLOTS");
    for (auto* child = xml->getFirstChildElement(); child != nullptr;)
    {
        auto* next = child->getNextElement();
        if (child->hasTagName (slotTag.toString()) || child->hasTagName (cabFileTag.toString()))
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

    // An older project lacks the parameters added since (Room filter, phase 3b) and may hold ones
    // that are gone (phase 1's "amp_low_cut"). The gone ones are dropped. A missing one, or one
    // with no readable value, loads at its default: JUCE would otherwise keep whatever this copy
    // of the plugin had before the project loaded.
    static const juce::Identifier paramTag { "PARAM" }, idKey { "id" }, valueKey { "value" };
    const auto known = splitmix::params::allIdsInOrder();
    for (int i = tree.getNumChildren(); --i >= 0;)
    {
        const auto child = tree.getChild (i);
        if (child.hasType (paramTag) && ! known.contains (child.getProperty (idKey).toString()))
            tree.removeChild (i, nullptr);
    }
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
            if (auto* p = state.getParameter (paramId))
                child.setProperty (valueKey, p->convertFrom0to1 (p->getDefaultValue()), nullptr);
    }

    state.replaceState (tree);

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
        restorePending = true;
    }
    std::shared_ptr<juce::XmlElement> shared (slots.release());
    juce::MessageManager::callAsync ([this, a = alive, shared, parts]
    {
        if (a->load())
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

void SplitMixProcessor::updateEngineSlots()
{
    for (int i = 0; i < 2; ++i)
    {
        const auto source = sources[(size_t) i];
        const auto& slot = i == 0 ? ampSlot : roomSlot;
        const bool plays = source == splitmix::Source::builtIn
                        || (source == splitmix::Source::plugin && slot.isPlaying())
                        || (source == splitmix::Source::file && (i == 0 ? files[0].capture != nullptr : files[1].impulse != nullptr));
        engineSource[(size_t) i].store ((int) source);
        slotPlays[(size_t) i].store (plays);
    }
    cabFileReady.store (cabFile.impulse != nullptr);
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
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void SplitMixProcessor::rebuildRecord()
{
    auto record = std::make_unique<juce::XmlElement> ("SLOTS");
    juce::Array<juce::MemoryBlock> parts;

    for (int i = 0; i < 2; ++i)
    {
        const auto source = sources[(size_t) i];
        auto* e = record->createNewChildElement (slotTag.toString());
        e->setAttribute (layerKey.toString(), i == 0 ? "amp" : "room");
        e->setAttribute (sourceKey.toString(), sourceName (source));

        if (source == splitmix::Source::plugin)
        {
            const auto& slot = i == 0 ? ampSlot : roomSlot;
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
        else if (source == splitmix::Source::file && files[(size_t) i].packed.getSize() > 0)
        {
            e->setAttribute (nameKey.toString(), files[(size_t) i].name);
            e->setAttribute (partKey.toString(), parts.size());
            parts.add (files[(size_t) i].packed);
        }

        if (i == 0 && cabKeep >= 0.0f)
            e->setAttribute (cabKeepKey.toString(), cabKeep);
    }

    if (cabFile.packed.getSize() > 0)
    {
        auto* c = record->createNewChildElement (cabFileTag.toString());
        c->setAttribute (nameKey.toString(), cabFile.name);
        c->setAttribute (partKey.toString(), parts.size());
        parts.add (cabFile.packed);
    }

    const juce::ScopedLock sl (recordLock);
    if (restorePending)
        return;   // a project's slots are still to be restored: its record stays
    slotsRecord = std::move (record);
    recordParts = std::move (parts);
}

void SplitMixProcessor::restoreSlots (const juce::XmlElement& slots, const juce::Array<juce::MemoryBlock>& parts)
{
    {
        const juce::ScopedLock sl (recordLock);
        restorePending = false;
    }
    for (int k = 0; k < 3; ++k)
        dropFileReads (k);

    const auto partAt = [&parts] (const juce::XmlElement& e, const juce::Identifier& key) -> juce::MemoryBlock
    {
        const auto index = e.getIntAttribute (key.toString(), -1);
        return juce::isPositiveAndBelow (index, parts.size()) ? parts.getReference (index) : juce::MemoryBlock();
    };

    for (int i = 0; i < 2; ++i)
    {
        const auto layer = layerOfIndex (i);
        auto& slot = i == 0 ? ampSlot : roomSlot;
        const juce::XmlElement* e = nullptr;
        for (auto* s : slots.getChildWithTagNameIterator (slotTag.toString()))
            if (s->getStringAttribute (layerKey.toString()) == (i == 0 ? "amp" : "room"))
                e = s;

        // An older project, or a slot it did not save: built in.
        const auto source = e != nullptr ? sourceFrom (e->getStringAttribute (sourceKey.toString())) : splitmix::Source::builtIn;
        if (i == 0)
            cabKeep = e != nullptr ? (float) e->getDoubleAttribute (cabKeepKey.toString(), -1.0) : -1.0f;

        if (source != splitmix::Source::plugin)
            slot.unload();
        if (source != splitmix::Source::file)
        {
            files[(size_t) i] = {};
            if (i == 0) engine.setUserCapture (nullptr); else engine.setUserRoom (nullptr);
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
            sources[(size_t) i] = splitmix::Source::plugin;
            if (! slot.applyState (description, settings, links))
            {
                if (i == 0)
                    engine.setPluginCurve ({});   // the old plugin's curve is not this one's
                slot.load (description, settings, links, true);
            }
        }
        else if (source == splitmix::Source::file && e != nullptr)
        {
            // Read here, at once, so the project sounds right from its first block.
            auto& f = files[(size_t) i];
            f = {};
            f.name = e->getStringAttribute (nameKey.toString());
            f.packed = partAt (*e, partKey);
            const auto raw = unpack (f.packed);
            juce::String problem;
            if (i == 0)
                f.capture = splitmix::user::readCapture (raw, f.name, problem);
            else
                f.impulse = splitmix::user::readImpulse (raw, f.name, true, problem);
            f.problem = problem;
            if (i == 0) engine.setUserCapture (f.capture); else engine.setUserRoom (f.impulse);
            sources[(size_t) i] = splitmix::Source::file;
            if (problem.isNotEmpty())
                message (f.name + ": " + problem);
        }
        else
        {
            sources[(size_t) i] = source;
        }
        juce::ignoreUnused (layer);
    }

    cabFile = {};
    if (auto* c = slots.getChildByName (cabFileTag.toString()))
    {
        cabFile.name = c->getStringAttribute (nameKey.toString());
        cabFile.packed = partAt (*c, partKey);
        juce::String problem;
        cabFile.impulse = splitmix::user::readImpulse (unpack (cabFile.packed), cabFile.name, false, problem);
        cabFile.problem = problem;
    }
    engine.setUserCab (cabFile.impulse);

    slotChanged();
}

splitmix::host::Slots::Info SplitMixProcessor::getSlotInfo (int layer) const
{
    const auto i = (size_t) slotIndex (layer);
    Info info;
    info.source = sources[i];
    info.loadingFile = files[i].reading;

    switch (info.source)
    {
        case splitmix::Source::builtIn:
            info.status = Status::playing;
            break;

        case splitmix::Source::plugin:
        {
            const auto& slot = slotFor (layer);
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
            const auto& f = files[i];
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
    auto* cab = state.getParameter (id::ampCab);
    if (cabKeep < 0.0f)
        cabKeep = cab->convertFrom0to1 (cab->getValue());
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
    if (cabKeep < 0.0f)
        return;
    auto* cab = state.getParameter (id::ampCab);
    cab->beginChangeGesture();
    cab->setValueNotifyingHost (cab->convertTo0to1 (cabKeep));
    cab->endChangeGesture();
    cabKeep = -1.0f;
}

void SplitMixProcessor::dropFileReads (int which)
{
    ++fileRequests[(size_t) which];
    (which == 2 ? cabFile : files[(size_t) which]).reading = false;
}

void SplitMixProcessor::useBuiltIn (int layer)
{
    const auto i = (size_t) slotIndex (layer);
    dropFileReads ((int) i);
    if (sources[i] == splitmix::Source::plugin)
    {
        slotFor (layer).unload();
        if (layer == splitmix::amp)
            cabBackFromPlugin();
    }
    if (sources[i] == splitmix::Source::file)
    {
        files[i] = {};
        if (layer == splitmix::amp) engine.setUserCapture (nullptr); else engine.setUserRoom (nullptr);
    }
    sources[i] = splitmix::Source::builtIn;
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

    const auto i = (size_t) slotIndex (layer);
    dropFileReads ((int) i);
    if (layer == splitmix::amp && sources[i] != splitmix::Source::plugin)
        cabOffForPlugin();
    if (sources[i] == splitmix::Source::file)
    {
        files[i] = {};
        if (layer == splitmix::amp) engine.setUserCapture (nullptr); else engine.setUserRoom (nullptr);
    }
    sources[i] = splitmix::Source::plugin;
    if (layer == splitmix::amp)
        engine.setPluginCurve ({});   // the new plugin is measured; until then, the slow catch-up
    slotFor (layer).load (description);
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
    const auto which = cab ? 2 : slotIndex (layer);
    const auto request = ++fileRequests[(size_t) which];
    auto& target = cab ? cabFile : files[(size_t) which];
    target.reading = true;
    ++filesReading;
    ++slotChanges;

    fileReader.addJob ([this, a = alive, layer, file, cab, which, request]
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

        juce::MessageManager::callAsync ([this, a, layer, cab, name, capture, impulse, problem, size, which, request,
                                          packed = std::move (compressed)]() mutable
        {
            if (! a->load())
                return;
            --filesReading;
            if (request != fileRequests[(size_t) which])
            {
                slotChanged();   // a later choice won: this read is dropped
                return;
            }
            (cab ? cabFile : files[(size_t) slotIndex (layer)]).reading = false;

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
                setCabFile (impulse, name, std::move (packed));
            else
                setFile (layer, capture, impulse, name, std::move (packed));
        });
    });
}

void SplitMixProcessor::setFile (int layer, std::shared_ptr<const splitmix::UserCapture> capture,
                                 std::shared_ptr<const splitmix::UserImpulse> impulse,
                                 const juce::String& name, juce::MemoryBlock packed)
{
    const auto i = (size_t) slotIndex (layer);
    if (sources[i] == splitmix::Source::plugin)
    {
        slotFor (layer).unload();
        if (layer == splitmix::amp)
            cabBackFromPlugin();
    }

    auto& f = files[i];
    f.capture = std::move (capture);
    f.impulse = std::move (impulse);
    f.name = name;
    f.packed = std::move (packed);
    f.problem.clear();
    if (layer == splitmix::amp) engine.setUserCapture (f.capture); else engine.setUserRoom (f.impulse);
    sources[i] = splitmix::Source::file;
    slotChanged();
    markProjectChanged();
}

void SplitMixProcessor::setCabFile (std::shared_ptr<const splitmix::UserImpulse> impulse, const juce::String& name, juce::MemoryBlock packed)
{
    cabFile.impulse = std::move (impulse);
    cabFile.name = name;
    cabFile.packed = std::move (packed);
    cabFile.problem.clear();
    engine.setUserCab (cabFile.impulse);
    updateEngineSlots();

    // Loading a cab file chooses it: Cab "Your cab file".
    auto* cab = state.getParameter (id::ampCab);
    cab->beginChangeGesture();
    cab->setValueNotifyingHost (cab->convertTo0to1 (4.0f));
    cab->endChangeGesture();
    cabKeep = -1.0f;
    slotChanged();
    markProjectChanged();
}

juce::String SplitMixProcessor::getCabFileName() const
{
    return cabFile.impulse != nullptr ? cabFile.name : juce::String();
}

void SplitMixProcessor::removeFromSlot (int layer)
{
    const auto i = (size_t) slotIndex (layer);
    dropFileReads ((int) i);
    if (sources[i] == splitmix::Source::plugin)
    {
        slotFor (layer).unload();
        if (layer == splitmix::amp)
            cabBackFromPlugin();
    }
    files[i] = {};
    if (layer == splitmix::amp) engine.setUserCapture (nullptr); else engine.setUserRoom (nullptr);
    sources[i] = splitmix::Source::nothing;
    slotChanged();
    markProjectChanged();
}

void SplitMixProcessor::openPluginWindow (int layer)
{
    if (sources[(size_t) slotIndex (layer)] == splitmix::Source::plugin)
        slotFor (layer).openWindow();
}

void SplitMixProcessor::closePluginWindows()
{
    ampSlot.closeWindow();
    roomSlot.closeWindow();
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
void SplitMixProcessor::clearLink (int layer, int knob)     { slotFor (layer).clearLink (knob); slotChanged(); markProjectChanged(); }

double SplitMixProcessor::getTailLengthSeconds() const
{
    // Called from any thread: only the slots' atomics are read, never `sources`.
    auto tail = 3.0;
    if (roomSlot.isPlaying())
        tail = juce::jmax (tail, roomSlot.getTailSeconds());
    if (ampSlot.isPlaying())
        tail += ampSlot.getTailSeconds();
    return juce::jmin (tail, 60.0);
}

void SplitMixProcessor::timerCallback()
{
    // A loaded plugin changed its delay: the engine lined up to it, so the DAW is told.
    const auto latency = engine.getLatencySamples();
    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

void SplitMixProcessor::setExtraOutputOn (int layer, bool shouldBeOn)
{
    if (! juce::isPositiveAndBelow (layer, splitmix::numLayers) || isExtraOutputOn (layer) == shouldBeOn)
        return;

    // The switches live in these atomics only. getStateInformation writes them into the saved copy.
    extraOutputOn[(size_t) layer].store (shouldBeOn, std::memory_order_relaxed);
    // Tell the DAW that the project has changed, so it offers to save.
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}


juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SplitMixProcessor();
}
