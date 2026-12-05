#pragma once

#include "PluginList.h"
#include "engine/AmpCurve.h"
#include "engine/External.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

// One slot's own plugin: the user's amp plugin or reverb plugin (phase 4).
//
// Threads:
// - Loading, saving, the plugin's window and the links happen on the message thread. A plugin is
//   made, given its settings and prepared there, then handed to the audio thread by a pointer
//   swap with an "in use" mark (no lock). A plugin the audio thread may still use is never
//   prepared, released or deleted: it is swapped out first, and a timer deletes it once the audio
//   thread has let go.
// - process() runs on the audio thread and never waits.
// - The amp slot measures its plugin's level curve with a second copy of the plugin, on a worker
//   thread, so Level match can follow Drive at once (Michael, 2026-12-02).

namespace splitmix::host
{
class PluginWindow;

class HostedSlot final : public ExternalProcessor,
                         private juce::AudioProcessorListener,
                         private juce::Timer
{
public:
    enum class Status { empty, loading, playing, missing, failed };
    static constexpr int numKnobs = 8;
    static constexpr int blockSize = 1024;   // the engine never sends more (Engine::maxChunk)

    // One knob link: which control of the plugin a DAW knob turns. Saved by the plugin's
    // parameter id, so it survives a new version of the plugin that adds controls.
    struct Link
    {
        juce::String paramId;
        juce::String name;
        bool isLinked() const { return paramId.isNotEmpty(); }
    };

    // `title`: "Amp" or "Room". `slotIndex`: 0 for amp, 1 for room (for the recents list).
    // `measure`: measure the plugin's level curve (the amp slot).
    HostedSlot (const juce::String& title, int slotIndex, bool measure, PluginList&);
    ~HostedSlot() override;

    // A/B sides (phase 5): an inactive slot stays loaded and prepared, never touches the DAW's
    // knobs, never starts measuring, and has its window closed.
    void setActive (bool shouldBeActive);
    bool isActive() const noexcept { return active.load(); }
    // Message thread (called right before activating this side): move the DAW knobs to match
    // this side's linked plugin controls without echoing back to the plugin.
    void syncKnobsToHost();
    // True while the timer is forwarding a control move from the plugin's window to a DAW knob.
    bool isSyncingFromPlugin() const noexcept { return syncingFromPlugin; }
    // True while loading/switching syncs linked knobs so preset Edited is not falsely set.
    bool isQuietKnobSync() const noexcept { return quietKnobSync.load (std::memory_order_relaxed); }

    // The DAW's eight knobs for this slot ("Amp knob 1" to 8). Set once.
    void setKnobs (const std::array<juce::RangedAudioParameter*, numKnobs>&);

    // Split Mix's own prepareToPlay, releaseResources, and reset.
    void prepare (double sampleRate, bool nonRealtime);
    void release();
    void requestReset() noexcept { resetPending.store (true, std::memory_order_release); }

    // Message thread. Loads a plugin, with its saved settings and links when it comes from a
    // project or preset. `readyCurve`: a curve already measured (e.g. copied from A to B), so no
    // measuring copy is needed. `quiet`: suppress `onSettingsChanged` for 1.5 s (AU run-loop noise).
    void load (const juce::PluginDescription&, const juce::MemoryBlock& savedState = {},
               const std::array<Link, numKnobs>& savedLinks = {}, bool fromProject = false,
               AmpCurve readyCurve = {}, bool quiet = false);
    void unload();

    // A project's settings for the plugin already playing here (same plugin): applied to it as
    // it is, with no reload. Returns false when another plugin plays; then load() it.
    bool applyState (const juce::PluginDescription&, const juce::MemoryBlock& savedState, const std::array<Link, numKnobs>& savedLinks);

    Status getStatus() const noexcept { return status.load(); }
    bool isPlaying() const noexcept { return status.load() == Status::playing; }
    const juce::PluginDescription& getDescription() const noexcept { return description; }
    juce::String getError() const { return error; }
    double getLatencyMs() const;
    double getTailSeconds() const noexcept { return tailSeconds.load(); }

    // Audio thread (read once per block): what the plugin the audio thread uses delays its sound.
    int getActiveLatency() const noexcept { return activeLatency.load(); }

    // Goes up each time the plugin's sound may have changed: another plugin (or none) plays, the
    // plugin says a control or its whole state changed, or a DAW knob turned a linked control.
    // Any thread. Level match catches up fast when it sees a new value (EngineParams::soundStamp).
    unsigned int getSoundChangeCount() const noexcept { return soundChanges.load (std::memory_order_relaxed); }

    // For the project: the plugin's settings. On the message thread they are read fresh; from
    // another thread, or while it loads, the last copy (or the project's own, for a missing plugin).
    juce::MemoryBlock getStateForProject();

    // Knob links. Message thread.
    const std::array<Link, numKnobs>& getLinks() const noexcept { return links; }
    void startLinking (int knob);   // the next control moved in the plugin's window is linked
    void cancelLinking();
    int getLinkingKnob() const noexcept { return linking.load(); }
    void clearLink (int knob);

    // Local control inspection and edits for a hosted plugin's own parameters. Message thread.
    struct HostedParamInfo
    {
        int index = -1;
        juce::String id;
        juce::String name;
        float value = 0.0f;
        juce::String text;
        bool automatable = true;
        int linkedKnob = -1;
    };
    std::vector<HostedParamInfo> listHostedParams (const juce::String& search = {}, int limit = 50) const;
    bool setHostedParam (int index, float normalizedValue, juce::String& outError, int* outLinkedKnob = nullptr);
    bool setHostedParamByNameOrId (const juce::String& nameOrId, float normalizedValue, int& outIndex,
                                   juce::String& outError, int* outLinkedKnob = nullptr);

    // The plugin's own window.
    void openWindow();
    void closeWindow();
    bool isWindowOpen() const noexcept { return window != nullptr; }

    std::function<void()> onChange;              // status, links or delay changed (message thread)
    std::function<void (AmpCurve)> onCurve;      // a measured level curve; empty: not measured
    std::function<void()> onSettingsChanged;     // the user changed the plugin's settings or a link
    std::function<void()> onBeforeLinkCreated;   // right before Link mode saves a new knob link (for undo)
    std::function<void()> onLinkCreated;         // right after Link mode saved a new knob link (for undo)

    // Audio thread: the DAW's position for this block, passed on to the plugin.
    void setBlockPosition (const juce::Optional<juce::AudioPlayHead::PositionInfo>&) noexcept;

    // Audio thread (phase 5b): while A/B morph runs between identical plugins, drive matching
    // linked knobs smoothly without echoing back to DAW knobs or dirtying unlinked plugin state.
    void setMorphKnobs (const std::array<float, numKnobs>& values, uint8_t driveMask,
                        const std::array<float, numKnobs>& restoreValues) noexcept;
    void clearMorphKnobs (const std::array<float, numKnobs>& restoreValues) noexcept;

    // Increments whenever a non-linked control or whole-state change occurs in this plugin
    // (message or audio thread; used to detect whether A and B still share identical unlinked state).
    unsigned int getUnlinkedChangeCount() const noexcept { return unlinkedChanges.load (std::memory_order_relaxed); }
    std::function<void()> onUnlinkedChange;      // an unlinked parameter or program changed (message thread)

    // ExternalProcessor (audio thread).
    bool process (juce::AudioBuffer<float>& io, int n, bool mono, int offset) noexcept override;

    // For the tests: the instance that plays now (message thread), and a wait for loads.
    juce::AudioPluginInstance* getInstance() const noexcept;
    bool isMeasuring() const noexcept { return measuring.load(); }

private:
    struct Live;
    class PlayHead;
    class Measurer;

    void finishLoad (std::unique_ptr<juce::AudioPluginInstance>, const juce::String& loadError, int generation,
                     const juce::String& pedalLine, bool fromProject, bool quiet);
    void prepareLive (Live&);
    void prepareOwnedNow();
    void install (std::unique_ptr<Live>);
    bool swapOutAndWait (Live&);
    void clearPendingPedal();
    void endKnobGestures();
    void syncKnobsFromPlugin (juce::uint32 now);
    void sweepRetired();
    void resolveLinks (Live&, bool preferHostKnobs = false);
    void resolveLink (Live&, int knob, bool preferHostKnobs = false);
    void resetMorphState() noexcept;
    bool isMorphActiveOrQuiet() const noexcept;
    void refreshCache();
    void setStatus (Status, const juce::String& message = {});
    void startMeasure();
    void finishMeasure (AmpCurve, bool ok, bool timedOut, bool stale);
    void changed();

    // juce::AudioProcessorListener: may be called on any thread, so they only set atomics.
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float value) override;
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override;

    void timerCallback() override;

    // The load pedal: a line per load under way, "id<tab>token". A line left by an earlier run
    // of the DAW means a crash; lines of loads under way in this DAW do not count (the same
    // plugin can load in both slots at once).
    juce::File pedalFile() const;
    bool pedalHas (const juce::String& id) const;
    juce::String pedalStart (const juce::String& id) const;   // returns the line
    void pedalEnd (const juce::String& line) const;
    void pedalClearStale (const juce::String& id) const;

    const juce::String title;
    const int slotIdx;
    const bool measures;
    PluginList& pluginList;
    std::shared_ptr<std::atomic<bool>> alive;
    std::atomic<bool> active { true };
    bool syncingFromPlugin = false;
    std::atomic<bool> quietKnobSync { false };

    std::atomic<double> rate { 0.0 };        // written by prepare, from any thread
    std::atomic<bool> offline { false };
    std::atomic<bool> holdSilent { false };  // a prepare from another thread waits for the message thread
    std::atomic<bool> resetPending { false };

    std::atomic<Status> status { Status::empty };
    juce::PluginDescription description;
    juce::String error;
    int loadGeneration = 0;
    juce::String loadingPedal;          // the newest load's line in the load pedal file
    juce::String pendingPedal;          // loaded: its pedal line goes once it has played a little
    juce::uint32 pendingSince = 0;
    juce::uint32 quietUntil = 0;        // a project's own load is not a change by the user
    juce::MemoryBlock projectState;     // the saved settings, kept while missing, failed or loading
    juce::MemoryBlock cachedState;      // the last settings read on the message thread
    juce::CriticalSection cacheLock;    // guards both, as a save can come from any thread
    std::atomic<bool> stateDirty { false };
    std::atomic<double> tailSeconds { 0.0 };

    std::unique_ptr<Live> owned;                 // what `current` points to
    std::vector<std::unique_ptr<Live>> retired;  // swapped out, deleted once the audio thread let go
    std::atomic<Live*> current { nullptr };
    std::atomic<Live*> inUse { nullptr };
    std::atomic<int> activeLatency { 0 };
    std::unique_ptr<PlayHead> playHead;
    Live* heard = nullptr;      // audio thread: the plugin heard last, for a fade-in on a new one
    float fadeIn = 1.0f;
    float fadeOut = 1.0f;       // audio thread: falls to 0 before the plugin is prepared again
    std::atomic<bool> fadeOutWanted { false }, fadedOut { false }, fadeInWanted { false };
    juce::uint32 relatchSince = 0;   // a new delay waits for the fade out (message thread)

    std::array<juce::RangedAudioParameter*, numKnobs> knobs {};
    std::array<Link, numKnobs> links;
    std::array<std::atomic<int>, numKnobs> linkIndex;          // the plugin's parameter index, or -1
    std::array<std::atomic<float>, numKnobs> fromPlugin;        // the linked control's newest value
    std::array<std::atomic<bool>, numKnobs> fromPluginNew;
    std::array<std::atomic<float>, numKnobs> pushedToKnob;      // the value the timer gave the DAW knob
    std::array<std::atomic<bool>, numKnobs> pluginGestureBegan, pluginGestureEnded;
    std::array<bool, numKnobs> knobInGesture {}, gestureFromPlugin {};   // message thread
    std::array<juce::uint32, numKnobs> knobMovedAt {};
    // Phase 5b: morph-driven linked knobs (audio thread -> listener/timer via atomics).
    std::array<float, numKnobs> morphTargetValues {};
    std::array<float, numKnobs> morphRestoreValues {};
    std::atomic<uint8_t> morphDriveMask { 0 };
    std::atomic<uint8_t> morphWasDrivenMask { 0 };
    std::array<std::atomic<bool>, numKnobs> morphDriving {};
    std::array<std::atomic<bool>, numKnobs> morphJustEnded {};
    std::array<std::atomic<bool>, numKnobs> morphQuietActive {};
    std::array<std::atomic<float>, numKnobs> lastMorphSent {};
    std::array<std::atomic<float>, numKnobs> morphPendingRestoreVal {};
    std::atomic<uint8_t> morphRestorePendingMask { 0 };
    std::array<juce::uint32, numKnobs> morphQuietUntil {};
    std::atomic<unsigned int> unlinkedChanges { 0 };
    unsigned int lastReportedUnlinked = 0;
    std::atomic<int> linking { -1 }, touchedByGesture { -1 }, touchedByValue { -1 };
    std::atomic<juce::uint32> lastPluginChange { 0 };
    std::atomic<unsigned int> soundChanges { 0 };

    std::unique_ptr<PluginWindow> window;

    std::unique_ptr<juce::AudioPluginInstance> measureCopy;
    std::unique_ptr<Measurer> measurer;
    std::atomic<bool> measuring { false };
    juce::uint32 measuredAt = 0;
    juce::uint32 deferredMeasureAt = 0;
    bool needsMeasureWhenActive = false;
    AmpCurve pendingReadyCurve;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostedSlot)
};
} // namespace splitmix::host
