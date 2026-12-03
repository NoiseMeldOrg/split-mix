// SplitMixScanner: checks one plugin, in a process of its own.
//
// Split Mix runs this for each plugin it looks at, so a plugin that crashes or hangs while it is
// checked takes only this helper down, never the DAW. It lives inside each Split Mix bundle
// (Contents/Helpers on the Mac, beside the plugin's binary elsewhere); src/host/PluginList.cpp
// finds it, starts it, and kills it after 30 seconds.
//
//   SplitMixScanner --scan <format name> <file or identifier> <result file>
//
// Writes what it found as XML (a list of JUCE PluginDescriptions) to the result file, then quits
// at once, without unloading the plugin. Exit code 0 when the result file was written, even with
// nothing in it. A crash exits with 3, before any result file exists.

#include <juce_audio_processors_headless/juce_audio_processors_headless.h>
#include <juce_events/juce_events.h>

#include <cstdio>
#include <cstdlib>
#include <thread>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
void exitOnCrash (void*)
{
    std::_Exit (3);
}

int scan (const juce::String& formatName, const juce::String& identifier, const juce::File& resultFile)
{
    // Never deleted: unloading some plugins crashes or hangs, and the process ends with _Exit.
    auto& formats = *new juce::AudioPluginFormatManager();
    juce::addHeadlessDefaultFormatsToManager (formats);

    juce::AudioPluginFormat* format = nullptr;
    for (auto* f : formats.getFormats())
        if (f->getName() == formatName)
            format = f;

    if (format == nullptr)
    {
        std::fputs ("SplitMixScanner: unknown plugin format\n", stderr);
        return 2;
    }

    auto& found = *new juce::OwnedArray<juce::PluginDescription>();
    juce::PluginDescription probe;
    probe.fileOrIdentifier = identifier;

    if (format->requiresUnblockedMessageThreadDuringCreation (probe))
    {
        // An AUv3, for one: it is made on the message thread, so it is checked from another
        // thread while the message loop runs here.
        std::thread worker ([&]
        {
            format->findAllTypesForFile (found, identifier);
            juce::MessageManager::callAsync ([] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        });
        juce::MessageManager::getInstance()->runDispatchLoop();
        worker.join();
    }
    else
    {
        format->findAllTypesForFile (found, identifier);
    }

    juce::XmlElement list ("PLUGINS");
    for (auto* description : found)
        list.addChildElement (description->createXml().release());

    // Written to a side file first, so Split Mix never reads half a result.
    const auto partial = resultFile.getSiblingFile (resultFile.getFileName() + ".part");
    if (! list.writeTo (partial) || ! partial.moveFileTo (resultFile))
        return 4;
    return 0;
}
} // namespace

int main (int argc, char* argv[])
{
   #if JUCE_WINDOWS
    // No "this program has stopped" box: a crash must end the process, so Split Mix sees it.
    SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
   #endif
    juce::SystemStats::setApplicationCrashHandler (exitOnCrash);

    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::CharPointer_UTF8 (argv[i]));

    if (args.size() != 4 || args[0] != "--scan")
    {
        std::fputs ("Usage: SplitMixScanner --scan <format name> <file or identifier> <result file>\n", stderr);
        return 2;
    }

    const juce::ScopedJuceInitialiser_GUI juceRunning;
   #if JUCE_MAC
    juce::Process::setDockIconVisible (false);   // and the Info.plist built in says so from the start
   #endif
    const auto result = scan (args[1], args[2], juce::File (args[3]));

    // Quit at once: unloading some plugins at exit crashes or hangs, and the result is written.
    std::fflush (nullptr);
    std::_Exit (result);
}
