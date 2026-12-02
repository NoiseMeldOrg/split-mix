#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "StateReader.h"

namespace
{
const juce::Identifier stateTag { "SplitMix" };
const juce::Identifier stateVersionKey { "stateVersion" };
const juce::Identifier pluginVersionKey { "pluginVersion" };

namespace id = splitmix::params::id;

// The extra output switches, as properties of the saved state.
const juce::Identifier extraOutputKeys[] { "extraOutClean", "extraOutAmp", "extraOutRoom" };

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
      state (*this, nullptr, stateTag, splitmix::params::createLayout())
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
    return e;
}

void SplitMixProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, getMainBusNumInputChannels(), getMainBusNumOutputChannels(), readParams());

    // The only delay is the amp's rate conversion (none at 48 kHz). Set here, never while sound plays.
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

    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void SplitMixProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (stateTag.toString()))
        return;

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
