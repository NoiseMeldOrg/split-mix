#include "PluginList.h"

#include <mutex>

#if JUCE_MAC
 #include <sys/sysctl.h>
#endif

namespace splitmix::host
{
namespace
{
const juce::Identifier rootTag { "SPLITMIXPLUGINS" }, recentTag { "RECENT" }, notMeasuredTag { "NOTMEASURED" },
                       foldersTag { "FOLDERS" }, folderTag { "FOLDER" },
                       idTag { "ID" }, idKey { "id" }, slotKey { "slot" }, scannedKey { "scanned" }, pathKey { "path" };

#if JUCE_WINDOWS
const char* helperName = "SplitMixScanner.exe";
#else
const char* helperName = "SplitMixScanner";
#endif

#if JUCE_MAC
// A DAW that runs as Intel code on an Apple chip (Rosetta) needs the helper to run that way too,
// or Intel-only plugins would be checked by the wrong half of the helper and skipped.
bool underRosetta()
{
    int translated = 0;
    size_t size = sizeof (translated);
    return sysctlbyname ("sysctl.proc_translated", &translated, &size, nullptr, 0) == 0 && translated == 1;
}
#endif

// An Audio Unit's identifier names its type: only effects ("aufx") and music effects ("aumf")
// are checked, so instruments and generators cost nothing.
bool isEffectAudioUnit (const juce::String& identifier)
{
    const auto type = identifier.fromFirstOccurrenceOf ("/", false, false).upToFirstOccurrenceOf (",", false, false);
    return type == "aufx" || type == "aumf";
}

// Split Mix itself is never checked or offered: it cannot load itself.
bool isOwnFile (const juce::String& identifier)
{
    return identifier.endsWith ("/Split Mix.vst3") || identifier.endsWith ("\\Split Mix.vst3") || identifier.endsWith (",Spmx,Nmld");
}

juce::String keyOf (const juce::PluginDescription& d)
{
    return (d.name + "|" + d.manufacturerName).toLowerCase();
}
} // namespace

//==============================================================================
// Checks one plugin with the helper, in a process of its own.
class PluginList::HelperScanner
{
public:
    explicit HelperScanner (PluginList& o) : owner (o) {}

    enum class Result
    {
        found,        // the helper said what is in the file (maybe nothing)
        crashed,      // the plugin crashed or hung the helper: it is skipped
        notChecked    // no answer about the plugin (no helper, a cancel, the helper's own fault)
    };

    Result check (juce::AudioPluginFormat& format, juce::OwnedArray<juce::PluginDescription>& result, const juce::String& identifier)
    {
        // A plugin is skipped only when the helper failed on it twice: once can be bad luck (the
        // system busy, a plugin's first start), and a plugin that really crashes does it again.
        // A plugin that hangs is not tried twice: that would double the wait.
        bool hung = false;
        const auto first = checkOnce (format, result, identifier, hung);
        if (first != Result::crashed || hung || stop.load())
            return first;
        result.clear();
        return checkOnce (format, result, identifier, hung);
    }

    std::atomic<bool> stop { false };

private:
    Result checkOnce (juce::AudioPluginFormat& format, juce::OwnedArray<juce::PluginDescription>& result,
                      const juce::String& identifier, bool& hung)
    {
        if (stop.load())
            return Result::notChecked;

        const auto helper = owner.options.helper.existsAsFile() ? owner.options.helper : findHelper();
        if (! helper.existsAsFile())
        {
            setNote ("The plugin checker is missing, so no plugin can be checked. Install Split Mix again.");
            return Result::notChecked;
        }

        // A name of its own for each check: several run at once, and a shared name made good
        // plugins look as if they had crashed (the first real scan, 2026-12-02).
        const auto out = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("split-mix-scan-" + juce::Uuid().toString() + ".xml");
        const auto part = out.getSiblingFile (out.getFileName() + ".part");

        juce::StringArray command;
       #if JUCE_MAC
        if (underRosetta())
            command.addArray ({ "/usr/bin/arch", "-x86_64" });
       #endif
        command.addArray ({ helper.getFullPathName(), "--scan", format.getName(), identifier, out.getFullPathName() });

        juce::ChildProcess child;
        if (! child.start (command, 0))
            return Result::notChecked;

        const auto started = juce::Time::getMillisecondCounter();
        while (child.isRunning())
        {
            const bool tooLong = juce::Time::getMillisecondCounter() - started > (juce::uint32) owner.options.timeoutMs;
            if (stop.load() || tooLong)
            {
                child.kill();
                for (int i = 0; i < 100 && child.isRunning(); ++i)   // let the system clear it away
                    juce::Thread::sleep (10);
                out.deleteFile();
                part.deleteFile();
                hung = tooLong;
                return tooLong ? Result::crashed : Result::notChecked;
            }
            juce::Thread::sleep (10);
        }

        const auto xml = juce::parseXML (out);
        out.deleteFile();
        part.deleteFile();
        if (xml == nullptr)
        {
            // The helper's own faults are not the plugin's (tools/scanner/Scanner.cpp): 2 is a
            // format it does not know, 4 a result it could not write. 3 is its crash handler; a
            // death by a signal reads as 0 here, and a Windows crash as its exception code.
            const auto code = child.getExitCode();
            if (code == 2 || code == 4)
            {
                setNote ("The plugin checker could not save what it found. Is the disk full?");
                return Result::notChecked;
            }
            return Result::crashed;
        }

        for (auto* item : xml->getChildIterator())
        {
            auto description = std::make_unique<juce::PluginDescription>();
            if (description->loadFromXml (*item))
                result.add (description.release());
        }
        return Result::found;
    }

    void setNote (const juce::String& text)
    {
        const juce::ScopedLock sl (owner.lock);
        owner.note = text;
    }

    PluginList& owner;
};

//==============================================================================
// The scan works on lists of its own and hands what it found to the shared list in one step,
// under the lock, at the end. The screen reads the shared list at any time (review finding 2).
class PluginList::ScanThread final : public juce::Thread
{
public:
    ScanThread (PluginList& o, bool tryAgain) : juce::Thread ("Split Mix plugin scan"), owner (o), again (tryAgain) {}
    ~ScanThread() override { stopThread (owner.options.timeoutMs + 5000); }

    void run() override
    {
        // One scan at a time on this computer: another DAW may be scanning already.
        juce::InterProcessLock processLock ("SplitMixPluginScan");
        if (! processLock.enter (0))
        {
            {
                const juce::ScopedLock sl (owner.lock);
                owner.note = "Another copy of Split Mix is looking for plugins. This list fills in when it is done.";
            }
            owner.sendChangeMessage();
            while (! processLock.enter (250))
                if (threadShouldExit())
                    return finish (false);
        }

        // What another DAW found meanwhile, then a copy to work from.
        owner.load();
        juce::KnownPluginList before;
        juce::StringArray extraFolders;
        {
            const juce::ScopedLock sl (owner.lock);
            owner.note.clear();
            extraFolders = owner.userFolders;
            if (auto xml = owner.known.createXml())
                before.recreateFromXml (*xml);
        }

        // Everything to look at, from every format.
        struct Item { juce::AudioPluginFormat* format; juce::String id; };
        std::vector<Item> items;
        juce::StringArray seenIds;
        for (auto* format : owner.formats.getFormats())
        {
            const bool au = format->getName() == "AudioUnit";
            if (au && ! owner.options.includeAU)
                continue;
            auto folders = (! au && owner.options.vst3Folders.getNumPaths() > 0) ? owner.options.vst3Folders
                                                                                 : format->getDefaultLocationsToSearch();
            if (! au)
                for (const auto& path : extraFolders)
                    if (const juce::File dir (path); dir.isDirectory())
                        folders.addIfNotAlreadyThere (dir);

            for (const auto& id : format->searchPathsForPlugins (folders, true, false))
            {
                const auto key = format->getName() + "|" + id;
                if (seenIds.contains (key))
                    continue;
                seenIds.add (key);
                if ((! au || isEffectAudioUnit (id)) && ! isOwnFile (id))
                    items.push_back ({ format, id });
            }
        }

        // Plugins that are gone from the disk leave the list, and the skipped note.
        juce::Array<juce::PluginDescription> goneTypes;
        for (const auto& type : before.getTypes())
            if (auto* format = owner.formatFor (type); format == nullptr || ! format->doesPluginStillExist (type))
                goneTypes.add (type);
        juce::StringArray goneSkipped;
        for (const auto& id : before.getBlacklistedFiles())
            if (juce::File::isAbsolutePath (id) && ! juce::File (id).exists())
                goneSkipped.add (id);

        owner.toCheck.store ((int) items.size());
        owner.checked.store (0);
        owner.sendChangeMessage();

        // Several plugins at once, each in its own helper. `before` is only read here.
        HelperScanner scanner (owner);
        struct Checked { Item item; HelperScanner::Result result; juce::Array<juce::PluginDescription> found; };
        std::vector<Checked> results;
        std::mutex resultsLock;
        std::atomic<size_t> next { 0 };
        {
            juce::ThreadPool pool (juce::ThreadPoolOptions{}.withNumberOfThreads (juce::jmax (1, owner.options.parallel)));
            for (int t = 0; t < juce::jmax (1, owner.options.parallel); ++t)
                pool.addJob ([this, &items, &next, &before, &scanner, &results, &resultsLock]
                {
                    for (;;)
                    {
                        const auto i = next.fetch_add (1);
                        if (i >= items.size() || threadShouldExit())
                            return;
                        const auto& item = items[i];
                        const bool skipped = before.getBlacklistedFiles().contains (item.id);
                        const bool upToDate = ! skipped && before.isListingUpToDate (item.id, *item.format);
                        if ((skipped && ! again) || upToDate)
                        {
                            owner.checked.fetch_add (1);
                            owner.sendChangeMessage();
                            continue;
                        }

                        juce::OwnedArray<juce::PluginDescription> found;
                        Checked c { item, scanner.check (*item.format, found, item.id), {} };
                        for (auto* d : found)
                            c.found.add (*d);
                        {
                            const std::lock_guard<std::mutex> g (resultsLock);
                            results.push_back (std::move (c));
                        }
                        owner.checked.fetch_add (1);
                        owner.sendChangeMessage();
                    }
                });

            while (pool.getNumJobs() > 0)
            {
                if (threadShouldExit())
                    scanner.stop.store (true);
                juce::Thread::sleep (50);
            }
        }

        if (threadShouldExit())
            return finish (false);

        // The hand-over: one step, under the lock.
        {
            const juce::ScopedLock sl (owner.lock);
            auto& shared = owner.known;
            for (const auto& type : goneTypes)
                shared.removeType (type);
            for (const auto& id : goneSkipped)
                shared.removeFromBlacklist (id);

            for (const auto& c : results)
            {
                if (c.result == HelperScanner::Result::notChecked)
                    continue;

                // What was listed for this file before goes; what the check found takes its place.
                for (const auto& type : shared.getTypes())
                    if (type.fileOrIdentifier == c.item.id && type.pluginFormatName == c.item.format->getName())
                        shared.removeType (type);

                if (c.result == HelperScanner::Result::found)
                {
                    shared.removeFromBlacklist (c.item.id);
                    for (const auto& d : c.found)
                        shared.addType (d);
                }
                else
                {
                    shared.addToBlacklist (c.item.id);
                }
            }
        }
        finish (true);
    }

private:
    void finish (bool complete)
    {
        if (complete)
        {
            {
                const juce::ScopedLock sl (owner.lock);
                owner.scannedOnce = true;
            }
            owner.save();
        }
        owner.scanning.store (false);
        owner.sendChangeMessage();
    }

    PluginList& owner;
    bool again;
};

//==============================================================================
juce::File PluginList::defaultListFile()
{
    // Beside the settings file (src/ui/LocalSettings.cpp).
    juce::PropertiesFile::Options o;
    o.applicationName = "Split Mix";
    o.folderName = "Noise Meld";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o.getDefaultFile().getSiblingFile ("Split Mix plugins.xml");
}

namespace
{
std::optional<PluginList::Options>& testOptions()
{
    static std::optional<PluginList::Options> options;
    return options;
}
} // namespace

void PluginList::useOptionsForTests (Options o)
{
    testOptions() = std::move (o);
}

namespace
{
PluginList::Options usualOptions()
{
    PluginList::Options o;
    o.listFile = PluginList::defaultListFile();
    return o;
}
} // namespace

PluginList::PluginList() : PluginList (testOptions().has_value() ? *testOptions() : usualOptions()) {}

PluginList::PluginList (Options o) : options (std::move (o))
{
    // Only the formats Split Mix loads: VST3, and AU on the Mac.
    formats.addFormat (std::make_unique<juce::VST3PluginFormat>());
   #if JUCE_MAC
    formats.addFormat (std::make_unique<juce::AudioUnitPluginFormat>());
   #endif
    load();
}

PluginList::~PluginList()
{
    cancelScan();
}

juce::AudioPluginFormat* PluginList::formatFor (const juce::PluginDescription& d) const
{
    for (auto* f : formats.getFormats())
        if (f->getName() == d.pluginFormatName)
            return f;
    return nullptr;
}

void PluginList::load()
{
    juce::InterProcessLock fileLock ("SplitMixPluginListFile");
    const bool locked = fileLock.enter (500);
    const auto xml = juce::parseXML (options.listFile);
    if (locked)
        fileLock.exit();
    const juce::ScopedLock sl (lock);
    if (xml == nullptr || ! xml->hasTagName (rootTag.toString()))
        return;

    scannedOnce = xml->getBoolAttribute (scannedKey.toString());
    if (auto* k = xml->getChildByName ("KNOWNPLUGINS"))
        known.recreateFromXml (*k);

    for (auto& r : recent)
        r.clear();
    notMeasured.clear();
    userFolders.clear();
    for (auto* e : xml->getChildIterator())
    {
        if (e->hasTagName (recentTag.toString()))
        {
            const auto slot = e->getIntAttribute (slotKey.toString());
            if (juce::isPositiveAndBelow (slot, 2))
                for (auto* id : e->getChildWithTagNameIterator (idTag.toString()))
                    recent[(size_t) slot].add (id->getStringAttribute (idKey.toString()));
        }
        else if (e->hasTagName (notMeasuredTag.toString()))
        {
            for (auto* id : e->getChildWithTagNameIterator (idTag.toString()))
                notMeasured.add (id->getStringAttribute (idKey.toString()));
        }
        else if (e->hasTagName (foldersTag.toString()))
        {
            for (auto* f : e->getChildWithTagNameIterator (folderTag.toString()))
            {
                const auto p = f->getStringAttribute (pathKey.toString());
                if (p.isNotEmpty() && ! userFolders.contains (p))
                    userFolders.add (p);
            }
        }
    }
}

void PluginList::save()
{
    const juce::ScopedLock sl (lock);
    juce::XmlElement root (rootTag.toString());
    root.setAttribute (scannedKey.toString(), scannedOnce);
    if (auto k = known.createXml())
        root.addChildElement (k.release());

    for (size_t slot = 0; slot < recent.size(); ++slot)
    {
        auto* r = root.createNewChildElement (recentTag.toString());
        r->setAttribute (slotKey.toString(), (int) slot);
        for (const auto& id : recent[slot])
            r->createNewChildElement (idTag.toString())->setAttribute (idKey.toString(), id);
    }
    auto* nm = root.createNewChildElement (notMeasuredTag.toString());
    for (const auto& id : notMeasured)
        nm->createNewChildElement (idTag.toString())->setAttribute (idKey.toString(), id);

    auto* fl = root.createNewChildElement (foldersTag.toString());
    for (const auto& p : userFolders)
        fl->createNewChildElement (folderTag.toString())->setAttribute (pathKey.toString(), p);

    options.listFile.getParentDirectory().createDirectory();
    juce::InterProcessLock fileLock ("SplitMixPluginListFile");
    const bool locked = fileLock.enter (500);
    root.writeTo (options.listFile);
    if (locked)
        fileLock.exit();
}

juce::StringArray PluginList::getUserFolders() const
{
    const juce::ScopedLock sl (lock);
    return userFolders;
}

bool PluginList::addUserFolder (const juce::File& folder)
{
    if (! folder.isDirectory())
        return false;
    const auto path = folder.getFullPathName();
    {
        const juce::ScopedLock sl (lock);
        for (const auto& existing : userFolders)
            if (juce::File (existing) == folder)
                return false;
        userFolders.add (path);
    }
    save();
    sendChangeMessage();
    return true;
}

void PluginList::removeUserFolder (const juce::String& path)
{
    const juce::File removed (path);
    bool changed = false;
    {
        const juce::ScopedLock sl (lock);
        for (int i = userFolders.size(); --i >= 0;)
            if (userFolders[i] == path || juce::File (userFolders[i]) == removed)
            {
                userFolders.remove (i);
                changed = true;
            }
        if (changed)
        {
            // Keep cached VST3 entries still covered by either the default/test VST3 folders
            // or another custom folder; drop only those unique to the removed custom folder.
            juce::FileSearchPath keptPaths = options.vst3Folders;
            if (keptPaths.getNumPaths() == 0)
                for (auto* f : formats.getFormats())
                    if (f->getName() == "VST3")
                        keptPaths.addPath (f->getDefaultLocationsToSearch());

            juce::Array<juce::PluginDescription> toDrop;
            for (const auto& t : known.getTypes())
            {
                if (t.pluginFormatName != "VST3" || ! juce::File::isAbsolutePath (t.fileOrIdentifier))
                    continue;
                const juce::File pf (t.fileOrIdentifier);
                if (! pf.isAChildOf (removed))
                    continue;
                bool keptByAnother = false;
                for (int j = 0; j < keptPaths.getNumPaths(); ++j)
                    if (pf.isAChildOf (keptPaths[j]))
                        keptByAnother = true;
                for (const auto& other : userFolders)
                    if (pf.isAChildOf (juce::File (other)))
                        keptByAnother = true;
                if (! keptByAnother)
                    toDrop.add (t);
            }
            for (const auto& d : toDrop)
                known.removeType (d);
        }
    }
    if (changed)
    {
        save();
        sendChangeMessage();
    }
}

bool PluginList::isSplitMix (const juce::PluginDescription& d)
{
    return d.manufacturerName == "Noise Meld" && d.name == "Split Mix";
}

bool PluginList::isUsable (const juce::PluginDescription& d) const
{
    // A plugin known to make sound with no input (a generator) is left out. (A VST3 read from its
    // moduleinfo.json reports no channels at all; it is checked when it loads.)
    const bool generator = d.numInputChannels == 0 && d.numOutputChannels > 0;
    return ! d.isInstrument && ! generator && ! isSplitMix (d) && formatFor (d) != nullptr
        && (d.pluginFormatName == "VST3" || (d.pluginFormatName == "AudioUnit" && options.includeAU));
}

std::vector<juce::PluginDescription> PluginList::getEffects() const
{
    // One entry per plugin: the VST3 when it also comes as an AU (its settings travel to Windows
    // and Linux too).
    std::map<juce::String, juce::PluginDescription> byName;
    const auto types = [this] { const juce::ScopedLock sl (lock); return known.getTypes(); }();
    for (const auto& d : types)
    {
        if (! isUsable (d))
            continue;
        const auto key = keyOf (d);
        const auto found = byName.find (key);
        if (found == byName.end() || (found->second.pluginFormatName != "VST3" && d.pluginFormatName == "VST3"))
            byName[key] = d;
    }

    std::vector<juce::PluginDescription> list;
    for (auto& [key, d] : byName)
        list.push_back (d);
    std::sort (list.begin(), list.end(), [] (const auto& a, const auto& b)
    {
        const auto names = a.name.compareNatural (b.name);
        return names != 0 ? names < 0 : a.manufacturerName.compareNatural (b.manufacturerName) < 0;
    });
    return list;
}

juce::StringArray PluginList::getSkipped() const
{
    juce::StringArray names;
    const auto ids = [this] { const juce::ScopedLock sl (lock); return known.getBlacklistedFiles(); }();   // a copy
    for (const auto& id : ids)
    {
        // A VST3 is a file: its name is the file's. An AU's identifier holds its name.
        juce::String name;
        if (juce::File::isAbsolutePath (id))
            name = juce::File (id).getFileNameWithoutExtension();
        for (auto* f : formats.getFormats())
            if (name.isEmpty() && f->fileMightContainThisPluginType (id))
                name = f->getNameOfPluginFromIdentifier (id);
        names.addIfNotAlreadyThere (name.isNotEmpty() ? name : juce::File (id).getFileNameWithoutExtension());
    }
    names.sortNatural();
    return names;
}

bool PluginList::hasScanned() const
{
    const juce::ScopedLock sl (lock);
    return scannedOnce;
}

juce::String PluginList::getScanNote() const
{
    const juce::ScopedLock sl (lock);
    return note;
}

void PluginList::startScan (bool again)
{
    if (scanning.exchange (true))
        return;
    scansStarted.fetch_add (1, std::memory_order_relaxed);
    thread.reset();   // a finished thread
    {
        const juce::ScopedLock sl (lock);
        note.clear();
        if (again)
            notMeasured.clear();   // "Look for plugins again" measures every plugin again too
    }
    checked.store (0);
    toCheck.store (0);
    thread = std::make_unique<ScanThread> (*this, again);
    thread->startThread (juce::Thread::Priority::low);
    sendChangeMessage();
}

void PluginList::cancelScan()
{
    if (thread != nullptr)
        thread->signalThreadShouldExit();
    thread.reset();
}

std::optional<juce::PluginDescription> PluginList::find (const juce::PluginDescription& saved) const
{
    const auto types = [this] { const juce::ScopedLock sl (lock); return known.getTypes(); }();
    for (const auto& d : types)
        if (d.isDuplicateOf (saved) && d.pluginFormatName == saved.pluginFormatName)
            return d;
    for (const auto& d : types)
        if (isUsable (d) && keyOf (d) == keyOf (saved) && d.pluginFormatName == saved.pluginFormatName)
            return d;
    for (const auto& d : types)
        if (isUsable (d) && keyOf (d) == keyOf (saved))
            return d;

    // Not in the list (never scanned here, or skipped): the saved one, if it is still there.
    if (auto* format = formatFor (saved); format != nullptr && format->doesPluginStillExist (saved))
        return saved;
    return std::nullopt;
}

void PluginList::noteUsed (int slot, const juce::PluginDescription& d)
{
    if (! juce::isPositiveAndBelow (slot, 2))
        return;
    {
        const juce::ScopedLock sl (lock);
        auto& list = recent[(size_t) slot];
        list.removeString (d.createIdentifierString());
        list.insert (0, d.createIdentifierString());
        while (list.size() > 4)
            list.remove (list.size() - 1);
        if (known.getTypeForIdentifierString (d.createIdentifierString()) == nullptr)
            known.addType (d);
    }
    save();
    sendChangeMessage();
}

std::vector<juce::PluginDescription> PluginList::getRecent (int slot) const
{
    std::vector<juce::PluginDescription> list;
    if (! juce::isPositiveAndBelow (slot, 2))
        return list;
    const juce::ScopedLock sl (lock);
    for (const auto& id : recent[(size_t) slot])
        if (auto d = known.getTypeForIdentifierString (id); d != nullptr && isUsable (*d))
            list.push_back (*d);
    return list;
}

bool PluginList::isNotMeasured (const juce::PluginDescription& d) const
{
    const juce::ScopedLock sl (lock);
    return notMeasured.contains (d.createIdentifierString());
}

void PluginList::setNotMeasured (const juce::PluginDescription& d)
{
    {
        const juce::ScopedLock sl (lock);
        notMeasured.addIfNotAlreadyThere (d.createIdentifierString());
    }
    save();
}

juce::File PluginList::findHelper()
{
    if (const auto fromEnv = juce::SystemStats::getEnvironmentVariable ("SPLIT_MIX_SCANNER", {}); fromEnv.isNotEmpty())
        return juce::File (fromEnv);

    // This copy of Split Mix: the plugin's own binary (or the standalone app's).
    const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    juce::Array<juce::File> places;
   #if JUCE_MAC
    places.add (self.getParentDirectory().getSiblingFile ("Helpers").getChildFile (helperName));   // Contents/Helpers
   #endif
    places.add (self.getSiblingFile (helperName));

    // A single-file CLAP (Windows, Linux) or Standalone install: check VST3 bundle and shared install paths.
    const juce::String bundle ("Split Mix.vst3");
   #if JUCE_MAC
    for (auto root : { juce::File ("~/Library/Audio/Plug-Ins/VST3"), juce::File ("/Library/Audio/Plug-Ins/VST3") })
        places.add (root.getChildFile (bundle).getChildFile ("Contents/Helpers").getChildFile (helperName));
    for (auto app : { juce::File ("/Applications/Split Mix.app"), juce::File ("~/Applications/Split Mix.app") })
        places.add (app.getChildFile ("Contents/Helpers").getChildFile (helperName));
   #elif JUCE_WINDOWS
    const auto progFiles = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory);
    places.add (progFiles.getChildFile ("Noise Meld").getChildFile ("Split Mix").getChildFile (helperName));
    const auto common = progFiles.getChildFile ("Common Files").getChildFile ("VST3");
    for (auto arch : { "x86_64-win", "arm64x-win", "arm64-win" })
        places.add (common.getChildFile (bundle).getChildFile ("Contents").getChildFile (arch).getChildFile (helperName));
    if (const auto localApp = juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {}); localApp.isNotEmpty())
    {
        const auto userVst3 = juce::File (localApp).getChildFile ("Programs").getChildFile ("Common").getChildFile ("VST3");
        for (auto arch : { "x86_64-win", "arm64x-win", "arm64-win" })
            places.add (userVst3.getChildFile (bundle).getChildFile ("Contents").getChildFile (arch).getChildFile (helperName));
    }
   #else
    places.add (juce::File ("/usr/lib/split-mix").getChildFile (helperName));
    places.add (juce::File ("~/.local/lib/split-mix").getChildFile (helperName));
    for (auto root : { juce::File ("~/.vst3"), juce::File ("/usr/lib/vst3"), juce::File ("/usr/local/lib/vst3") })
        places.add (root.getChildFile (bundle).getChildFile ("Contents/x86_64-linux").getChildFile (helperName));
   #endif

    for (const auto& f : places)
        if (f.existsAsFile())
            return f;
    return {};
}
} // namespace splitmix::host
