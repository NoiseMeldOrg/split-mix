#pragma once

#include "Session.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <vector>

namespace splitmix
{
// Learnable controls and MIDI learn (phase 5).
//
// MidiMap (one SharedResourcePointer per process) holds the persistent links in
// "Noise Meld/Split Mix MIDI.xml" beside the settings file, plus lock-free 16x128 lookup
// tables for the audio thread.
//
// MidiRouter (one per SplitMixProcessor instance) handles audio-thread MIDI inspection
// (zero locks, zero allocations) and message-thread parameter gestures and Learn state, so
// MIDI on one track never drives a Split Mix on another track.

namespace midi
{
enum class Kind { continuous, toggle, stepCab };

struct ControlSpec
{
    const char* paramId;
    const char* label;
    Kind kind;
};

static constexpr int numControls = 28;
const std::array<ControlSpec, numControls>& controls() noexcept;
int indexForParam (const juce::String& paramId) noexcept;
} // namespace midi

//==============================================================================
class MidiMap final
{
public:
    struct Link
    {
        bool linked = false;
        bool isNote = false;
        int channel = 1;     // 1 to 16
        int number = 0;      // CC 0..119 or Note 0..127

        juce::String label() const;
    };

    MidiMap();
    explicit MidiMap (juce::File file);

    // Tests call this before constructing processors so tests never touch the user's MIDI links.
    static void useFileForTests (juce::File file);
    static void clearTestFile();
    static juce::File defaultFile();

    // Message thread.
    void reloadIfChanged (bool force = false);
    void setLink (int controlIndex, Link link);
    void clearLink (int controlIndex);
    void clearAll();

    Link getLink (int controlIndex) const;
    std::vector<Session::MidiLinkInfo> listLinks() const;
    int getRevision() const noexcept { return revision.load (std::memory_order_relaxed); }

    // Audio thread (lock-free, 0-based channel 0..15, CC 0..119, Note 0..127).
    int lookupCc (int channel0, int cc) const noexcept
    {
        return ccTarget[(size_t) channel0][(size_t) cc].load (std::memory_order_relaxed);
    }
    int lookupNote (int channel0, int note) const noexcept
    {
        return noteTarget[(size_t) channel0][(size_t) note].load (std::memory_order_relaxed);
    }

private:
    void loadFromDisk();
    juce::MemoryBlock serializeLocked() const;
    void writeBytesToDisk (const juce::MemoryBlock& bytes);
    void rebuildTables();

    juce::File file;
    mutable juce::CriticalSection lock;
    std::array<Link, midi::numControls> links {};
    juce::Time lastMtime;
    juce::uint32 lastPollMs = 0;
    std::atomic<int> revision { 0 };

    std::array<std::array<std::atomic<int>, 128>, 16> ccTarget;
    std::array<std::array<std::atomic<int>, 128>, 16> noteTarget;
};

//==============================================================================
class MidiRouter final
{
public:
    MidiRouter();

    // Audio thread (called from processBlock BEFORE midi.clear()). Zero locks, zero allocations.
    void processMidi (const juce::MidiBuffer& midi, const MidiMap& map) noexcept;

    // Message thread (called at 30 Hz from the processor's timer). Returns true if Learn completed
    // or the map reloaded from another instance.
    bool tick (juce::AudioProcessorValueTreeState& apvts, MidiMap& map);
    void endAllGestures (juce::AudioProcessorValueTreeState& apvts);

    // Message thread: Learn state for this instance.
    void startLearn (const juce::String& paramId, MidiMap& map);
    void cancelLearn();
    juce::String getLearningParam() const;
    bool isLearnHintDue() const;

private:
    // Audio-thread only: previous CC value per (channel, cc) for rising-edge detection (<64 -> >=64).
    std::array<std::array<juce::uint8, 128>, 16> prevCc {};

    // Per-control lock-free hand-off from audio thread to message thread.
    std::array<std::atomic<float>, midi::numControls> pendingValue;
    std::array<std::atomic<juce::uint32>, midi::numControls> pendingSeq;
    std::array<std::atomic<int>, midi::numControls> pendingPresses;

    // Message thread state for continuous gestures.
    std::array<juce::uint32, midi::numControls> appliedSeq {};
    std::array<bool, midi::numControls> inGesture {};
    std::array<juce::uint32, midi::numControls> lastMovedAt {};

    // Learn hand-off (written by message thread, captured by audio thread).
    std::atomic<int> learningControl { -1 };
    std::atomic<juce::uint32> learnGen { 0 };
    std::atomic<bool> learnedReady { false };
    std::atomic<int> learnedControl { -1 };
    std::atomic<juce::uint32> learnedGen { 0 };
    std::atomic<bool> learnedIsNote { false };
    std::atomic<int> learnedChannel { 1 };
    std::atomic<int> learnedNumber { 0 };
    juce::uint32 learnStartedAt = 0;
    int seenMapRevision = -1;
};
} // namespace splitmix
