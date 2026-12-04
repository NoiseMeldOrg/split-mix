#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <optional>

// The plugins on this computer that a slot can load: effects only, VST3 on every system and AU on
// the Mac. Each plugin is checked by the scanner helper (tools/scanner/), in a process of its own,
// so a plugin that crashes or hangs while it is checked takes only the helper down. Such a plugin
// is skipped and remembered.
//
// The list lives in "Split Mix plugins.xml" beside the settings file, shared by every DAW. One
// PluginList per DAW process (juce::SharedResourcePointer), shared by every copy of Split Mix in it.
// A lock between processes lets only one scan at a time.

namespace splitmix::host
{
class PluginList final : public juce::ChangeBroadcaster
{
public:
    struct Options
    {
        juce::File listFile;                // where the list is kept
        juce::File helper;                  // the scanner helper; empty: found next to the plugin
        juce::FileSearchPath vst3Folders;   // empty: the system's usual VST3 folders
        bool includeAU = true;              // the Mac's Audio Units too
        int timeoutMs = 30000;              // a plugin that takes longer to check is skipped
        int parallel = 4;                   // how many plugins are checked at once
    };

    PluginList();                           // the usual file and folders (or the tests' options)
    explicit PluginList (Options);

    // The tests call this first, so every PluginList made after it (one per DAW process, by
    // juce::SharedResourcePointer) uses a temporary list and the test plugins, never the user's.
    static void useOptionsForTests (Options);
    ~PluginList() override;

    // VST3 everywhere, AU on the Mac, with their editors (not headless).
    juce::AudioPluginFormatManager& getFormats() noexcept { return formats; }

    // What the Change list shows: one entry per plugin (the VST3 when it also comes as an AU),
    // effects only, never Split Mix itself, sorted by name.
    std::vector<juce::PluginDescription> getEffects() const;

    // The names of the plugins that were skipped because they crashed or hung while checked.
    juce::StringArray getSkipped() const;

    // Has a scan ever finished on this computer (in any DAW)?
    bool hasScanned() const;

    // Starts a scan on a background thread, unless one runs. Only new or changed plugins are
    // checked; `again` also tries the skipped ones once more. Never started by opening a window:
    // only by the user opening "Your plugins" or tapping "Look for plugins again".
    void startScan (bool again);
    void cancelScan();
    bool isScanning() const noexcept { return scanning.load(); }
    int getScanCount() const noexcept { return scansStarted.load (std::memory_order_relaxed); }
    // How far the scan is: plugins checked and to check, and a note ("Another copy of Split Mix
    // is looking for plugins.", "The plugin checker is missing.").
    int getNumChecked() const noexcept { return checked.load(); }
    int getNumToCheck() const noexcept { return toCheck.load(); }
    juce::String getScanNote() const;

    // Finds a plugin saved in a project: by its id, then by name and maker (a plugin that moved
    // or changed format). Returns the saved one when it still exists on the disk.
    std::optional<juce::PluginDescription> find (const juce::PluginDescription& saved) const;

    // Used lately, per slot (0 amp, 1 room): newest first, at most four.
    void noteUsed (int slot, const juce::PluginDescription&);
    std::vector<juce::PluginDescription> getRecent (int slot) const;

    // Extra VST3 folders chosen by the user in Settings (phase 5). The next scan looks in them too.
    juce::StringArray getUserFolders() const;
    bool addUserFolder (const juce::File&);
    void removeUserFolder (const juce::String& path);

    // Plugins whose level curve could not be measured (Level match then catches up slowly).
    bool isNotMeasured (const juce::PluginDescription&) const;
    void setNotMeasured (const juce::PluginDescription&);

    // The scanner helper that belongs to this copy of Split Mix (see Options::helper).
    static juce::File findHelper();
    static juce::File defaultListFile();
    const juce::File& getListFile() const noexcept { return options.listFile; }

    // The format that loads this plugin, or nullptr.
    juce::AudioPluginFormat* formatFor (const juce::PluginDescription&) const;

    // Is this Split Mix itself (never offered, so it cannot load itself)?
    static bool isSplitMix (const juce::PluginDescription&);

private:
    class HelperScanner;
    class ScanThread;

    void load();
    void save();
    bool isUsable (const juce::PluginDescription&) const;

    Options options;
    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList known;
    juce::CriticalSection lock;   // guards everything below and the file
    juce::StringArray notMeasured;
    std::array<juce::StringArray, 2> recent;
    juce::StringArray userFolders;
    juce::String note;
    bool scannedOnce = false;

    std::atomic<bool> scanning { false };
    std::atomic<int> scansStarted { 0 };
    std::atomic<int> checked { 0 }, toCheck { 0 };
    std::unique_ptr<ScanThread> thread;
};
} // namespace splitmix::host
