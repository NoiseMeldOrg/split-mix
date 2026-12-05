#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "History.h"
#include "Midi.h"
#include "Presets.h"
#include "Session.h"
#include "control/LocalControl.h"
#include "engine/Engine.h"
#include "engine/UserSounds.h"
#include "host/HostedSlot.h"
#include "host/PluginList.h"
#include "host/Slots.h"

#include <array>
#include <vector>

// Split Mix: one sound, played clean, through an amp and through a room.
// The sound itself is in engine/; this class connects it to the DAW. Since phase 4 it also holds
// the Amp and Room slots: the user's own plugins (host/HostedSlot) and files (engine/UserSounds).
// Phase 5 adds A/B sides, per-side undo/redo, presets and MIDI learn (Session).
class SplitMixProcessor final : public juce::AudioProcessor,
                                public splitmix::host::Slots,
                                public splitmix::Session,
                                private juce::AudioProcessorListener,
                                private juce::Timer
{
public:
    SplitMixProcessor();
    ~SplitMixProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    // Bypass is a Split Mix parameter (getBypassParameter), so every DAW calls processBlock
    // and leaves the bypass to it. processBlockBypassed is never called; do not override it.
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }   // for MIDI learn in phase 5
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // The longest built-in room rings about 3 s; the user's own plugins add their own tails.
    double getTailLengthSeconds() const override;

    // One program. Presets are Split Mix's own, in phase 5.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    void updateTrackProperties (const TrackProperties& properties) override;

    juce::String getTrackName() const;
    splitmix::Engine::MetersSnapshot readMetersSnapshot() const noexcept { return engine.readMetersSnapshot(); }
    splitmix::control::LocalControl* getLocalControl() noexcept { return localControl.get(); }
    void refreshLocalControl() { if (localControl != nullptr) localControl->refreshEnabled (true); }
    void syncInactiveSideKnob (int side, int layer, int knobIndex, float normalizedValue);

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass; }

    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }

    // The saved state carries this number, so a later version can read an older project.
    // 2 (phase 3b): "Amp low cut" became "Amp filter". An older project's low cut is dropped,
    // and its Amp filter starts in the middle (flat).
    // 3 (phase 4): the slots (the user's plugins with their settings and knob links, and the
    // user's files) are saved too, after the XML, as binary parts (see getStateInformation).
    // An older project loads with built-in slots.
    // 4 (phase 5): A and B sides (heard="A|B", optional <SIDE> child for the unheard side),
    // preset name and edited mark. Version 3 and older load as side A only.
    // 5 (phase 5b): A/B morph parameter (ab_morph) and optional same-plugin unlinked-state flags.
    // Version 4 projects with heard="B" initialize ab_morph to 100%, others to 0%.
    // 6 (phase 5c): Independent pre-fader Room send throws (room_send_clean, room_send_amp).
    // Version 5 and older projects with room_hears="Amp and clean" (or amp_on=0) migrate room_send_clean to 100%.
    static constexpr int stateVersion = 6;

    // Reads a saved project: its XML, and (from phase 4 on) its binary parts. A project from
    // before phase 4 is JUCE's plain XML block. Returns nullptr when it is neither.
    static std::unique_ptr<juce::XmlElement> readProject (const void* data, int sizeInBytes,
                                                          juce::Array<juce::MemoryBlock>* parts = nullptr);

    // Slots (see host/Slots.h). Message thread.
    Info getSlotInfo (int layer) const override;
    juce::PluginDescription getPluginDescription (int layer) const override { return slotFor (layer).getDescription(); }
    splitmix::host::PluginList& getPluginList() override { return *pluginList; }
    void useBuiltIn (int layer) override;
    void loadPlugin (int layer, const juce::PluginDescription&) override;
    void loadFile (int layer, const juce::File&) override;
    void removeFromSlot (int layer) override;
    void openPluginWindow (int layer) override;
    void loadCabFile (const juce::File&) override;
    juce::String getCabFileName() const override;
    KnobInfo getKnobInfo (int layer, int knob) const override;
    void startLinking (int layer, int knob) override;
    void cancelLinking (int layer) override;
    void clearLink (int layer, int knob) override;
    juce::String takeSlotMessage() override;
    int getSlotChangeCount() const override { return slotChanges.load(); }

    // Closes the user's plugin windows (when Split Mix's own window closes).
    void closePluginWindows();

    // Session (phase 5 + 5b: A/B morph, undo/redo, presets, MIDI learn). Message thread.
    int getHeardSide() const override { return heardSide.load (std::memory_order_relaxed); }
    bool hasSideB() const override { return sideBCreated.load (std::memory_order_relaxed); }
    void hearSide (int sideIndex) override { setEditSide (sideIndex, true); }
    void setEditSide (int sideIndex, bool snapMorph) override;
    void ensureSideB() override;
    float getSideParamValue (int side, const juce::String& paramId) const override;
    juce::String getOtherSlotName (int layer) const override;
    bool canUndo() const override;
    bool canRedo() const override;
    void undo() override;
    void redo() override;
    void beginUndoGroup() override;
    void endUndoGroup() override;
    std::vector<PresetEntry> getPresets() const override;
    juce::String getCurrentPresetName() const override;
    bool isCurrentPresetEdited() const override;
    void loadPreset (const juce::String& id) override;
    void stepPreset (int delta) override;
    juce::String savePreset() override;
    juce::String savePresetAsNew() override;
    juce::String renamePreset (const juce::String& id, const juce::String& newName) override;
    bool deletePreset (const juce::String& id, juce::String& outMessage) override;
    bool undoDeletePreset() override;
    void revealPresetFolder() override;
    void refreshPresets() override;
    std::vector<MidiLinkInfo> getMidiLinks() const override;
    juce::String getMidiLinkLabel (const juce::String& paramId) const override;
    juce::String getMidiLearningParam() const override;
    bool isMidiLearnHintDue() const override;
    void startMidiLearn (const juce::String& paramId) override;
    void cancelMidiLearn() override;
    void clearMidiLink (const juce::String& paramId) override;
    void clearAllMidiLinks() override;
    int getSessionChangeCount() const override { return sessionChanges.load (std::memory_order_relaxed); }

    // For the tests: the slot of a layer (heard side, or explicit side 0=A / 1=B), and file state.
    splitmix::host::HostedSlot& getHostedSlot (int layer) { return slotFor (layer); }
    splitmix::host::HostedSlot& getHostedSlot (int side, int layer)
    {
        return slotIndex (layer) == 0 ? sides[(size_t) juce::jlimit (0, 1, side)]->amp
                                      : sides[(size_t) juce::jlimit (0, 1, side)]->room;
    }
    bool isReadingFile() const noexcept { return filesReading.load() > 0; }

    float getLevelMatchDb() const noexcept { return engine.getLevelMatchDb(); }
    // For the tests: how many seconds of sound Level match's measurements hold (see Engine.h).
    float getLevelMatchMeasuredSeconds() const noexcept { return engine.getLevelMatchMeasuredSeconds(); }

    // For the meters on the screen: the loudest sample of each channel since the last call.
    std::array<float, 2> takePeaks (bool output) noexcept { return engine.takePeaks (output); }
    // For the meters of the mix bars, and the display across the top (phase 3b).
    std::array<std::array<float, 2>, 3> takeLayerPeaks() noexcept { return engine.takeLayerPeaks(); }
    juce::uint32 readScope (const std::array<float*, 4>& dest, int count) const noexcept { return engine.readScope (dest, count); }
    double getScopeRate() const noexcept { return engine.getSampleRate(); }

    // The extra outputs: one switch per layer, in the settings sheet. Off by default, and
    // saved with the project. A switch that is on sends its layer to its own output, when the
    // DAW shows that output. These are not DAW parameters.
    bool isExtraOutputOn (int layer) const noexcept { return extraOutputOn[(size_t) layer].load (std::memory_order_relaxed); }
    void setExtraOutputOn (int layer, bool shouldBeOn);

private:
    static BusesProperties makeBuses();

    // What a slot holds, on the message thread. `files[0]` is the amp's capture, `files[1]` the
    // room's recording; each keeps its compressed copy for the project.
    struct SlotFile
    {
        std::shared_ptr<const splitmix::UserCapture> capture;
        std::shared_ptr<const splitmix::UserImpulse> impulse;
        juce::String name;
        juce::MemoryBlock packed;   // the file, compressed, as the project keeps it
        bool reading = false;
        juce::String problem;
    };

    struct Side
    {
        explicit Side (splitmix::host::PluginList& list)
            : amp ("Amp", 0, true, list), room ("Room", 1, false, list) {}

        splitmix::host::HostedSlot amp, room;
        std::array<splitmix::Source, 2> sources { splitmix::Source::builtIn, splitmix::Source::builtIn };
        std::array<SlotFile, 2> files;
        SlotFile cabFile;
        float cabKeep = -1.0f;   // the Cab a user's amp plugin turned off, to bring back; -1: none
        splitmix::AmpCurve pluginCurve;
        // Stored parameter values when this side is NOT heard (indexed by allIdsInOrder(), Bypass & A/B morph ignored).
        std::vector<float> params;

        // Lock-free mirror of `params`, read by the audio thread for the non-edited side during A/B morph.
        struct AtomicParams
        {
            std::array<std::atomic<float>, 3> level {}, mute {}, solo {}, pan {}, width {};
            std::atomic<float> input { 0.0f }, output { 0.0f }, levelMatch { 1.0f };
            std::atomic<float> ampOn { 1.0f }, roomOn { 1.0f };
            std::atomic<float> ampFilter { 0.0f }, drive { 0.0f }, ampTone { 0.0f }, cab { 2.0f };
            std::atomic<float> ampFlip { 0.0f }, ampStereo { 0.0f }, ampModel { 0.0f };
            std::atomic<float> roomSize { 50.0f }, roomDistance { 9.0f }, roomTone { 0.0f };
            std::atomic<float> roomFlip { 0.0f }, roomModel { 0.0f };
            std::atomic<float> roomFilter { 0.0f }, roomStretch { 100.0f };
            std::atomic<float> roomSendClean { 0.0f }, roomSendAmp { 100.0f };
            std::array<std::atomic<float>, splitmix::host::HostedSlot::numKnobs> ampKnob {}, roomKnob {};
        } atomicParams;

        // Read by the audio thread at the start of each block (lock-free).
        std::array<std::atomic<int>, 2> atomicSource { 0, 0 };
        std::array<std::atomic<bool>, 2> atomicPlays { true, true };
        std::atomic<int> captureLatency { 0 };
        std::atomic<bool> cabFileReady { false };
        std::array<std::atomic<uint32_t>, 2> atomicFileId { 0, 0 };
        std::atomic<uint32_t> atomicCabFileId { 0 };
        // Message thread: identical token on A & B means their unlinked plugin state still matches.
        std::array<uint64_t, 2> unlinkedStateToken { 1, 1 };

        splitmix::host::HostedSlot& slot (int idx) noexcept { return idx == 0 ? amp : room; }
        const splitmix::host::HostedSlot& slot (int idx) const noexcept { return idx == 0 ? amp : room; }
    };

    static int slotIndex (int layer) noexcept { return layer == splitmix::room ? 1 : 0; }
    Side& currentSide() noexcept { return *sides[(size_t) heardSide.load (std::memory_order_relaxed)]; }
    const Side& currentSide() const noexcept { return *sides[(size_t) heardSide.load (std::memory_order_relaxed)]; }
    splitmix::host::HostedSlot& slotFor (int layer) { return currentSide().slot (slotIndex (layer)); }
    const splitmix::host::HostedSlot& slotFor (int layer) const { return currentSide().slot (slotIndex (layer)); }

    void setSource (int layer, splitmix::Source);
    void updateEngineSlots();
    void updateSideAtomics (Side&);
    void updateCaptureLatencies();
    void slotChanged();
    void markProjectChanged();
    void message (const juce::String&);
    void cabOffForPlugin();
    void cabBackFromPlugin();
    void setFile (int sideIdx, int layer, std::shared_ptr<const splitmix::UserCapture>, std::shared_ptr<const splitmix::UserImpulse>,
                  const juce::String& name, juce::MemoryBlock packed);
    void setCabFile (int sideIdx, std::shared_ptr<const splitmix::UserImpulse>, const juce::String& name, juce::MemoryBlock packed);
    void readFileInBackground (int layer, const juce::File&, bool cab);
    void captureSideParams (Side&) const;
    void syncSideAtomicParams (Side&) const;
    std::vector<float> captureCurrentParams() const;
    void applyParamsVector (const std::vector<float>& values, bool includeAbMorph = false);
    void applySideParams (const Side&);
    void snapAbMorphToSide (int sideIndex);
    splitmix::History::Snapshot captureFullSideSnapshot (int sideIdx);
    void applyHistorySnapshot (const splitmix::History::Snapshot&);
    void finishHearSide (int sideIndex, bool snapMorph);
    void appendSideXml (juce::XmlElement& parent, const Side& side, juce::Array<juce::MemoryBlock>& parts,
                        bool includeParams, bool includeAbMorph = false) const;
    void restoreOneSide (int sideIdx, Side& side, const juce::XmlElement& container, const juce::Array<juce::MemoryBlock>& parts,
                         bool isHeard, bool quiet);
    juce::MemoryBlock capturePresetPayload();
    bool applyPresetPayload (const juce::MemoryBlock& payload, juce::String& error);
    void applyBuiltInPreset (const splitmix::Presets::BuiltIn&);
    void markPresetEdited();
    void rebuildRecord();
    void restoreSlots (const juce::XmlElement& slots, const juce::Array<juce::MemoryBlock>& parts);
    void timerCallback() override;

    // AudioProcessorListener (audioProcessorParameterChanged runs on the audio thread during DAW automation).
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float value) override;
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessor::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override;

    // The parameters' values, read once per block on the audio thread.
    // `outLiveSide`: optional output receiving the consistent liveParamSide snapshot used.
    splitmix::EngineParams readParams (int* outLiveSide = nullptr) const noexcept;

    juce::AudioProcessorValueTreeState state;
    juce::AudioParameterBool* bypass = nullptr;      // for the DAW, through getBypassParameter

    struct RawParameters
    {
        std::array<std::atomic<float>*, 3> level {}, mute {}, solo {}, pan {}, width {};
        std::atomic<float>* input = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* levelMatch = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* ampOn = nullptr;
        std::atomic<float>* roomOn = nullptr;
        std::atomic<float>* ampFilter = nullptr;
        std::atomic<float>* roomFilter = nullptr;
        std::atomic<float>* roomStretch = nullptr;
        std::atomic<float>* drive = nullptr;
        std::atomic<float>* ampTone = nullptr;
        std::atomic<float>* cab = nullptr;
        std::atomic<float>* ampFlip = nullptr;
        std::atomic<float>* ampStereo = nullptr;
        std::atomic<float>* ampModel = nullptr;
        std::atomic<float>* roomSize = nullptr;
        std::atomic<float>* roomDistance = nullptr;
        std::atomic<float>* roomTone = nullptr;
        std::atomic<float>* roomFlip = nullptr;
        std::atomic<float>* roomModel = nullptr;
        std::atomic<float>* abMorph = nullptr;
        std::atomic<float>* roomSendClean = nullptr;
        std::atomic<float>* roomSendAmp = nullptr;
        std::array<std::atomic<float>*, splitmix::host::HostedSlot::numKnobs> ampKnob {}, roomKnob {};
    } raws;

    std::array<std::atomic<bool>, splitmix::numLayers> extraOutputOn { false, false, false };
    // Each switch fades its output in and out over about 30 ms, so it never clicks.
    std::array<juce::SmoothedValue<float>, splitmix::numLayers> extraOutputGain;

    splitmix::Engine engine;

    // The slots (phase 4) and A/B sides (phase 5/5b). Both sides live for the processor's full
    // lifetime so audio-thread pointers in Engine never dangle.
    juce::SharedResourcePointer<splitmix::host::PluginList> pluginList;
    std::array<std::unique_ptr<Side>, 2> sides;
    std::atomic<int> heardSide { 0 };
    // Which side the audio thread reads live from APVTS: 0 = A, 1 = B, -1 = both from atomicParams
    // while APVTS is being rewritten during a side switch or preset/project restore.
    std::atomic<int> liveParamSide { 0 };
    std::atomic<bool> sideBCreated { false };
    // True only when Side B is created, its atomics are populated, and neither Side B slot is loading.
    std::atomic<bool> sideBReady { false };
    bool sideBInitialLoading = false;   // message thread: true only during lazy Side B clone of async plugins
    std::atomic<int> builtInAmpLatency { 0 };
    std::array<std::atomic<bool>, 2> atomicSamePlugin { false, false };
    std::array<std::atomic<uint8_t>, 2> atomicSharedLinkMask { 0, 0 };
    uint32_t nextFileId = 1;
    uint64_t nextUnlinkedToken = 1;
    int pendingSide = -1;   // message thread: waiting for an async plugin on B to finish loading
    bool pendingSnapMorph = true;
    bool wasScanningPlugins = false;

    // Phase 5: per-side undo/redo, presets and MIDI learn.
    int bypassParamIndex = -1;
    int suppressHistory = 0;                          // message thread only
    std::atomic<int> suppressPresetEdited { 0 };
    std::atomic<bool> presetDirtyFromParam { false };
    splitmix::History history;
    splitmix::Presets presets;
    juce::SharedResourcePointer<splitmix::MidiMap> midiMap;
    splitmix::MidiRouter midiRouter;
    std::atomic<int> sessionChanges { 0 };

    // The slots as the project keeps them, rebuilt on the message thread at each change, so a
    // save from any thread has them (the user's plugins' own settings are added at save time).
    // A project loaded from another thread keeps its record until the message thread restores it.
    juce::CriticalSection recordLock;
    std::unique_ptr<juce::XmlElement> slotsRecord;
    juce::Array<juce::MemoryBlock> recordParts;
    int recordHeardSide = 0;
    bool recordSideBCreated = false;
    juce::String recordPresetName;
    bool recordPresetEdited = false;
    bool restorePending = false;
    std::atomic<int> restoreGeneration { 0 };

    juce::StringArray messages;
    std::atomic<int> slotChanges { 0 }, soundSlotChanges { 0 }, filesReading { 0 };
    // Per slot (amp, room, cab file): the newest request. A file read that ends after a later
    // choice (another file, a plugin, a project's load) is dropped (review finding 10).
    std::array<int, 3> fileRequests {};
    void dropFileReads (int which);
    juce::ThreadPool fileReader { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    mutable juce::SpinLock trackNameLock;
    juce::String trackName;
    std::unique_ptr<splitmix::control::LocalControl> localControl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SplitMixProcessor)
};
