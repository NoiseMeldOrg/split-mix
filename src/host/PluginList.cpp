#include "PluginList.h"

#if JUCE_MAC
 #include <sys/sysctl.h>
#endif

namespace splitmix::host
{
namespace
{
const juce::Identifier rootTag { "SPLITMIXPLUGINS" }, recentTag { "RECENT" }, notMeasuredTag { "NOTMEASURED" },
                       idTag { "ID" }, idKey { "id" }, slotKey { "slot" }, scannedKey { "scanned" };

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
// Checks one plugin with the helper. Returns false (JUCE then skips the plugin and remembers it)
// only when the helper crashed or hung on it. A missing helper or a cancelled scan returns true,
// so nothing is skipped by mistake.
class PluginList::HelperScanner final : public juce::KnownPluginList::CustomScanner
{
public:
    explicit HelperScanner (PluginList& o) : owner (o) {}

    bool findPluginTypesFor (juce::AudioPluginFormat& format, juce::OwnedArray<juce::PluginDescription>& result,
                             const juce::String& identifier) override
    {
        // A plugin is skipped only when the helper failed on it twice: once can be bad luck (the
        // system busy, a plugin's first start), and a plugin that really crashes does it again.
        // A plugin that hangs is not tried twice: that would double the wait.
        bool hung = false;
        if (checkOnce (format, result, identifier, hung))
            return true;
        if (hung || stop.load())
            return ! hung;
        result.clear();
        return checkOnce (format, result, identifier, hung);
    }

    std::atomic<bool> stop { false };

private:
    bool checkOnce (juce::AudioPluginFormat& format, juce::OwnedArray<juce::PluginDescription>& result,
                    const juce::String& identifier, bool& hung)
    {
        if (stop.load())
            return true;

        const auto helper = owner.options.helper.existsAsFile() ? owner.options.helper : findHelper();
        if (! helper.existsAsFile())
        {
            const juce::ScopedLock sl (owner.lock);
            owner.note = "The plugin checker is missing, so no plugin can be checked. Install Split Mix again.";
            return true;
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
            return true;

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
                return ! tooLong;
            }
            juce::Thread::sleep (10);
        }

        const auto xml = juce::parseXML (out);
        out.deleteFile();
        part.deleteFile();
        if (xml == nullptr)
            return false;   // it crashed before it wrote a result

        for (auto* item : xml->getChildIterator())
        {
            auto description = std::make_unique<juce::PluginDescription>();
            if (description->loadFromXml (*item))
                result.add (description.release());
        }
        return true;
    }

    PluginList& owner;
};

//==============================================================================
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

        // What another DAW found meanwhile.
        owner.load();
        {
            const juce::ScopedLock sl (owner.lock);
            owner.note.clear();
        }

        auto scanner = std::make_unique<HelperScanner> (owner);
        auto* scannerPtr = scanner.get();
        owner.known.setCustomScanner (std::move (scanner));

        if (again)
            owner.known.clearBlacklistedFiles();

        // Everything to look at, from every format.
        struct Item { juce::AudioPluginFormat* format; juce::String id; };
        std::vector<Item> items;
        for (auto* format : owner.formats.getFormats())
        {
            const bool au = format->getName() == "AudioUnit";
            if (au && ! owner.options.includeAU)
                continue;
            const auto folders = (! au && owner.options.vst3Folders.getNumPaths() > 0) ? owner.options.vst3Folders
                                                                                      : format->getDefaultLocationsToSearch();
            for (const auto& id : format->searchPathsForPlugins (folders, true, false))
                if ((! au || isEffectAudioUnit (id)) && ! isOwnFile (id))
                    items.push_back ({ format, id });
        }

        // Plugins that are gone from the disk leave the list, and the skipped note.
        for (const auto& type : owner.known.getTypes())
            if (auto* format = owner.formatFor (type); format == nullptr || ! format->doesPluginStillExist (type))
                owner.known.removeType (type);
        for (const auto& id : owner.known.getBlacklistedFiles())
            if (juce::File::isAbsolutePath (id) && ! juce::File (id).exists())
                owner.known.removeFromBlacklist (id);

        owner.toCheck.store ((int) items.size());
        owner.checked.store (0);
        owner.sendChangeMessage();

        // Several plugins at once, each in its own helper.
        std::atomic<size_t> next { 0 };
        juce::ThreadPool pool (juce::ThreadPoolOptions{}.withNumberOfThreads (juce::jmax (1, owner.options.parallel)));
        for (int t = 0; t < juce::jmax (1, owner.options.parallel); ++t)
            pool.addJob ([this, &items, &next]
            {
                for (;;)
                {
                    const auto i = next.fetch_add (1);
                    if (i >= items.size() || threadShouldExit())
                        return;
                    const auto& item = items[i];
                    if (! owner.known.isListingUpToDate (item.id, *item.format))
                    {
                        juce::OwnedArray<juce::PluginDescription> found;
                        owner.known.scanAndAddFile (item.id, true, found, *item.format);
                    }
                    owner.checked.fetch_add (1);
                    owner.sendChangeMessage();
                }
            });

        while (pool.getNumJobs() > 0)
        {
            if (threadShouldExit())
                scannerPtr->stop.store (true);
            juce::Thread::sleep (50);
        }

        owner.known.setCustomScanner (nullptr);
        finish (! threadShouldExit());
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
    const auto xml = juce::parseXML (options.listFile);
    const juce::ScopedLock sl (lock);
    if (xml == nullptr || ! xml->hasTagName (rootTag.toString()))
        return;

    scannedOnce = xml->getBoolAttribute (scannedKey.toString());
    if (auto* k = xml->getChildByName ("KNOWNPLUGINS"))
        known.recreateFromXml (*k);

    for (auto& r : recent)
        r.clear();
    notMeasured.clear();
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

    options.listFile.getParentDirectory().createDirectory();
    root.writeTo (options.listFile);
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
    for (const auto& d : known.getTypes())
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
    for (const auto& id : known.getBlacklistedFiles())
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
    thread.reset();   // a finished thread
    {
        const juce::ScopedLock sl (lock);
        note.clear();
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
    const auto types = known.getTypes();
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

    // A single-file CLAP (Windows, Linux): the VST3 bundle's copy in the usual folders.
    const juce::String bundle ("Split Mix.vst3");
   #if JUCE_MAC
    for (auto root : { juce::File ("~/Library/Audio/Plug-Ins/VST3"), juce::File ("/Library/Audio/Plug-Ins/VST3") })
        places.add (root.getChildFile (bundle).getChildFile ("Contents/Helpers").getChildFile (helperName));
   #elif JUCE_WINDOWS
    const auto common = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Common Files").getChildFile ("VST3");
    for (auto arch : { "x86_64-win", "arm64x-win", "arm64-win" })
        places.add (common.getChildFile (bundle).getChildFile ("Contents").getChildFile (arch).getChildFile (helperName));
   #else
    for (auto root : { juce::File ("~/.vst3"), juce::File ("/usr/lib/vst3"), juce::File ("/usr/local/lib/vst3") })
        places.add (root.getChildFile (bundle).getChildFile ("Contents/x86_64-linux").getChildFile (helperName));
   #endif

    for (const auto& f : places)
        if (f.existsAsFile())
            return f;
    return {};
}
} // namespace splitmix::host
