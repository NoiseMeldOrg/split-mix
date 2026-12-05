#include "HostedSlot.h"
#include "PluginWindow.h"

#include <cmath>
#include <random>

#if JUCE_MAC
 #include <AudioToolbox/AudioToolbox.h>
#endif
#if JUCE_WINDOWS
 #include <windows.h>
#else
 #include <cerrno>
 #include <csignal>
 #include <unistd.h>
#endif

namespace splitmix::host
{
namespace
{
constexpr float linkTolerance = 0.0015f;              // above the DAW knob's own step (0.1 of 100)
constexpr juce::uint32 cacheAfterMs = 500;            // the settings are read again after a quiet moment
constexpr juce::uint32 remeasureAfterMs = 1500;       // the curve is measured again after the controls stop
constexpr juce::uint32 measureLimitMs = 10000;        // a plugin slower than this is not measured
constexpr juce::uint32 pedalBlocks = 8;               // a loaded plugin's pedal line goes after this many blocks
constexpr juce::uint32 pedalLimitMs = 5000;           // or after this long with no sound (a stopped DAW)
constexpr juce::uint32 quietAfterLoadMs = 1500;       // a project's load: the plugin's own change calls are not the user's
constexpr juce::uint32 gestureEndMs = 300;            // a move with no gesture of its own ends after this pause
constexpr juce::uint32 projectMeasureDelayMs = 2000;  // phase 4 leftover: defer measuring copy 2 s after project load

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
    bool hasPreparedOnce = false;
    std::atomic<bool> prepared { false };
    std::atomic<juce::uint32> blocksPlayed { 0 };   // for the load pedal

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
    Measurer (juce::AudioPluginInstance& p, double r, std::function<void (AmpCurve, bool, bool)> done)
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
        const bool timedOut = how.shouldStop();
        const bool ok = ! curve.isEmpty() && ! timedOut;   // before the curve is moved away
        onDone (std::move (curve), ok, timedOut);
    }

private:
    juce::AudioPluginInstance& plugin;
    const double rate;
    std::function<void (AmpCurve, bool, bool)> onDone;
};

//==============================================================================
HostedSlot::HostedSlot (const juce::String& t, int index, bool measure, PluginList& list)
    : title (t), slotIdx (index), measures (measure), pluginList (list), alive (std::make_shared<std::atomic<bool>> (true)),
      playHead (std::make_unique<PlayHead>())
{
    for (int k = 0; k < numKnobs; ++k)
    {
        linkIndex[(size_t) k].store (-1);
        fromPlugin[(size_t) k].store (0.0f);
        fromPluginNew[(size_t) k].store (false);
        pushedToKnob[(size_t) k].store (-2.0f);
        pluginGestureBegan[(size_t) k].store (false);
        pluginGestureEnded[(size_t) k].store (false);
        morphPendingRestoreVal[(size_t) k].store (0.0f);
    }
    resetMorphState();
    startTimerHz (30);
}

HostedSlot::~HostedSlot()
{
    alive->store (false);
    stopTimer();
    clearPendingPedal();
    pedalEnd (loadingPedal);
    onChange = nullptr;
    onCurve = nullptr;
    onSettingsChanged = nullptr;
    onBeforeLinkCreated = nullptr;
    onLinkCreated = nullptr;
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

void HostedSlot::setActive (bool shouldBeActive)
{
    const bool wasActive = active.exchange (shouldBeActive);
    if (wasActive == shouldBeActive)
        return;

    if (! shouldBeActive)
    {
        if (stateDirty.load() && ! isMorphActiveOrQuiet())
            refreshCache();
        closeWindow();
        linking.store (-1);
        endKnobGestures();
        for (int k = 0; k < numKnobs; ++k)
        {
            fromPluginNew[(size_t) k].store (false);
            pluginGestureBegan[(size_t) k].store (false);
            pluginGestureEnded[(size_t) k].store (false);
        }
        return;
    }

    if (measures && needsMeasureWhenActive && status.load() == Status::playing && ! measuring.load())
    {
        needsMeasureWhenActive = false;
        deferredMeasureAt = juce::Time::getMillisecondCounter() + projectMeasureDelayMs;
    }
}

void HostedSlot::syncKnobsToHost()
{
    if (owned == nullptr || owned->plugin == nullptr)
        return;

    const juce::ScopedValueSetter<bool> guard (syncingFromPlugin, true);
    quietKnobSync.store (true, std::memory_order_relaxed);
    for (int k = 0; k < numKnobs; ++k)
    {
        const auto ki = (size_t) k;
        fromPluginNew[ki].store (false);
        pluginGestureBegan[ki].store (false);
        pluginGestureEnded[ki].store (false);

        auto* p = owned->targets[ki].load();
        auto* knob = knobs[ki];
        if (p == nullptr || knob == nullptr)
            continue;

        // If morph recently drove this knob on the inactive side, keep the restored side knob value
        // rather than reading back a mid-morph parameter value from the plugin.
        if (morphDriving[ki].load (std::memory_order_relaxed) || morphQuietActive[ki].load (std::memory_order_relaxed))
        {
            owned->lastSent[ki].store (-2.0f, std::memory_order_relaxed);
            continue;
        }

        const auto value = p->getValue();
        const auto snapped = knob->convertTo0to1 (knob->convertFrom0to1 (value));
        pushedToKnob[ki].store (snapped);
        if (std::abs (knob->getValue() - value) > linkTolerance)
        {
            knob->beginChangeGesture();
            knob->setValueNotifyingHost (value);
            knob->endChangeGesture();
        }
        owned->lastSent[ki].store (knob->getValue());
    }
    quietKnobSync.store (false, std::memory_order_relaxed);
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
    rate.store (sampleRate);
    offline.store (nonRealtime);
    playHead->rate = sampleRate;

    if (! juce::MessageManager::existsAndIsCurrentThread())
    {
        // A hosted VST3 must be prepared on the message thread, and only that thread may touch
        // `owned`: the slot is silent until then (review finding 15).
        holdSilent.store (true);
        juce::MessageManager::callAsync ([this, a = alive] { if (a->load()) prepareOwnedNow(); });
        return;
    }

    if (owned == nullptr || owned->plugin == nullptr)
        return;
    prepareLive (*owned);   // the DAW's sound is stopped while Split Mix prepares
    activeLatency.store (owned->latency);
}

void HostedSlot::prepareOwnedNow()
{
    if (owned == nullptr || owned->plugin == nullptr)
    {
        holdSilent.store (false);
        return;
    }
    if (! swapOutAndWait (*owned))
    {
        // The audio thread still has it: try again shortly, never prepare it under its feet.
        juce::Timer::callAfterDelay (20, [this, a = alive] { if (a->load()) prepareOwnedNow(); });
        return;
    }
    prepareLive (*owned);
    current.store (owned.get());
    activeLatency.store (owned->latency);
    holdSilent.store (false);
    changed();
}

void HostedSlot::release() {}

void HostedSlot::prepareLive (Live& l)
{
    l.prepared.store (false);
    if (rate <= 0.0 || l.plugin == nullptr)
        return;

    auto& p = *l.plugin;
    if (l.hasPreparedOnce)
        p.releaseResources();
    p.setNonRealtime (offline);
    p.setProcessingPrecision (juce::AudioProcessor::singlePrecision);
    p.prepareToPlay (rate, blockSize);
    l.hasPreparedOnce = true;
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
    soundChanges.fetch_add (1, std::memory_order_relaxed);
    if (owned != nullptr)
        retired.push_back (std::move (owned));
    owned = std::move (next);
    sweepRetired();
}

bool HostedSlot::swapOutAndWait (Live& l)
{
    if (current.load() == &l)
        current.store (nullptr);
    // One audio block at most; the slot is silent meanwhile.
    for (int i = 0; i < 500 && inUse.load() == &l; ++i)
        juce::Thread::sleep (1);
    return inUse.load() != &l;
}

void HostedSlot::clearPendingPedal()
{
    pedalEnd (pendingPedal);
    pendingPedal.clear();
}

void HostedSlot::endKnobGestures()
{
    const juce::ScopedValueSetter<bool> guard (syncingFromPlugin, true);
    for (int k = 0; k < numKnobs; ++k)
    {
        const auto ki = (size_t) k;
        if (knobInGesture[ki] && knobs[ki] != nullptr)
            knobs[ki]->endChangeGesture();
        knobInGesture[ki] = false;
        gestureFromPlugin[ki] = false;
        pluginGestureBegan[ki].store (false);
        pluginGestureEnded[ki].store (false);
        pushedToKnob[ki].store (-2.0f);
    }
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

namespace
{
// The lines this DAW process wrote for loads still under way.
juce::CriticalSection& pedalLock()
{
    static juce::CriticalSection lock;
    return lock;
}

juce::StringArray& livePedals()
{
    static juce::StringArray lines;
    return lines;
}

juce::String pedalIdOf (const juce::String& line)
{
    return line.upToFirstOccurrenceOf ("\t", false, false);
}

juce::int64 thisProcess()
{
   #if JUCE_WINDOWS
    return (juce::int64) GetCurrentProcessId();
   #else
    return (juce::int64) getpid();
   #endif
}

bool processIsRunning (juce::int64 pid)
{
    if (pid <= 0)
        return false;
   #if JUCE_WINDOWS
    const auto handle = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD) pid);
    if (handle == nullptr)
        return false;
    DWORD code = 0;
    const bool running = GetExitCodeProcess (handle, &code) != 0 && code == STILL_ACTIVE;
    CloseHandle (handle);
    return running;
   #else
    return kill ((pid_t) pid, 0) == 0 || errno == EPERM;
   #endif
}

// A line is a crash when its load is not under way: not one of this process's, and its process
// (another DAW, or Bitwig hosting plugins one per process) has gone (review finding 18).
// A line with no process id (an older Split Mix) counts as a crash.
bool lineIsLeftOver (const juce::String& line, const juce::StringArray& live)
{
    if (live.contains (line))
        return false;
    const auto pid = line.fromFirstOccurrenceOf ("\t", false, false).upToFirstOccurrenceOf ("\t", false, false).getLargeIntValue();
    return pid == thisProcess() || ! processIsRunning (pid);
}

juce::StringArray readPedal (const juce::File& file)
{
    juce::StringArray lines;
    lines.addLines (file.loadFileAsString());
    lines.removeEmptyStrings();
    return lines;
}

void writePedal (const juce::File& file, const juce::StringArray& lines)
{
    file.getParentDirectory().createDirectory();
    file.replaceWithText (lines.joinIntoString ("\n"));
}
} // namespace

bool HostedSlot::pedalHas (const juce::String& id) const
{
    const juce::ScopedLock sl (pedalLock());
    juce::InterProcessLock fileLock ("SplitMixLoadPedal");
    const bool locked = fileLock.enter (250);
    bool found = false;
    for (const auto& line : readPedal (pedalFile()))
        if (pedalIdOf (line) == id && lineIsLeftOver (line, livePedals()))
        {
            found = true;
            break;
        }
    if (locked)
        fileLock.exit();
    return found;
}

juce::String HostedSlot::pedalStart (const juce::String& id) const
{
    // A plugin that crashes the DAW while it loads leaves its line here. The next project load
    // then shows it as "It did not load" instead of crashing again.
    const juce::ScopedLock sl (pedalLock());
    juce::InterProcessLock fileLock ("SplitMixLoadPedal");
    const bool locked = fileLock.enter (250);
    const auto line = id + "\t" + juce::String (thisProcess()) + "\t" + juce::Uuid().toString();
    auto lines = readPedal (pedalFile());
    lines.add (line);
    writePedal (pedalFile(), lines);
    livePedals().add (line);
    if (locked)
        fileLock.exit();
    return line;
}

void HostedSlot::pedalEnd (const juce::String& line) const
{
    if (line.isEmpty())
        return;
    const juce::ScopedLock sl (pedalLock());
    juce::InterProcessLock fileLock ("SplitMixLoadPedal");
    const bool locked = fileLock.enter (250);
    livePedals().removeString (line);
    auto lines = readPedal (pedalFile());
    if (lines.contains (line))
    {
        lines.removeString (line);
        writePedal (pedalFile(), lines);
    }
    if (locked)
        fileLock.exit();
}

void HostedSlot::pedalClearStale (const juce::String& id) const
{
    const juce::ScopedLock sl (pedalLock());
    juce::InterProcessLock fileLock ("SplitMixLoadPedal");
    const bool locked = fileLock.enter (250);
    auto lines = readPedal (pedalFile());
    for (int i = lines.size(); --i >= 0;)
        if (pedalIdOf (lines[i]) == id && lineIsLeftOver (lines[i], livePedals()))
            lines.remove (i);
    writePedal (pedalFile(), lines);
    if (locked)
        fileLock.exit();
}

void HostedSlot::load (const juce::PluginDescription& wanted, const juce::MemoryBlock& savedState,
                       const std::array<Link, numKnobs>& savedLinks, bool fromProject,
                       AmpCurve readyCurve, bool quiet)
{
    closeWindow();
    linking.store (-1);
    endKnobGestures();
    resetMorphState();
    clearPendingPedal();
    fadeOutWanted.store (false);
    relatchSince = 0;
    deferredMeasureAt = 0;
    needsMeasureWhenActive = false;
    pendingReadyCurve = std::move (readyCurve);
    const auto generation = ++loadGeneration;
    pedalEnd (loadingPedal);   // a load that never finished is not a crash
    loadingPedal.clear();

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
        pedalClearStale (id);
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
    const auto pedalLine = pedalStart (id);
    loadingPedal = pedalLine;

    const auto startRate = rate.load() > 0.0 ? rate.load() : 48000.0;
    const bool quietLoad = fromProject || quiet;
    if (format->requiresUnblockedMessageThreadDuringCreation (description) || ! juce::MessageManager::existsAndIsCurrentThread())
    {
        pluginList.getFormats().createPluginInstanceAsync (description, startRate, blockSize,
            [this, a = alive, generation, fromProject, quietLoad, pedalLine] (std::unique_ptr<juce::AudioPluginInstance> p, const juce::String& e)
            {
                if (a->load())
                {
                    finishLoad (std::move (p), e, generation, pedalLine, fromProject, quietLoad);
                    if (! fromProject && ! quietLoad && status == Status::playing)
                        pluginList.noteUsed (slotIdx, description);
                }
            });
        return;
    }

    juce::String loadError;
    auto instance = pluginList.getFormats().createPluginInstance (description, startRate, blockSize, loadError);
    finishLoad (std::move (instance), loadError, generation, pedalLine, fromProject, quietLoad);
    if (! fromProject && ! quietLoad && status == Status::playing)
        pluginList.noteUsed (slotIdx, description);
}

void HostedSlot::finishLoad (std::unique_ptr<juce::AudioPluginInstance> p, const juce::String& loadError, int generation,
                             const juce::String& pedalLine, bool fromProject, bool quiet)
{
    // The pedal line stays through the risky steps (the saved settings, the prepare, the first
    // blocks), so a plugin that takes the DAW down in any of them is not loaded again next time.
    if (generation != loadGeneration)
    {
        pedalEnd (pedalLine);
        return;   // a newer load started meanwhile
    }
    loadingPedal.clear();

    if (p == nullptr)
    {
        pedalEnd (pedalLine);
        setStatus (Status::failed, loadError.isNotEmpty() ? loadError : description.name + " did not start.");
        return;
    }

    auto live = std::make_unique<Live>();
    chooseLayout (*p);

    // A MIDI effect, or anything else that takes no sound in or gives none out, cannot play here.
    if (p->getTotalNumInputChannels() == 0 || p->getTotalNumOutputChannels() == 0)
    {
        pedalEnd (pedalLine);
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
    if (quiet)
        quietKnobSync.store (true, std::memory_order_relaxed);
    resolveLinks (*live, fromProject);
    quietKnobSync.store (false, std::memory_order_relaxed);
    install (std::move (live));

    refreshCache();
    {
        const juce::ScopedLock sl (cacheLock);
        projectState.reset();
    }
    pendingPedal = pedalLine;
    pendingSince = juce::Time::getMillisecondCounter();
    // An Audio Unit sends its change calls later, through the run loop: they are the load's own.
    quietUntil = quiet ? pendingSince + quietAfterLoadMs : 0;
    setStatus (Status::playing);

    if (measures)
    {
        measuredAt = 0;
        if (! pendingReadyCurve.isEmpty())
        {
            auto ready = std::move (pendingReadyCurve);
            pendingReadyCurve = {};
            if (onCurve)
                onCurve (std::move (ready));
        }
        else if (! active.load())
        {
            needsMeasureWhenActive = true;
        }
        else if (fromProject)
        {
            // Defer the measuring copy 2 s after a project load so loading stays light.
            deferredMeasureAt = pendingSince + projectMeasureDelayMs;
        }
        else
        {
            startMeasure();
        }
    }
}

void HostedSlot::unload()
{
    closeWindow();
    linking.store (-1);
    endKnobGestures();
    resetMorphState();
    clearPendingPedal();
    fadeOutWanted.store (false);
    relatchSince = 0;
    deferredMeasureAt = 0;
    needsMeasureWhenActive = false;
    pendingReadyCurve = {};
    ++loadGeneration;
    pedalEnd (loadingPedal);
    loadingPedal.clear();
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
    soundChanges.fetch_add (1, std::memory_order_relaxed);
    links = savedLinks;
    quietKnobSync.store (true, std::memory_order_relaxed);
    resolveLinks (*owned, true);
    quietKnobSync.store (false, std::memory_order_relaxed);
    refreshCache();
    quietUntil = juce::Time::getMillisecondCounter() + quietAfterLoadMs;
    changed();
    if (measures)
    {
        if (active.load())
            startMeasure();
        else
            needsMeasureWhenActive = true;
    }
    return true;
}

juce::MemoryBlock HostedSlot::getStateForProject()
{
    // Never snapshot plugin state while A/B morph is driving linked knobs (or settling),
    // so mid-morph project/preset saves keep the clean per-side plugin state.
    if (status.load() == Status::playing && juce::MessageManager::existsAndIsCurrentThread() && ! isMorphActiveOrQuiet())
        refreshCache();

    const juce::ScopedLock sl (cacheLock);
    // Missing, failed or loading: what the project had, kept unchanged.
    return status.load() == Status::playing ? cachedState : projectState;
}

void HostedSlot::refreshCache()
{
    if (owned == nullptr || owned->plugin == nullptr || isMorphActiveOrQuiet())
        return;
    juce::MemoryBlock fresh;
    owned->plugin->getStateInformation (fresh);
    const juce::ScopedLock sl (cacheLock);
    cachedState = std::move (fresh);
    stateDirty.store (false);
}

void HostedSlot::resetMorphState() noexcept
{
    morphDriveMask.store (0, std::memory_order_release);
    morphWasDrivenMask.store (0, std::memory_order_release);
    morphRestorePendingMask.store (0, std::memory_order_release);
    for (size_t k = 0; k < (size_t) numKnobs; ++k)
    {
        morphDriving[k].store (false, std::memory_order_release);
        morphJustEnded[k].store (false, std::memory_order_release);
        morphQuietActive[k].store (false, std::memory_order_release);
        lastMorphSent[k].store (-2.0f, std::memory_order_relaxed);
        morphQuietUntil[k] = 0;
    }
}

bool HostedSlot::isMorphActiveOrQuiet() const noexcept
{
    for (size_t k = 0; k < (size_t) numKnobs; ++k)
        if (morphDriving[k].load (std::memory_order_acquire) || morphQuietActive[k].load (std::memory_order_acquire))
            return true;
    return false;
}

//==============================================================================
void HostedSlot::resolveLinks (Live& l, bool preferHostKnobs)
{
    for (int k = 0; k < numKnobs; ++k)
        resolveLink (l, k, preferHostKnobs);
}

void HostedSlot::resolveLink (Live& l, int k, bool preferHostKnobs)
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

        // The DAW knob starts where the control is, so nothing jumps. Only when this side is heard:
        // an inactive side must never overwrite the heard side's DAW knobs.
        const auto value = p->getValue();
        if (active.load())
        {
            if (preferHostKnobs && knobs[ki] != nullptr)
            {
                // Project/preset load: keep the restored DAW knob authoritative so a mid-morph
                // plugin state can never overwrite the saved DAW knob value.
                const auto hostVal = knobs[ki]->getValue();
                if (std::abs (hostVal - value) > linkTolerance)
                    p->setValue (hostVal);
                l.lastSent[ki].store (hostVal);
            }
            else
            {
                const juce::ScopedValueSetter<bool> guard (syncingFromPlugin, true);
                if (auto* knob = knobs[ki]; knob != nullptr && std::abs (knob->getValue() - value) > linkTolerance)
                {
                    knob->beginChangeGesture();
                    knob->setValueNotifyingHost (value);
                    knob->endChangeGesture();
                }
                l.lastSent[ki].store (knobs[ki] != nullptr ? knobs[ki]->getValue() : value);
            }
        }
        else
        {
            l.lastSent[ki].store (value);
        }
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
    if (knobInGesture[(size_t) knob] && knobs[(size_t) knob] != nullptr)
        knobs[(size_t) knob]->endChangeGesture();
    knobInGesture[(size_t) knob] = false;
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
    const auto measureRate = rate.load() > 0.0 ? rate.load() : 48000.0;
    if (measureCopy == nullptr)
    {
        if (format == nullptr || format->requiresUnblockedMessageThreadDuringCreation (description))
        {
            // An AUv3 is made asynchronously, and a second copy of it is not worth the wait:
            // Level match catches up slowly instead.
            finishMeasure ({}, false, false, false);
            return;
        }
        juce::String e;
        measureCopy = pluginList.getFormats().createPluginInstance (description, measureRate, blockSize, e);
        if (measureCopy == nullptr)
        {
            finishMeasure ({}, false, false, false);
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
        [this, a = alive, generation] (AmpCurve measured, bool ok, bool timedOut)
        {
            juce::MessageManager::callAsync ([this, a, generation, curve = std::move (measured), ok, timedOut]() mutable
            {
                if (a->load())
                    finishMeasure (std::move (curve), ok, timedOut, generation != loadGeneration);
            });
        });
    measurer->startThread (juce::Thread::Priority::low);
}

void HostedSlot::finishMeasure (AmpCurve curve, bool ok, bool timedOut, bool stale)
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
        // Level match catches up slowly for it. Remembered only when no copy could be made or it
        // gave no usable curve: a slow try (a busy computer) is tried again at the next load.
        curve = {};
        if (status == Status::playing && ! timedOut)
            pluginList.setNotMeasured (description);
    }

    if (measureCopy != nullptr)
        measureCopy->releaseResources();
    if (window == nullptr)
        measureCopy.reset();   // kept only while the window is open, for measuring again

    if (status == Status::playing && onCurve)
        onCurve (std::move (curve));
}

//==============================================================================
void HostedSlot::audioProcessorParameterChanged (juce::AudioProcessor* proc, int index, float value)
{
    // Ignore non-automatable metering/readout parameters so they never spam Level match or dirty state.
    if (proc != nullptr)
    {
        const auto& params = proc->getParameters();
        if (juce::isPositiveAndBelow (index, params.size()) && ! params[index]->isAutomatable())
            return;
    }
    bool matchedLink = false;
    for (int k = 0; k < numKnobs; ++k)
    {
        if (linkIndex[(size_t) k].load (std::memory_order_relaxed) == index)
        {
            matchedLink = true;
            // While morph is driving this linked knob (or during the 200 ms post-morph quiet window
            // when the user has not started a manual gesture in the plugin window), drop queued
            // morph/AU notifications so stale values never overwrite DAW knobs or dirty state.
            if (morphDriving[(size_t) k].load (std::memory_order_acquire)
                || (morphQuietActive[(size_t) k].load (std::memory_order_acquire)
                    && ! pluginGestureBegan[(size_t) k].load (std::memory_order_relaxed)))
                return;
        }
    }
    lastPluginChange.store (juce::Time::getMillisecondCounter());
    soundChanges.fetch_add (1, std::memory_order_relaxed);
    stateDirty.store (true);
    if (! matchedLink)
        unlinkedChanges.fetch_add (1, std::memory_order_relaxed);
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
    for (int k = 0; k < numKnobs; ++k)
        if (linkIndex[(size_t) k].load() == index)
            pluginGestureBegan[(size_t) k].store (true);
}

void HostedSlot::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index)
{
    for (int k = 0; k < numKnobs; ++k)
        if (linkIndex[(size_t) k].load() == index)
            pluginGestureEnded[(size_t) k].store (true);
}

// A control the user turns in the plugin's window moves its DAW knob, so the DAW can record it:
// one gesture per move (the plugin's own, or a pause ends it), and the audio thread does not send
// the value back to the plugin (review finding 4).
void HostedSlot::syncKnobsFromPlugin (juce::uint32 now)
{
    if (quietUntil != 0 && (int) (quietUntil - now) > 0)
        return;
    const juce::ScopedValueSetter<bool> guard (syncingFromPlugin, true);
    for (int k = 0; k < numKnobs; ++k)
    {
        const auto ki = (size_t) k;
        auto* knob = knobs[ki];
        if (knob == nullptr)
            continue;

        if (pluginGestureBegan[ki].exchange (false))
        {
            if (! knobInGesture[ki])
                knob->beginChangeGesture();
            knobInGesture[ki] = true;
            gestureFromPlugin[ki] = true;   // the plugin's gesture ends it from now on
            knobMovedAt[ki] = now;
        }

        if (fromPluginNew[ki].exchange (false))
        {
            const auto value = fromPlugin[ki].load();
            if (std::abs (knob->getValue() - value) > linkTolerance)
            {
                if (! knobInGesture[ki])
                {
                    knob->beginChangeGesture();
                    knobInGesture[ki] = true;
                    gestureFromPlugin[ki] = false;
                }
                // Before the knob moves, the value it will hold (snapped to its 0.1 step): the
                // audio thread skips that one value once (review findings 4 and 17).
                pushedToKnob[ki].store (knob->convertTo0to1 (knob->convertFrom0to1 (value)));
                knob->setValueNotifyingHost (value);
                knobMovedAt[ki] = now;
            }
        }

        const bool ended = pluginGestureEnded[ki].exchange (false);
        if (knobInGesture[ki] && ((ended && gestureFromPlugin[ki])
                                  || (! gestureFromPlugin[ki] && now - knobMovedAt[ki] > gestureEndMs)
                                  || now - knobMovedAt[ki] > 10 * pedalLimitMs))
        {
            knob->endChangeGesture();
            knobInGesture[ki] = false;
            gestureFromPlugin[ki] = false;
        }
    }
}

void HostedSlot::audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&)
{
    lastPluginChange.store (juce::Time::getMillisecondCounter());
    soundChanges.fetch_add (1, std::memory_order_relaxed);
    stateDirty.store (true);
    unlinkedChanges.fetch_add (1, std::memory_order_relaxed);
}

void HostedSlot::timerCallback()
{
    sweepRetired();
    const auto now = juce::Time::getMillisecondCounter();

    auto* live = owned.get();

    // The load pedal: the plugin has played a few blocks (or the DAW plays nothing), so it loads.
    if (pendingPedal.isNotEmpty()
        && (live == nullptr || live->blocksPlayed.load() >= pedalBlocks || now - pendingSince > pedalLimitMs))
        clearPendingPedal();

    if (live == nullptr || live->plugin == nullptr || status != Status::playing)
        return;

    // A new delay: the VST3 rules want the plugin stopped and started again to use it. The sound
    // fades out first and back in after, so the change never clicks (review finding 6).
    // On an inactive side, process() is not running, so relatch immediately without waiting for fade-out.
    const bool isNowActive = active.load();
    if (relatchSince == 0 && live->prepared.load() && live->plugin->getLatencySamples() != live->latency)
    {
        if (isNowActive)
        {
            fadedOut.store (false);
            fadeOutWanted.store (true);
            relatchSince = now;
        }
        else if (swapOutAndWait (*live))
        {
            prepareLive (*live);
            current.store (live);
            activeLatency.store (live->latency);
            changed();
        }
        else
        {
            current.store (live);
        }
    }
    if (relatchSince != 0 && (! isNowActive || fadedOut.load() || now - relatchSince > 200))
    {
        if (swapOutAndWait (*live))
        {
            prepareLive (*live);
            fadeOutWanted.store (false);
            fadeInWanted.store (isNowActive);
            current.store (live);
            activeLatency.store (live->latency);
            relatchSince = 0;
            changed();
        }
        else
        {
            current.store (live);   // the audio thread still has it: try again next tick
        }
    }
    tailSeconds.store (juce::jmax (0.0, live->plugin->getTailLengthSeconds()));

    // If clearMorphKnobs ran while this slot was idle (e.g. panel switched off or transport stopped),
    // restore the side's own knob values on the message thread so morphDriving never gets stuck.
    if (const auto pendingMask = morphRestorePendingMask.exchange (0, std::memory_order_acq_rel); pendingMask != 0)
    {
        for (int k = 0; k < numKnobs; ++k)
        {
            if ((pendingMask & (1u << k)) == 0)
                continue;
            const auto ki = (size_t) k;
            if (! morphDriving[ki].load (std::memory_order_acquire))
                continue;
            const float restoreVal = isNowActive && knobs[ki] != nullptr
                                   ? knobs[ki]->getValue()
                                   : morphPendingRestoreVal[ki].load (std::memory_order_relaxed);
            morphQuietActive[ki].store (true, std::memory_order_release);
            morphQuietUntil[ki] = now + 200;
            lastMorphSent[ki].store (restoreVal, std::memory_order_relaxed);
            if (auto* target = live->targets[ki].load())
            {
                if (std::abs (restoreVal - live->lastSent[ki].load (std::memory_order_relaxed)) > 1.0e-5f)
                {
                    live->lastSent[ki].store (restoreVal, std::memory_order_relaxed);
                    target->setValue (restoreVal);
                }
            }
            morphDriving[ki].store (false, std::memory_order_release);
            morphWasDrivenMask.fetch_and ((uint8_t) ~(1u << k), std::memory_order_acq_rel);
        }
    }

    for (int k = 0; k < numKnobs; ++k)
    {
        const auto ki = (size_t) k;
        if (morphJustEnded[ki].exchange (false, std::memory_order_acq_rel))
            morphQuietUntil[ki] = now + 200;
        if (morphQuietUntil[ki] != 0 && (int) (morphQuietUntil[ki] - now) <= 0)
        {
            morphQuietUntil[ki] = 0;
            morphQuietActive[ki].store (false, std::memory_order_release);
        }
    }

    const auto curUnlinked = unlinkedChanges.load (std::memory_order_relaxed);
    if (curUnlinked != lastReportedUnlinked)
    {
        lastReportedUnlinked = curUnlinked;
        const auto lastChange = lastPluginChange.load();
        const bool loadsOwn = quietUntil != 0 && (int) (quietUntil - lastChange) > 0;
        if (! loadsOwn && onUnlinkedChange)
            onUnlinkedChange();
    }

    if (! isNowActive)
        return;

    syncKnobsFromPlugin (now);

    // Link mode: the first control the user touches (a gesture first, else a value change).
    if (const auto k = linking.load(); k >= 0)
    {
        auto index = touchedByGesture.exchange (-1);
        if (index < 0)
            index = touchedByValue.exchange (-1);
        const auto params = live->plugin->getParameters();
        if (juce::isPositiveAndBelow (index, params.size()) && params[index]->isAutomatable())
        {
            if (onBeforeLinkCreated)
                onBeforeLinkCreated();
            auto* p = params[index];
            links[(size_t) k] = { parameterIdOf (*p), p->getName (60) };
            resolveLink (*live, k);
            linking.store (-1);
            changed();
            if (onLinkCreated)
                onLinkCreated();
            if (onSettingsChanged)
                onSettingsChanged();
        }
    }

    // The settings changed: read them again after a quiet moment, and measure the amp again
    // while its window is open. Right after a project's load the changes are the load's own, so
    // the project is not marked as changed (review finding 12).
    const auto lastChange = lastPluginChange.load();
    if (stateDirty.load() && now - lastChange > cacheAfterMs)
    {
        const bool loadsOwn = quietUntil != 0 && (int) (quietUntil - lastChange) > 0;
        refreshCache();
        if (onSettingsChanged && ! loadsOwn)
            onSettingsChanged();
    }
    if (deferredMeasureAt != 0 && (int) (now - deferredMeasureAt) >= 0)
    {
        deferredMeasureAt = 0;
        if (measures && ! measuring.load())
            startMeasure();
    }
    if (measures && window != nullptr && lastChange > measuredAt && now - lastChange > remeasureAfterMs && ! measuring.load())
        startMeasure();
}

//==============================================================================
void HostedSlot::setBlockPosition (const juce::Optional<juce::AudioPlayHead::PositionInfo>& position) noexcept
{
    playHead->block = position;
}

void HostedSlot::setMorphKnobs (const std::array<float, numKnobs>& values, uint8_t driveMask,
                                const std::array<float, numKnobs>& restoreValues) noexcept
{
    morphTargetValues = values;
    morphRestoreValues = restoreValues;
    morphDriveMask.store (driveMask, std::memory_order_release);
    morphRestorePendingMask.store (0, std::memory_order_relaxed);
}

void HostedSlot::clearMorphKnobs (const std::array<float, numKnobs>& restoreValues) noexcept
{
    morphRestoreValues = restoreValues;
    morphDriveMask.store (0, std::memory_order_release);
    const auto wasDriven = morphWasDrivenMask.load (std::memory_order_acquire);
    if (wasDriven != 0)
    {
        for (size_t k = 0; k < (size_t) numKnobs; ++k)
            if ((wasDriven & (1u << k)) != 0)
                morphPendingRestoreVal[k].store (restoreValues[k], std::memory_order_relaxed);
        morphRestorePendingMask.store (wasDriven, std::memory_order_release);
    }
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

    if (live == nullptr || ! live->prepared.load() || n > blockSize || live->plugin == nullptr || holdSilent.load())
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

    // Linked DAW knobs: when A/B morph drives matching linked knobs across identical plugins,
    // push the morphed value without echoing back to the DAW knobs. When morph releases a knob,
    // restore this side's own knob value cleanly. Otherwise only the active side reads DAW knobs.
    const auto sendToPlugin = [] (Live& l, int k, float v) noexcept
    {
       #if JUCE_MAC
        if (l.au != nullptr)
        {
            const auto lo = l.auMin[(size_t) k].load(), hi = l.auMax[(size_t) k].load();
            AudioUnitSetParameter (l.au, l.auId[(size_t) k].load(), kAudioUnitScope_Global, 0, lo + v * (hi - lo), 0);
            return;
        }
       #endif
        if (auto* t = l.targets[(size_t) k].load())
            t->setValue (v);
    };

    const bool isNowActive = active.load (std::memory_order_relaxed);
    const auto driveMask = morphDriveMask.load (std::memory_order_acquire);
    for (int k = 0; k < numKnobs; ++k)
    {
        const auto ki = (size_t) k;
        auto* target = live->targets[ki].load();
        if (target == nullptr)
        {
            morphDriving[ki].store (false, std::memory_order_release);
            morphWasDrivenMask.fetch_and ((uint8_t) ~(1u << k), std::memory_order_acq_rel);
            continue;
        }

        if ((driveMask & (1u << k)) != 0)
        {
            morphDriving[ki].store (true, std::memory_order_release);
            morphWasDrivenMask.fetch_or ((uint8_t) (1u << k), std::memory_order_acq_rel);
            const auto v = morphTargetValues[ki];
            if (std::abs (v - live->lastSent[ki].load (std::memory_order_relaxed)) > 1.0e-5f)
            {
                live->lastSent[ki].store (v, std::memory_order_relaxed);
                lastMorphSent[ki].store (v, std::memory_order_relaxed);
                soundChanges.fetch_add (1, std::memory_order_relaxed);
                sendToPlugin (*live, k, v);
            }
            continue;
        }

        if ((morphWasDrivenMask.load (std::memory_order_acquire) & (1u << k)) != 0)
        {
            const auto remaining = morphWasDrivenMask.fetch_and ((uint8_t) ~(1u << k), std::memory_order_acq_rel)
                                 & (uint8_t) ~(1u << k);
            if (remaining == 0)
                morphRestorePendingMask.store (0, std::memory_order_relaxed);
            const float restoreVal = isNowActive && knobs[ki] != nullptr
                                   ? knobs[ki]->getValue()
                                   : morphRestoreValues[ki];
            // Publish quiet window BEFORE clearing morphDriving so audioProcessorParameterChanged
            // never sees a gap where both flags are false (ARM64 release/acquire ordering).
            lastMorphSent[ki].store (restoreVal, std::memory_order_relaxed);
            morphQuietActive[ki].store (true, std::memory_order_release);
            morphJustEnded[ki].store (true, std::memory_order_release);
            if (std::abs (restoreVal - live->lastSent[ki].load (std::memory_order_relaxed)) > 1.0e-5f)
            {
                live->lastSent[ki].store (restoreVal, std::memory_order_relaxed);
                soundChanges.fetch_add (1, std::memory_order_relaxed);
                sendToPlugin (*live, k, restoreVal);
            }
            morphDriving[ki].store (false, std::memory_order_release);
            continue;
        }

        morphDriving[ki].store (false, std::memory_order_release);
        if (! isNowActive)
            continue;

        auto* knob = knobs[ki];
        if (knob == nullptr)
            continue;
        const auto v = knob->getValue();
        if (std::abs (v - live->lastSent[ki].load (std::memory_order_relaxed)) <= 1.0e-5f)
            continue;
        live->lastSent[ki].store (v, std::memory_order_relaxed);
        // The plugin's own move, given to the knob, is not sent back. Once: the next change of
        // the knob, whatever it is, is the DAW's.
        if (std::abs (v - pushedToKnob[ki].exchange (-2.0f)) <= 1.0e-6f)
            continue;
        soundChanges.fetch_add (1, std::memory_order_relaxed);   // a DAW knob turns a control in the plugin
        sendToPlugin (*live, k, v);
    }

    playHead->offset = offset;
    live->midi.clear();
    if (resetPending.exchange (false, std::memory_order_acq_rel))
        live->plugin->reset();
    juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), channels, n);
    live->plugin->processBlock (view, live->midi);
    if (live->blocksPlayed.load (std::memory_order_relaxed) < pedalBlocks)
        live->blocksPlayed.fetch_add (1, std::memory_order_relaxed);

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

    // A plugin that just came in fades in, so it never starts with a click; so does one that was
    // prepared again for a new delay.
    const auto step = rate.load() > 0.0 ? (float) (1.0 / (0.01 * rate.load())) : 0.01f;
    if (live != heard || fadeInWanted.exchange (false))
    {
        heard = live;
        fadeIn = 0.0f;
        fadeOut = 1.0f;
    }
    if (fadeIn < 1.0f)
    {
        for (int i = 0; i < n; ++i)
        {
            fadeIn = juce::jmin (1.0f, fadeIn + step);
            io.getWritePointer (0)[i] *= fadeIn;
            io.getWritePointer (1)[i] *= fadeIn;
        }
    }

    // Before a new delay is taken in, the sound fades out (the message thread waits for it).
    if (fadeOutWanted.load())
    {
        for (int i = 0; i < n; ++i)
        {
            fadeOut = juce::jmax (0.0f, fadeOut - step);
            io.getWritePointer (0)[i] *= fadeOut;
            io.getWritePointer (1)[i] *= fadeOut;
        }
        if (fadeOut <= 0.0f)
            fadedOut.store (true);
    }
    return true;
}

std::vector<HostedSlot::HostedParamInfo> HostedSlot::listHostedParams (const juce::String& search, int limit) const
{
    std::vector<HostedParamInfo> out;
    if (owned == nullptr || owned->plugin == nullptr)
        return out;

    const auto q = search.trim().toLowerCase();
    const int cap = juce::jlimit (1, 500, limit);
    const auto& params = owned->plugin->getParameters();

    for (int i = 0; i < params.size() && (int) out.size() < cap; ++i)
    {
        auto* p = params.getUnchecked (i);
        if (p == nullptr)
            continue;
        const auto pid = parameterIdOf (*p);
        const auto pname = p->getName (96);
        if (q.isNotEmpty()
            && ! pname.toLowerCase().contains (q)
            && ! pid.toLowerCase().contains (q))
            continue;

        int linked = -1;
        for (int k = 0; k < numKnobs; ++k)
        {
            if (links[(size_t) k].isLinked() && links[(size_t) k].paramId == pid)
            {
                linked = k;
                break;
            }
        }

        const float val = p->getValue();
        out.push_back ({ i, pid, pname, val, p->getText (val, 48), p->isAutomatable(), linked });
    }
    return out;
}

bool HostedSlot::setHostedParam (int index, float normalizedValue, juce::String& outError, int* outLinkedKnob)
{
    if (outLinkedKnob != nullptr)
        *outLinkedKnob = -1;
    if (status.load() != Status::playing || owned == nullptr || owned->plugin == nullptr)
    {
        outError = "No hosted plugin playing in " + title;
        return false;
    }
    const auto& params = owned->plugin->getParameters();
    if (! juce::isPositiveAndBelow (index, params.size()))
    {
        outError = "Parameter index out of range";
        return false;
    }
    auto* p = params.getUnchecked (index);
    if (p == nullptr)
    {
        outError = "Parameter unavailable";
        return false;
    }

    const float v = juce::jlimit (0.0f, 1.0f, normalizedValue);
    p->beginChangeGesture();
    p->setValueNotifyingHost (v);
    p->endChangeGesture();

    // Keep linked DAW knob in sync without double gestures or audio-thread bounce-back.
    const auto pid = parameterIdOf (*p);
    bool wasLinked = false;
    for (int k = 0; k < numKnobs; ++k)
    {
        if (links[(size_t) k].isLinked() && links[(size_t) k].paramId == pid)
        {
            wasLinked = true;
            if (outLinkedKnob != nullptr)
                *outLinkedKnob = k;

            // Clear listener flags queued synchronously by setValueNotifyingHost above.
            fromPluginNew[(size_t) k].store (false, std::memory_order_relaxed);
            pluginGestureBegan[(size_t) k].store (false, std::memory_order_relaxed);
            pluginGestureEnded[(size_t) k].store (false, std::memory_order_relaxed);

            if (active.load() && knobs[(size_t) k] != nullptr)
            {
                const float snapped = knobs[(size_t) k]->convertTo0to1 (knobs[(size_t) k]->convertFrom0to1 (v));
                pushedToKnob[(size_t) k].store (snapped, std::memory_order_relaxed);
                owned->lastSent[(size_t) k].store (snapped, std::memory_order_relaxed);
                const juce::ScopedValueSetter<bool> syncing (syncingFromPlugin, true);
                knobs[(size_t) k]->beginChangeGesture();
                knobs[(size_t) k]->setValueNotifyingHost (snapped);
                knobs[(size_t) k]->endChangeGesture();
            }
            else
            {
                owned->lastSent[(size_t) k].store (v, std::memory_order_relaxed);
            }
            break;
        }
    }

    stateDirty.store (true, std::memory_order_relaxed);
    lastPluginChange.store (juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    soundChanges.fetch_add (1, std::memory_order_relaxed);
    if (! wasLinked)
        unlinkedChanges.fetch_add (1, std::memory_order_relaxed);
    if (onSettingsChanged)
        onSettingsChanged();
    return true;
}

bool HostedSlot::setHostedParamByNameOrId (const juce::String& nameOrId, float normalizedValue,
                                           int& outIndex, juce::String& outError, int* outLinkedKnob)
{
    outIndex = -1;
    if (outLinkedKnob != nullptr)
        *outLinkedKnob = -1;
    if (status.load() != Status::playing || owned == nullptr || owned->plugin == nullptr)
    {
        outError = "No hosted plugin playing in " + title;
        return false;
    }
    const auto needle = nameOrId.trim();
    if (needle.isEmpty())
    {
        outError = "Missing parameter name or index";
        return false;
    }

    const auto& params = owned->plugin->getParameters();
    // 1. Exact numeric index?
    if (needle.containsOnly ("0123456789"))
    {
        const int idx = needle.getIntValue();
        if (juce::isPositiveAndBelow (idx, params.size()))
        {
            outIndex = idx;
            return setHostedParam (idx, normalizedValue, outError, outLinkedKnob);
        }
    }
    // 2. Exact id or exact case-insensitive name.
    for (int i = 0; i < params.size(); ++i)
    {
        auto* p = params.getUnchecked (i);
        if (p == nullptr)
            continue;
        if (parameterIdOf (*p) == needle || p->getName (96).equalsIgnoreCase (needle))
        {
            outIndex = i;
            return setHostedParam (i, normalizedValue, outError, outLinkedKnob);
        }
    }
    // 3. Unique case-insensitive substring match.
    int found = -1;
    int matches = 0;
    const auto lower = needle.toLowerCase();
    for (int i = 0; i < params.size(); ++i)
    {
        auto* p = params.getUnchecked (i);
        if (p != nullptr && p->getName (96).toLowerCase().contains (lower))
        {
            found = i;
            ++matches;
        }
    }
    if (matches == 1)
    {
        outIndex = found;
        return setHostedParam (found, normalizedValue, outError, outLinkedKnob);
    }
    outError = matches > 1
        ? ("Ambiguous parameter '" + needle + "' (" + juce::String (matches) + " matches); use hosted-params to find the exact index")
        : ("Parameter not found: " + needle);
    return false;
}
} // namespace splitmix::host
