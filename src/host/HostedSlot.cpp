#include "HostedSlot.h"
#include "PluginWindow.h"

#include <cmath>
#include <random>

#if JUCE_MAC
 #include <AudioToolbox/AudioToolbox.h>
#endif

namespace splitmix::host
{
namespace
{
constexpr float linkTolerance = 0.0015f;              // above the DAW knob's own step (0.1 of 100)
constexpr juce::uint32 cacheAfterMs = 500;            // the settings are read again after a quiet moment
constexpr juce::uint32 remeasureAfterMs = 1500;       // the curve is measured again after the controls stop
constexpr juce::uint32 measureLimitMs = 10000;        // a plugin slower than this is not measured

juce::String parameterIdOf (juce::AudioProcessorParameter& p)
{
    if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*> (&p))
        return hosted->getParameterID();
    return juce::String (p.getParameterIndex());
}

// Main buses only: stereo in and out, or the nearest the plugin takes.
void chooseLayout (juce::AudioPluginInstance& p)
{
    p.disableNonMainBuses();
    using Set = juce::AudioChannelSet;
    const std::pair<Set, Set> tries[] { { Set::stereo(), Set::stereo() }, { Set::mono(), Set::stereo() },
                                        { Set::mono(), Set::mono() }, { Set::stereo(), Set::mono() } };
    for (const auto& [in, out] : tries)
    {
        auto layout = p.getBusesLayout();
        if (layout.inputBuses.isEmpty() || layout.outputBuses.isEmpty())
            return;
        layout.inputBuses.getReference (0) = in;
        layout.outputBuses.getReference (0) = out;
        if (p.checkBusesLayoutSupported (layout) && p.setBusesLayout (layout))
            return;
    }
}
} // namespace

//==============================================================================
// A plugin as the audio thread uses it, with what it needs to run with no memory taken.
struct HostedSlot::Live
{
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    int ins = 0, outs = 0, latency = 0;
    std::atomic<bool> prepared { false };

    // Per DAW knob: the linked control (nullptr when none) and the value last sent to it.
    std::array<std::atomic<juce::AudioProcessorParameter*>, numKnobs> targets {};
    std::array<std::atomic<float>, numKnobs> lastSent {};

   #if JUCE_MAC
    // An Audio Unit's controls are set straight on the unit: JUCE's own setter takes a lock.
    AudioUnit au = nullptr;
    std::array<std::atomic<juce::uint32>, numKnobs> auId {};
    std::array<std::atomic<float>, numKnobs> auMin {}, auMax {};   // written before the target
   #endif
};

// The DAW's position, as the plugin sees it: this block's, moved on by the chunk's offset.
class HostedSlot::PlayHead final : public juce::AudioPlayHead
{
public:
    juce::Optional<PositionInfo> getPosition() const override
    {
        if (! block.hasValue())
            return {};
        auto p = *block;
        if (offset > 0 && rate > 0.0)
        {
            const auto seconds = offset / rate;
            if (const auto t = p.getTimeInSamples()) p.setTimeInSamples (*t + offset);
            if (const auto t = p.getTimeInSeconds()) p.setTimeInSeconds (*t + seconds);
            if (const auto ppq = p.getPpqPosition())
                if (const auto bpm = p.getBpm())
                    p.setPpqPosition (*ppq + seconds * *bpm / 60.0);
        }
        return p;
    }

    juce::Optional<PositionInfo> block;
    int offset = 0;
    double rate = 48000.0;
};

// Measures the amp plugin's level curve on a second copy of it, away from the audio thread.
class HostedSlot::Measurer final : public juce::Thread
{
public:
    Measurer (juce::AudioPluginInstance& p, double r, std::function<void (AmpCurve, bool)> done)
        : juce::Thread ("Split Mix level curve"), plugin (p), rate (r), onDone (std::move (done)) {}

    ~Measurer() override { stopThread (measureLimitMs + 5000); }

    void run() override
    {
        const auto started = juce::Time::getMillisecondCounter();
        const auto ins = plugin.getTotalNumInputChannels();
        const auto outs = plugin.getTotalNumOutputChannels();
        const auto channels = juce::jmax (2, juce::jmax (ins, outs));
        juce::AudioBuffer<float> buffer (channels, blockSize);
        juce::MidiBuffer midi;

        // The plugin as the amp slot runs it: the same sound on both inputs, both outputs summed.
        const AmpRunner run = [&] (float* io, int n)
        {
            for (int pos = 0; pos < n; pos += blockSize)
            {
                const auto len = juce::jmin (blockSize, n - pos);
                buffer.clear();
                for (int ch = 0; ch < juce::jmin (ins, 2); ++ch)
                    buffer.copyFrom (ch, 0, io + pos, len);
                juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), channels, len);
                midi.clear();
                plugin.processBlock (view, midi);
                for (int i = 0; i < len; ++i)
                {
                    const auto y = outs >= 2 ? 0.5f * (view.getSample (0, i) + view.getSample (1, i)) : view.getSample (0, i);
                    io[pos + i] = std::isfinite (y) ? y : 0.0f;
                }
            }
        };

        CurveMeasure how;
        how.rate = rate;
        how.latency = juce::jmax (0, plugin.getLatencySamples());
        how.warmUpSeconds = 0.15f;
        how.shouldStop = [this, started]
        {
            return threadShouldExit() || juce::Time::getMillisecondCounter() - started > measureLimitMs;
        };

        // A second of quiet noise first, for a plugin that sets itself up on its first sounds.
        {
            std::vector<float> warm ((size_t) rate);
            std::mt19937 rng (7);
            std::normal_distribution<float> normal (0.0f, 0.05f);
            for (auto& s : warm) s = normal (rng);
            run (warm.data(), (int) warm.size());
        }

        auto curve = measureCurve (run, how);
        const bool ok = ! curve.isEmpty() && ! how.shouldStop();
        onDone (std::move (curve), ok);
    }

private:
    juce::AudioPluginInstance& plugin;
    const double rate;
    std::function<void (AmpCurve, bool)> onDone;
};

//==============================================================================
HostedSlot::HostedSlot (const juce::String& t, bool measure, PluginList& list)
    : title (t), measures (measure), pluginList (list), alive (std::make_shared<std::atomic<bool>> (true)),
      playHead (std::make_unique<PlayHead>())
{
    for (int k = 0; k < numKnobs; ++k)
    {
        linkIndex[(size_t) k].store (-1);
        fromPlugin[(size_t) k].store (0.0f);
        fromPluginNew[(size_t) k].store (false);
    }
    startTimerHz (30);
}

HostedSlot::~HostedSlot()
{
    alive->store (false);
    stopTimer();
    onChange = nullptr;
    onCurve = nullptr;
    onSettingsChanged = nullptr;
    window.reset();
    measurer.reset();          // waits for it
    measureCopy.reset();
    current.store (nullptr);

    const auto destroy = [this] (Live& l)
    {
        if (l.plugin != nullptr)
        {
            l.plugin->removeListener (this);
            l.plugin->releaseResources();
            l.plugin.reset();
        }
    };
    for (auto& r : retired)
        destroy (*r);
    if (owned != nullptr)
        destroy (*owned);
}

void HostedSlot::setKnobs (const std::array<juce::RangedAudioParameter*, numKnobs>& k)
{
    knobs = k;
}

juce::AudioPluginInstance* HostedSlot::getInstance() const noexcept
{
    return owned != nullptr ? owned->plugin.get() : nullptr;
}

double HostedSlot::getLatencyMs() const
{
    return owned != nullptr && rate > 0.0 ? 1000.0 * owned->latency / rate : 0.0;
}

void HostedSlot::changed()
{
    if (onChange)
        onChange();
}

void HostedSlot::setStatus (Status s, const juce::String& message)
{
    status.store (s);
    error = message;
    changed();
}

//==============================================================================
void HostedSlot::prepare (double sampleRate, bool nonRealtime)
{
    rate = sampleRate;
    offline = nonRealtime;
    playHead->rate = sampleRate;

    if (owned == nullptr || owned->plugin == nullptr)
        return;

    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        prepareLive (*owned);   // the DAW's sound is stopped while Split Mix prepares
        activeLatency.store (owned->latency);
        return;
    }

    // A hosted VST3 must be prepared on the message thread: silent until then.
    owned->prepared.store (false);
    juce::MessageManager::callAsync ([this, a = alive]
    {
        if (! a->load() || owned == nullptr)
            return;
        swapOutAndWait (*owned);
        prepareLive (*owned);
        current.store (owned.get());
        activeLatency.store (owned->latency);
        changed();
    });
}

void HostedSlot::release() {}

void HostedSlot::prepareLive (Live& l)
{
    l.prepared.store (false);
    if (rate <= 0.0 || l.plugin == nullptr)
        return;

    auto& p = *l.plugin;
    p.setNonRealtime (offline);
    p.setProcessingPrecision (juce::AudioProcessor::singlePrecision);
    p.prepareToPlay (rate, blockSize);
    l.ins = p.getTotalNumInputChannels();
    l.outs = p.getTotalNumOutputChannels();
    l.buffer.setSize (juce::jmax (2, juce::jmax (l.ins, l.outs)), blockSize, false, true, false);
    l.midi.ensureSize (512);
    l.latency = juce::jmax (0, p.getLatencySamples());
    tailSeconds.store (juce::jmax (0.0, p.getTailLengthSeconds()));
    l.prepared.store (true);
}

void HostedSlot::install (std::unique_ptr<Live> next)
{
    current.store (next.get());
    activeLatency.store (next != nullptr ? next->latency : 0);
    if (owned != nullptr)
        retired.push_back (std::move (owned));
    owned = std::move (next);
    sweepRetired();
}

void HostedSlot::swapOutAndWait (Live& l)
{
    if (current.load() == &l)
        current.store (nullptr);
    // One audio block at most; the slot is silent meanwhile.
    for (int i = 0; i < 500 && inUse.load() == &l; ++i)
        juce::Thread::sleep (1);
}

void HostedSlot::sweepRetired()
{
    for (auto it = retired.begin(); it != retired.end();)
    {
        if (inUse.load() == it->get())
        {
            ++it;
            continue;
        }
        if (auto& p = (*it)->plugin; p != nullptr)
        {
            p->removeListener (this);
            p->releaseResources();
            p.reset();
        }
        it = retired.erase (it);
    }
}

//==============================================================================
juce::File HostedSlot::pedalFile() const
{
    return pluginList.getListFile().getSiblingFile ("Split Mix loading.txt");
}

bool HostedSlot::pedalHas (const juce::String& id) const
{
    juce::StringArray lines;
    lines.addLines (pedalFile().loadFileAsString());
    return lines.contains (id);
}

void HostedSlot::pedalSet (const juce::String& id, bool on) const
{
    // A plugin that crashes the DAW while it loads leaves its line here. The next project load
    // then shows it as "It did not load" instead of crashing again.
    const auto file = pedalFile();
    juce::StringArray lines;
    lines.addLines (file.loadFileAsString());
    lines.removeEmptyStrings();
    lines.removeString (id);
    if (on)
        lines.add (id);
    file.getParentDirectory().createDirectory();
    file.replaceWithText (lines.joinIntoString ("\n"));
}

void HostedSlot::load (const juce::PluginDescription& wanted, const juce::MemoryBlock& savedState,
                       const std::array<Link, numKnobs>& savedLinks, bool fromProject)
{
    closeWindow();
    linking.store (-1);
    const auto generation = ++loadGeneration;

    {
        const juce::ScopedLock sl (cacheLock);
        projectState = savedState;
        cachedState.reset();
    }
    links = savedLinks;
    for (auto& i : linkIndex)
        i.store (-1);

    install (nullptr);   // the old plugin goes once the audio thread lets go
    if (! measuring.load())
        measureCopy.reset();

    const auto found = pluginList.find (wanted);
    description = found.has_value() ? *found : wanted;
    if (! found.has_value())
    {
        setStatus (Status::missing, "This computer does not have " + wanted.name + ". Tap the name to choose another.");
        return;
    }

    const auto id = description.createIdentifierString();
    if (fromProject && pedalHas (id))
    {
        pedalSet (id, false);
        setStatus (Status::failed, description.name + " stopped your DAW the last time it loaded, so Split Mix did not load it again. Tap the name to try once more.");
        return;
    }

    auto* format = pluginList.formatFor (description);
    if (format == nullptr)
    {
        setStatus (Status::failed, "Split Mix cannot load this kind of plugin.");
        return;
    }

    setStatus (Status::loading);
    pedalSet (id, true);

    const auto startRate = rate > 0.0 ? rate : 48000.0;
    if (format->requiresUnblockedMessageThreadDuringCreation (description) || ! juce::MessageManager::existsAndIsCurrentThread())
    {
        pluginList.getFormats().createPluginInstanceAsync (description, startRate, blockSize,
            [this, a = alive, generation, fromProject] (std::unique_ptr<juce::AudioPluginInstance> p, const juce::String& e)
            {
                if (a->load())
                {
                    finishLoad (std::move (p), e, generation);
                    if (! fromProject && status == Status::playing)
                        pluginList.noteUsed (title == "Amp" ? 0 : 1, description);
                }
            });
        return;
    }

    juce::String loadError;
    auto instance = pluginList.getFormats().createPluginInstance (description, startRate, blockSize, loadError);
    finishLoad (std::move (instance), loadError, generation);
    if (! fromProject && status == Status::playing)
        pluginList.noteUsed (title == "Amp" ? 0 : 1, description);
}

void HostedSlot::finishLoad (std::unique_ptr<juce::AudioPluginInstance> p, const juce::String& loadError, int generation)
{
    pedalSet (description.createIdentifierString(), false);
    if (generation != loadGeneration)
        return;   // a newer load started meanwhile

    if (p == nullptr)
    {
        setStatus (Status::failed, loadError.isNotEmpty() ? loadError : description.name + " did not start.");
        return;
    }

    auto live = std::make_unique<Live>();
    chooseLayout (*p);

    // A MIDI effect, or anything else that takes no sound in or gives none out, cannot play here.
    if (p->getTotalNumInputChannels() == 0 || p->getTotalNumOutputChannels() == 0)
    {
        setStatus (Status::failed, description.name + " takes no sound in, so it cannot play in a slot. Choose an effect.");
        return;
    }
    p->setPlayHead (playHead.get());
    juce::MemoryBlock saved;
    {
        const juce::ScopedLock sl (cacheLock);
        saved = projectState;
    }
    if (saved.getSize() > 0)
        p->setStateInformation (saved.getData(), (int) saved.getSize());
    p->addListener (this);
   #if JUCE_MAC
    if (auto* client = p->getAudioUnitClient())
        live->au = client->getAudioUnitHandle();
   #endif
    live->plugin = std::move (p);
    for (auto& v : live->lastSent)
        v.store (-1.0f);

    prepareLive (*live);
    resolveLinks (*live);
    install (std::move (live));

    refreshCache();
    {
        const juce::ScopedLock sl (cacheLock);
        projectState.reset();
    }
    setStatus (Status::playing);

    if (measures)
    {
        measuredAt = 0;
        startMeasure();
    }
}

void HostedSlot::unload()
{
    closeWindow();
    linking.store (-1);
    ++loadGeneration;
    install (nullptr);
    if (! measuring.load())
        measureCopy.reset();
    description = {};
    links = {};
    for (auto& i : linkIndex)
        i.store (-1);
    {
        const juce::ScopedLock sl (cacheLock);
        projectState.reset();
        cachedState.reset();
    }
    setStatus (Status::empty);
}

bool HostedSlot::applyState (const juce::PluginDescription& wanted, const juce::MemoryBlock& savedState,
                             const std::array<Link, numKnobs>& savedLinks)
{
    if (status.load() != Status::playing || owned == nullptr || owned->plugin == nullptr
        || wanted.createIdentifierString() != description.createIdentifierString())
        return false;

    if (savedState.getSize() > 0)
        owned->plugin->setStateInformation (savedState.getData(), (int) savedState.getSize());
    links = savedLinks;
    resolveLinks (*owned);
    refreshCache();
    changed();
    if (measures)
        startMeasure();
    return true;
}

juce::MemoryBlock HostedSlot::getStateForProject()
{
    if (status.load() == Status::playing && juce::MessageManager::existsAndIsCurrentThread())
        refreshCache();

    const juce::ScopedLock sl (cacheLock);
    // Missing, failed or loading: what the project had, kept unchanged.
    return status.load() == Status::playing ? cachedState : projectState;
}

void HostedSlot::refreshCache()
{
    if (owned == nullptr || owned->plugin == nullptr)
        return;
    juce::MemoryBlock fresh;
    owned->plugin->getStateInformation (fresh);
    const juce::ScopedLock sl (cacheLock);
    cachedState = std::move (fresh);
    stateDirty.store (false);
}

//==============================================================================
void HostedSlot::resolveLinks (Live& l)
{
    for (int k = 0; k < numKnobs; ++k)
        resolveLink (l, k);
}

void HostedSlot::resolveLink (Live& l, int k)
{
    const auto ki = (size_t) k;
    l.targets[ki].store (nullptr);
    linkIndex[ki].store (-1);
    if (! links[ki].isLinked() || l.plugin == nullptr)
        return;

    for (auto* p : l.plugin->getParameters())
    {
        if (parameterIdOf (*p) != links[ki].paramId)
            continue;

       #if JUCE_MAC
        if (l.au != nullptr)
        {
            AudioUnitParameterInfo info {};
            UInt32 size = sizeof (info);
            const auto id = (AudioUnitParameterID) links[ki].paramId.getLargeIntValue();
            if (AudioUnitGetProperty (l.au, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &info, &size) == noErr)
            {
                l.auId[ki].store (id);
                l.auMin[ki].store (info.minValue);
                l.auMax[ki].store (info.maxValue);
            }
        }
       #endif

        // The DAW knob starts where the control is, so nothing jumps.
        const auto value = p->getValue();
        if (auto* knob = knobs[ki]; knob != nullptr && std::abs (knob->getValue() - value) > linkTolerance)
        {
            knob->beginChangeGesture();
            knob->setValueNotifyingHost (value);
            knob->endChangeGesture();
        }
        l.lastSent[ki].store (knobs[ki] != nullptr ? knobs[ki]->getValue() : value);
        linkIndex[ki].store (p->getParameterIndex());
        l.targets[ki].store (p);
        return;
    }
}

void HostedSlot::startLinking (int knob)
{
    if (! juce::isPositiveAndBelow (knob, numKnobs) || status != Status::playing)
        return;
    touchedByGesture.store (-1);
    touchedByValue.store (-1);
    linking.store (knob);
    changed();
}

void HostedSlot::cancelLinking()
{
    linking.store (-1);
    changed();
}

void HostedSlot::clearLink (int knob)
{
    if (! juce::isPositiveAndBelow (knob, numKnobs))
        return;
    links[(size_t) knob] = {};
    linkIndex[(size_t) knob].store (-1);
    if (owned != nullptr)
        owned->targets[(size_t) knob].store (nullptr);
    changed();
}

//==============================================================================
void HostedSlot::openWindow()
{
    if (owned == nullptr || owned->plugin == nullptr || status != Status::playing)
        return;
    if (window != nullptr)
    {
        window->toFront (true);
        return;
    }
    window = std::make_unique<PluginWindow> ("Split Mix, " + title + ": " + description.name, *owned->plugin,
                                             [this, a = alive]
                                             {
                                                 juce::MessageManager::callAsync ([this, a] { if (a->load()) closeWindow(); });
                                             });
    changed();
}

void HostedSlot::closeWindow()
{
    if (window == nullptr)
        return;
    window.reset();
    if (linking.load() >= 0)
        linking.store (-1);
    if (! measuring.load())
        measureCopy.reset();
    changed();
}

//==============================================================================
void HostedSlot::startMeasure()
{
    if (! measures || measuring.load() || owned == nullptr || owned->plugin == nullptr || status != Status::playing)
        return;

    if (pluginList.isNotMeasured (description))
    {
        if (onCurve)
            onCurve ({});
        return;
    }

    auto* format = pluginList.formatFor (description);
    const auto measureRate = rate > 0.0 ? rate : 48000.0;
    if (measureCopy == nullptr)
    {
        if (format == nullptr || format->requiresUnblockedMessageThreadDuringCreation (description))
        {
            // An AUv3 is made asynchronously, and a second copy of it is not worth the wait:
            // Level match catches up slowly instead.
            finishMeasure ({}, false, false);
            return;
        }
        juce::String e;
        measureCopy = pluginList.getFormats().createPluginInstance (description, measureRate, blockSize, e);
        if (measureCopy == nullptr)
        {
            finishMeasure ({}, false, false);
            return;
        }
        measureCopy->disableNonMainBuses();
        measureCopy->setBusesLayout (owned->plugin->getBusesLayout());
    }

    // The copy gets the live plugin's settings, then runs offline.
    juce::MemoryBlock settings;
    owned->plugin->getStateInformation (settings);
    measureCopy->releaseResources();
    if (settings.getSize() > 0)
        measureCopy->setStateInformation (settings.getData(), (int) settings.getSize());
    measureCopy->setNonRealtime (true);
    measureCopy->prepareToPlay (measureRate, blockSize);

    measuring.store (true);
    measuredAt = juce::Time::getMillisecondCounter();
    const auto generation = loadGeneration;
    measurer = std::make_unique<Measurer> (*measureCopy, measureRate,
        [this, a = alive, generation] (AmpCurve measured, bool ok)
        {
            juce::MessageManager::callAsync ([this, a, generation, curve = std::move (measured), ok]() mutable
            {
                if (a->load())
                    finishMeasure (std::move (curve), ok, generation != loadGeneration);
            });
        });
    measurer->startThread (juce::Thread::Priority::low);
}

void HostedSlot::finishMeasure (AmpCurve curve, bool ok, bool stale)
{
    measurer.reset();   // its thread has finished
    measuring.store (false);

    if (stale)
    {
        // The copy belongs to a plugin that was replaced meanwhile: measure the new one.
        measureCopy.reset();
        if (status == Status::playing)
            startMeasure();
        return;
    }

    if (! ok)
    {
        curve = {};
        if (status == Status::playing)
            pluginList.setNotMeasured (description);   // Level match catches up slowly for it
    }

    if (measureCopy != nullptr)
        measureCopy->releaseResources();
    if (window == nullptr)
        measureCopy.reset();   // kept only while the window is open, for measuring again

    if (status == Status::playing && onCurve)
        onCurve (std::move (curve));
}

//==============================================================================
void HostedSlot::audioProcessorParameterChanged (juce::AudioProcessor*, int index, float value)
{
    lastPluginChange.store (juce::Time::getMillisecondCounter());
    stateDirty.store (true);
    for (int k = 0; k < numKnobs; ++k)
        if (linkIndex[(size_t) k].load() == index)
        {
            fromPlugin[(size_t) k].store (value);
            fromPluginNew[(size_t) k].store (true);
        }
    if (linking.load() >= 0)
        touchedByValue.store (index);
}

void HostedSlot::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index)
{
    if (linking.load() >= 0)
        touchedByGesture.store (index);
}

void HostedSlot::audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&)
{
    lastPluginChange.store (juce::Time::getMillisecondCounter());
    stateDirty.store (true);
}

void HostedSlot::timerCallback()
{
    sweepRetired();

    auto* live = owned.get();
    if (live == nullptr || live->plugin == nullptr || status != Status::playing)
        return;

    // A new delay: the VST3 rules want the plugin stopped and started again to use it.
    if (live->prepared.load() && live->plugin->getLatencySamples() != live->latency)
    {
        swapOutAndWait (*live);
        prepareLive (*live);
        current.store (live);
        activeLatency.store (live->latency);
        changed();
    }
    tailSeconds.store (juce::jmax (0.0, live->plugin->getTailLengthSeconds()));

    // A control the user turned in the plugin's window moves its DAW knob, so the DAW can record it.
    for (int k = 0; k < numKnobs; ++k)
        if (fromPluginNew[(size_t) k].exchange (false))
            if (auto* knob = knobs[(size_t) k]; knob != nullptr && std::abs (knob->getValue() - fromPlugin[(size_t) k].load()) > linkTolerance)
            {
                knob->beginChangeGesture();
                knob->setValueNotifyingHost (fromPlugin[(size_t) k].load());
                knob->endChangeGesture();
            }

    // Link mode: the first control the user touches (a gesture first, else a value change).
    if (const auto k = linking.load(); k >= 0)
    {
        auto index = touchedByGesture.exchange (-1);
        if (index < 0)
            index = touchedByValue.exchange (-1);
        const auto params = live->plugin->getParameters();
        if (juce::isPositiveAndBelow (index, params.size()) && params[index]->isAutomatable())
        {
            auto* p = params[index];
            links[(size_t) k] = { parameterIdOf (*p), p->getName (60) };
            resolveLink (*live, k);
            linking.store (-1);
            changed();
            if (onSettingsChanged)
                onSettingsChanged();
        }
    }

    // The settings changed: read them again after a quiet moment, and measure the amp again
    // while its window is open.
    const auto now = juce::Time::getMillisecondCounter();
    const auto lastChange = lastPluginChange.load();
    if (stateDirty.load() && now - lastChange > cacheAfterMs)
    {
        refreshCache();
        if (onSettingsChanged)
            onSettingsChanged();
    }
    if (measures && window != nullptr && lastChange > measuredAt && now - lastChange > remeasureAfterMs && ! measuring.load())
        startMeasure();
}

//==============================================================================
void HostedSlot::setBlockPosition (const juce::Optional<juce::AudioPlayHead::PositionInfo>& position) noexcept
{
    playHead->block = position;
}

bool HostedSlot::process (juce::AudioBuffer<float>& io, int n, bool mono, int offset) noexcept
{
    // Mark the plugin in use, and check it is still the current one (see the class comment).
    Live* live = nullptr;
    do
    {
        live = current.load();
        inUse.store (live);
    } while (live != current.load());

    if (live == nullptr || ! live->prepared.load() || n > blockSize || live->plugin == nullptr)
    {
        inUse.store (nullptr);
        io.clear (0, n);
        return false;
    }

    auto& buffer = live->buffer;
    const auto channels = buffer.getNumChannels();
    for (int ch = 0; ch < channels; ++ch)
        buffer.clear (ch, 0, n);

    if (live->ins >= 2)
    {
        buffer.copyFrom (0, 0, io, 0, 0, n);
        buffer.copyFrom (1, 0, io, mono ? 0 : 1, 0, n);
    }
    else if (live->ins == 1)
    {
        buffer.copyFrom (0, 0, io, 0, 0, n);
        if (! mono)
        {
            buffer.addFrom (0, 0, io, 1, 0, n);
            buffer.applyGain (0, 0, n, 0.5f);
        }
    }

    // The DAW's knobs turn their linked controls, only when they moved.
    for (int k = 0; k < numKnobs; ++k)
    {
        auto* target = live->targets[(size_t) k].load();
        auto* knob = knobs[(size_t) k];
        if (target == nullptr || knob == nullptr)
            continue;
        const auto v = knob->getValue();
        if (std::abs (v - live->lastSent[(size_t) k].load (std::memory_order_relaxed)) <= 1.0e-5f)
            continue;
        live->lastSent[(size_t) k].store (v, std::memory_order_relaxed);
       #if JUCE_MAC
        if (live->au != nullptr)
        {
            const auto lo = live->auMin[(size_t) k].load(), hi = live->auMax[(size_t) k].load();
            AudioUnitSetParameter (live->au, live->auId[(size_t) k].load(), kAudioUnitScope_Global, 0, lo + v * (hi - lo), 0);
            continue;
        }
       #endif
        target->setValue (v);
    }

    playHead->offset = offset;
    live->midi.clear();
    juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), channels, n);
    live->plugin->processBlock (view, live->midi);

    if (live->outs >= 2)
    {
        if (mono)
        {
            io.copyFrom (0, 0, view, 0, 0, n);
            io.addFrom (0, 0, view, 1, 0, n);
            io.applyGain (0, 0, n, 0.5f);
        }
        else
        {
            io.copyFrom (0, 0, view, 0, 0, n);
            io.copyFrom (1, 0, view, 1, 0, n);
        }
    }
    else if (live->outs == 1)
    {
        io.copyFrom (0, 0, view, 0, 0, n);
        io.copyFrom (1, 0, view, 0, 0, n);
    }
    else
    {
        io.clear (0, n);
    }

    inUse.store (nullptr);

    // A plugin that sends out broken numbers is silenced, so it cannot break the DAW's mix.
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto* d = io.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (d[i]) || std::abs (d[i]) > 1.0e4f)
            {
                io.clear (0, n);
                return true;
            }
    }

    // A plugin that just came in fades in, so it never starts with a click.
    if (live != heard)
    {
        heard = live;
        fadeIn = 0.0f;
    }
    if (fadeIn < 1.0f)
    {
        const auto step = rate > 0.0 ? (float) (1.0 / (0.01 * rate)) : 0.01f;
        for (int i = 0; i < n; ++i)
        {
            fadeIn = juce::jmin (1.0f, fadeIn + step);
            io.getWritePointer (0)[i] *= fadeIn;
            io.getWritePointer (1)[i] *= fadeIn;
        }
    }
    return true;
}
} // namespace splitmix::host
