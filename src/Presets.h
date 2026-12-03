#pragma once

#include "Session.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <map>
#include <optional>
#include <vector>

namespace splitmix
{
// Split Mix preset library (phase 5): built-in presets plus user `.splitmix` files on disk,
// safe atomic saves/renames/trashing, in-memory edited-preset snapshots, and validation before load.
// Message thread only.
class Presets
{
public:
    static constexpr const char* extension = ".splitmix";
    static constexpr int presetFormatVersion = 1;

    struct Options
    {
        juce::File folder;                 // empty: platform default preset folder
        bool permanentDelete = false;      // tests only: delete instead of filling the Trash
    };

    Presets();
    explicit Presets (Options);

    // Tests call this before constructing processors so no test touches the user's real presets.
    static void useOptionsForTests (Options);
    static void clearTestOptions();
    static juce::File defaultFolder();

    // Cross-platform name validation (new names: Save As and Rename target).
    static bool isValidName (const juce::String& name, juce::String& whyNot);

    // Built-in preset names and parameter maps.
    struct BuiltIn
    {
        juce::String name;
        std::vector<std::pair<const char*, float>> values;   // overrides on top of createLayout() defaults
    };
    static const std::vector<BuiltIn>& builtIns();
    static bool isBuiltInName (const juce::String& name);

    // Rescan user `.splitmix` files on disk (natural, case-insensitive sort).
    void refresh();

    std::vector<Session::PresetEntry> list() const;
    juce::String currentId() const noexcept { return activeId; }
    juce::String currentName() const;
    bool isCurrentEdited() const noexcept { return activeEdited; }

    // Set current selection metadata (e.g. when restoring a DAW project).
    void setProjectSelection (const juce::String& presetName, bool edited);
    void markEdited();
    void clearEditedMemory();

    // Callbacks provided by SplitMixProcessor to serialize/deserialize the full A+B sound
    // (excluding Bypass and extra outputs) into an SMX1 payload with root <SplitMixPreset>.
    using CaptureFn = std::function<juce::MemoryBlock()>;
    using ApplyPayloadFn = std::function<bool (const juce::MemoryBlock& payload, juce::String& error)>;
    using ApplyBuiltInFn = std::function<void (const BuiltIn&)>;

    bool load (const juce::String& id, const CaptureFn& captureCurrent,
               const ApplyPayloadFn& applyPayload, const ApplyBuiltInFn& applyBuiltIn, juce::String& outMessage);
    bool step (int delta, const CaptureFn& captureCurrent,
               const ApplyPayloadFn& applyPayload, const ApplyBuiltInFn& applyBuiltIn, juce::String& outMessage);

    juce::String save (const CaptureFn& captureCurrent);
    juce::String saveAsNew (const CaptureFn& captureCurrent);
    juce::String rename (const juce::String& id, const juce::String& newName);
    bool remove (const juce::String& id, juce::String& outMessage);
    bool undoRemove (const ApplyPayloadFn& applyPayload);

    void revealFolder() const;
    const juce::File& getFolder() const noexcept { return options.folder; }

    // Safe file helpers exposed for direct unit testing.
    static bool writeFileAtomically (const juce::File& target, const juce::MemoryBlock& bytes);
    static bool validatePresetXml (const juce::XmlElement& xml, const juce::AudioProcessorValueTreeState& apvts, juce::String& error);

private:
    struct UserPreset
    {
        juce::String id;      // "user:<name>"
        juce::String name;    // file name without extension
        juce::File file;
    };

    struct DeletedBackup
    {
        juce::String name;
        juce::File file;
        juce::MemoryBlock bytes;
        bool hadEdited = false;
        bool wasActiveEdited = false;
        juce::MemoryBlock editedBytes;
    };

    static juce::String builtInId (const juce::String& name) { return "builtin:" + name; }
    static juce::String userId (const juce::String& name) { return "user:" + name; }

    const BuiltIn* findBuiltIn (const juce::String& id) const;
    const UserPreset* findUser (const juce::String& id) const;
    bool nameExistsIgnoringCase (const juce::String& name, const juce::File* ignoreFile = nullptr) const;
    juce::String nextCopyName (const juce::String& baseName) const;
    static bool renameFileSafely (const juce::File& src, const juce::File& dst);
    static bool trashFileSafely (const juce::File& file, bool permanentDelete);

    Options options;
    std::vector<UserPreset> userPresets;
    juce::String activeId;
    bool activeEdited = false;
    std::map<juce::String, juce::MemoryBlock> editedMemory;
    std::optional<DeletedBackup> lastDeleted;
};
} // namespace splitmix
