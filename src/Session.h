#pragma once

#include <juce_core/juce_core.h>

#include <vector>

namespace splitmix
{
// What the screen asks of the processor for presets, undo and redo, A and B, and MIDI learn
// (phase 5). SplitMixProcessor implements it; the screen tests can use the real processor or a
// stand-in. Message thread only.
class Session
{
public:
    virtual ~Session() = default;

    // A and B
    virtual int getHeardSide() const = 0;         // 0 = A, 1 = B (the active editing side)
    virtual bool hasSideB() const = 0;
    virtual void hearSide (int side) = 0;
    virtual void setEditSide (int side, bool snapMorph) = 0;
    virtual void ensureSideB() = 0;
    virtual float getSideParamValue (int side, const juce::String& paramId) const = 0;
    virtual juce::String getOtherSlotName (int layer) const = 0;

    // Undo and redo (one list per side)
    virtual bool canUndo() const = 0;
    virtual bool canRedo() const = 0;
    virtual void undo() = 0;
    virtual void redo() = 0;
    virtual void beginUndoGroup() = 0;
    virtual void endUndoGroup() = 0;

    // Presets
    struct PresetEntry
    {
        juce::String id;        // "builtin:<name>" or "user:<name>"
        juce::String name;
        bool own = false;       // true = user file on disk, false = built-in
        bool current = false;
        bool edited = false;
    };
    virtual std::vector<PresetEntry> getPresets() const = 0;
    virtual juce::String getCurrentPresetName() const = 0;
    virtual bool isCurrentPresetEdited() const = 0;
    virtual void loadPreset (const juce::String& id) = 0;
    virtual void stepPreset (int delta) = 0;              // -1 or +1, wraps
    virtual juce::String savePreset() = 0;                // message for the toast
    virtual juce::String savePresetAsNew() = 0;           // message for the toast
    virtual juce::String renamePreset (const juce::String& id, const juce::String& newName) = 0;   // empty on success, else error
    virtual bool deletePreset (const juce::String& id, juce::String& outMessage) = 0;
    virtual bool undoDeletePreset() = 0;
    virtual void revealPresetFolder() = 0;
    virtual void refreshPresets() = 0;

    // MIDI learn
    struct MidiLinkInfo
    {
        juce::String paramId;
        juce::String controlLabel;   // e.g. "Amp level", "Clean mute"
        juce::String messageLabel;   // e.g. "CC 21", "CC 21, ch 2", "Note C3"
    };
    virtual std::vector<MidiLinkInfo> getMidiLinks() const = 0;
    virtual juce::String getMidiLinkLabel (const juce::String& paramId) const = 0;   // empty when not linked
    virtual juce::String getMidiLearningParam() const = 0;                           // empty when not learning
    virtual bool isMidiLearnHintDue() const = 0;                                     // true after 5 s with no MIDI
    virtual void startMidiLearn (const juce::String& paramId) = 0;
    virtual void cancelMidiLearn() = 0;
    virtual void clearMidiLink (const juce::String& paramId) = 0;
    virtual void clearAllMidiLinks() = 0;

    // Bumps on any change to presets, undo/redo, A/B or MIDI links so the screen redraws.
    virtual int getSessionChangeCount() const = 0;
};
} // namespace splitmix
