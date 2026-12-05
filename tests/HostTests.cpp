// Tests for the user's own plugins and files in the slots (phase 4). Run by ctest on every build.
//
// They use real plugins built only for these tests (tests/plugins/): "Split Mix Test Delay", with a
// known delay and a Gain, and two VST3 modules that crash or hang the moment they load. The scan
// runs the real helper (tools/scanner/). Each check prints PASS or FAIL.

#include "PluginProcessor.h"
#include "Parameters.h"
#include "host/PluginList.h"
#include "engine/UserSounds.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>
#include <thread>

//==============================================================================
// Counts memory taken on the thread that is "playing sound".
namespace
{
thread_local bool countingAllocations = false;
std::atomic<int> allocationsWhilePlaying { 0 };
} // namespace

void* operator new (std::size_t size)
{
    if (countingAllocations)
        allocationsWhilePlaying.fetch_add (1);
    if (auto* p = std::malloc (size == 0 ? 1 : size))
        return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t size) { return operator new (size); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
namespace id = splitmix::params::id;
using splitmix::host::PluginList;
using Status = splitmix::host::Slots::Status;

int failures = 0;
int checks = 0;

void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok)
        ++failures;
    std::cout << (ok ? "PASS  " : "FAIL  ") << what << "\n";
}

bool about (float a, float b, float within) { return std::abs (a - b) <= within; }

void pump (int ms)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
}

template <typename Condition>
bool waitFor (Condition&& condition, int timeoutMs)
{
    const auto start = juce::Time::getMillisecondCounter();
    while (! condition())
    {
        if (juce::Time::getMillisecondCounter() - start > (juce::uint32) timeoutMs)
            return false;
        pump (20);
    }
    return true;
}

const juce::File listFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("split-mix-host-tests").getChildFile ("Split Mix plugins.xml");

PluginList::Options testOptions (int timeoutMs = 4000)
{
    PluginList::Options o;
    o.listFile = listFile;
    o.helper = juce::File (SPLIT_MIX_TEST_SCANNER);
    o.vst3Folders.add (juce::File (SPLIT_MIX_TEST_DELAY_FOLDER));
    o.vst3Folders.add (juce::File (SPLIT_MIX_TEST_BAD_FOLDER));
    o.includeAU = false;
    o.timeoutMs = timeoutMs;
    o.parallel = 2;
    return o;
}

std::optional<juce::PluginDescription> testDelay (PluginList& list)
{
    for (const auto& d : list.getEffects())
        if (d.name == "Split Mix Test Delay")
            return d;
    return std::nullopt;
}

void setReal (SplitMixProcessor& p, const char* paramId, float value)
{
    auto* param = p.getState().getParameter (paramId);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

void gestureReal (SplitMixProcessor& p, const char* paramId, float value)
{
    auto* param = p.getState().getParameter (paramId);
    param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 (value));
    param->endChangeGesture();
}

float getReal (SplitMixProcessor& p, const char* paramId)
{
    auto* param = p.getState().getParameter (paramId);
    return param->convertFrom0to1 (param->getValue());
}

void prepare (SplitMixProcessor& p)
{
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
}

// Clean and Amp at full, the room off, Level match off: the output is the clean sound plus the amp.
void plainMix (SplitMixProcessor& p)
{
    setReal (p, id::cleanLevel, 100.0f);
    setReal (p, id::ampLevel, 100.0f);
    setReal (p, id::roomOn, 0.0f);
    setReal (p, id::levelMatch, 0.0f);
}

// Plays `seconds` of the input made by `make (sampleIndex)` and returns the left output. The
// blocks run on a thread of their own, as in a DAW, while this thread runs the message loop
// (JUCE's hosting takes other paths off the message thread; review finding 16).
template <typename Make>
std::vector<float> play (SplitMixProcessor& p, double seconds, Make&& make, bool countAllocations = false)
{
    const int total = (int) (48000.0 * seconds);
    std::vector<float> out ((size_t) total);
    std::atomic<bool> finished { false };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += 512)
        {
            const auto n = juce::jmin (512, total - pos);
            buffer.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i)
            {
                const auto x = make (pos + i);
                buffer.setSample (0, i, x);
                buffer.setSample (1, i, x);
            }
            countingAllocations = countAllocations;
            p.processBlock (buffer, midi);
            countingAllocations = false;
            for (int i = 0; i < n; ++i)
                out[(size_t) (pos + i)] = buffer.getSample (0, i);
            std::this_thread::sleep_for (std::chrono::milliseconds (1));   // time for the plugins' timers
        }
        finished.store (true);
    });
    while (! finished.load())
        pump (1);
    audio.join();
    return out;
}

// Counts the gestures on one of the processor's parameters.
struct GestureCounter final : juce::AudioProcessorListener
{
    explicit GestureCounter (int index) : watched (index) {}
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override { if (index == watched) ++begins; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override { if (index == watched) ++ends; }
    const int watched;
    std::atomic<int> begins { 0 }, ends { 0 };
};

std::vector<float> silenceThen (SplitMixProcessor& p, double seconds)
{
    return play (p, seconds, [] (int) { return 0.0f; });
}

// A click at sample 2000 of a 0.25 s run, after a second of silence for every fade to settle.
std::vector<float> click (SplitMixProcessor& p)
{
    silenceThen (p, 1.0);
    return play (p, 0.25, [] (int i) { return i == 2000 ? 1.0f : 0.0f; });
}

int peakAt (const std::vector<float>& v)
{
    int best = 0;
    for (size_t i = 0; i < v.size(); ++i)
        if (std::abs (v[i]) > std::abs (v[(size_t) best]))
            best = (int) i;
    return best;
}

juce::AudioProcessorParameter* pluginParameter (juce::AudioPluginInstance* plugin, const juce::String& name)
{
    if (plugin != nullptr)
        for (auto* p : plugin->getParameters())
            if (p->getName (40) == name)
                return p;
    return nullptr;
}

//==============================================================================
void testScan()
{
    std::cout << "\n--- The scan\n";
    listFile.getParentDirectory().deleteRecursively();

    {
        PluginList list (testOptions());
        check (! list.hasScanned(), "a new list has never scanned");
        const auto start = juce::Time::getMillisecondCounter();
        list.startScan (false);
        check (waitFor ([&] { return ! list.isScanning(); }, 120000), "the scan finishes");
        const auto seconds = (juce::Time::getMillisecondCounter() - start) / 1000.0;

        check (testDelay (list).has_value(), "the scan finds Split Mix Test Delay");
        const auto skipped = list.getSkipped();
        check (skipped.contains ("Split Mix Test Crash"), "a plugin that crashes while it is checked is skipped (" + skipped.joinIntoString (", ") + ")");
        check (skipped.contains ("Split Mix Test Hang"), "a plugin that hangs while it is checked is skipped after the time limit");
        check (list.getEffects().size() == 1, "only the working plugin is offered (" + juce::String ((int) list.getEffects().size()) + ")");
        check (seconds < 30.0, "the first scan took " + juce::String (seconds, 1) + " s (limit 4 s per plugin, 2 at once)");
        check (list.getNumChecked() == list.getNumToCheck() && list.getNumToCheck() == 3,
               "it counted " + juce::String (list.getNumChecked()) + " of " + juce::String (list.getNumToCheck()) + " plugins");
    }

    // The test is still running: neither plugin took it down.
    check (true, "the bad plugins did not take this program down");

    {
        PluginList again (testOptions());
        check (again.hasScanned(), "the list remembers the scan");
        check (again.getSkipped().size() == 2, "the list remembers the skipped plugins");
        check (testDelay (again).has_value(), "the list remembers the plugins it found");

        const auto start = juce::Time::getMillisecondCounter();
        again.startScan (false);
        check (waitFor ([&] { return ! again.isScanning(); }, 30000), "a second scan finishes");
        const auto seconds = (juce::Time::getMillisecondCounter() - start) / 1000.0;
        check (seconds < 2.0, "a second scan checks only what changed: " + juce::String (seconds, 2) + " s");

        again.startScan (true);
        check (waitFor ([&] { return ! again.isScanning(); }, 120000), "\"Look for plugins again\" finishes");
        check (again.getSkipped().size() == 2, "\"Look for plugins again\" tries the skipped ones once more, and skips them again");
    }

    // A skipped plugin the user deleted leaves the skipped note at the next check.
    {
        auto xml = juce::parseXML (listFile);
        auto* known = xml != nullptr ? xml->getChildByName ("KNOWNPLUGINS") : nullptr;
        check (known != nullptr, "the list file has its plugins");
        if (known != nullptr)
        {
            const auto gone = listFile.getParentDirectory().getChildFile ("Gone Plugin.vst3").getFullPathName();
            known->createNewChildElement ("BLACKLISTED")->setAttribute ("id", gone);
            xml->writeTo (listFile);
        }
        PluginList list (testOptions());
        check (list.getSkipped().contains ("Gone Plugin"), "a deleted plugin is in the skipped note before the check");
        list.startScan (false);
        check (waitFor ([&] { return ! list.isScanning(); }, 30000), "the check finishes");
        check (! list.getSkipped().contains ("Gone Plugin") && list.getSkipped().size() == 2,
               "and leaves it after (" + list.getSkipped().joinIntoString (", ") + ")");
    }

    // With no helper, nothing is skipped by mistake, and the list says why.
    {
        auto o = testOptions();
        o.listFile = listFile.getSiblingFile ("no-helper.xml");
        o.helper = juce::File();
       #if JUCE_WINDOWS
        _putenv_s ("SPLIT_MIX_SCANNER", "C:\\nothing\\here.exe");
       #else
        setenv ("SPLIT_MIX_SCANNER", "/nothing/here", 1);
       #endif
        PluginList list (o);
        list.startScan (false);
        waitFor ([&] { return ! list.isScanning(); }, 30000);
        check (list.getSkipped().isEmpty(), "with the helper missing, no plugin is skipped");
        check (list.getScanNote().contains ("missing"), "with the helper missing, the list says so");
       #if JUCE_WINDOWS
        _putenv_s ("SPLIT_MIX_SCANNER", "");
       #else
        unsetenv ("SPLIT_MIX_SCANNER");
       #endif
    }
}

//==============================================================================
void testLoadAndTiming()
{
    std::cout << "\n--- Loading, delay and timing\n";
    SplitMixProcessor proc;
    prepare (proc);
    plainMix (proc);
    const auto desc = testDelay (proc.getPluginList());
    check (desc.has_value(), "the processor sees the scanned list");
    if (! desc.has_value())
        return;

    setReal (proc, id::ampCab, 2.0f);
    proc.loadPlugin (splitmix::amp, *desc);
    const auto info = proc.getSlotInfo (splitmix::amp);
    check (info.source == splitmix::Source::plugin && info.status == Status::playing, "the plugin loads into the Amp slot");
    check (info.name == "Split Mix Test Delay" && info.maker == "Noise Meld", "the panel gets its name and maker");
    check (about (getReal (proc, id::ampCab), 0.0f, 0.01f), "loading the user's amp plugin turns Cab off");
    check (proc.takeSlotMessage().contains ("Cab is now off"), "and says so");

    silenceThen (proc, 0.5);
    pump (300);   // the processor's timer tells the DAW
    check (proc.getLatencySamples() == 64, "the DAW is told the plugin's delay: " + juce::String (proc.getLatencySamples()));
    check (about ((float) proc.getSlotInfo (splitmix::amp).latencyMs, 1.333f, 0.01f), "the panel shows it as 1.3 ms");

    auto out = click (proc);
    const auto at = peakAt (out);
    check (at == 2064, "clean and amp land together, 64 samples late (peak at " + juce::String (at) + ")");
    check (about (out[(size_t) at], 2.0f, 0.02f), "as one click of both: " + juce::String (out[(size_t) at], 3));
    check (std::abs (out[2000]) < 1.0e-4f, "nothing comes early");

    // The plugin changes its delay while it plays.
    auto* longDelay = pluginParameter (proc.getHostedSlot (splitmix::amp).getInstance(), "Long");
    check (longDelay != nullptr, "the test plugin has its Long switch");
    if (longDelay != nullptr)
        longDelay->setValueNotifyingHost (1.0f);
    pump (100);
    silenceThen (proc, 0.5);
    pump (300);
    check (proc.getLatencySamples() == 256, "a new delay is lined up and told to the DAW: " + juce::String (proc.getLatencySamples()));
    out = click (proc);
    check (peakAt (out) == 2256 && about (out[2256], 2.0f, 0.02f), "and the click is still one, at 2256 (" + juce::String (peakAt (out)) + ")");

    // A reverb plugin in the Room slot: every layer waits for it too.
    proc.loadPlugin (splitmix::room, *desc);
    setReal (proc, id::roomOn, 1.0f);
    setReal (proc, id::roomLevel, 100.0f);
    setReal (proc, id::roomDistance, 0.0f);
    silenceThen (proc, 0.5);
    pump (300);
    check (proc.getLatencySamples() == 256 + 64, "the room plugin's delay adds to the amp's: " + juce::String (proc.getLatencySamples()));
    out = click (proc);
    check (peakAt (out) == 2320 && about (out[2320], 3.0f, 0.03f),
           "clean, amp and room land together at 2320 (" + juce::String (peakAt (out)) + ", " + juce::String (out[(size_t) peakAt (out)], 3) + ")");
    check (proc.getSlotInfo (splitmix::room).status == Status::playing, "the room slot plays the plugin");

    // No memory taken while sound plays, with both plugins and every layer.
    allocationsWhilePlaying = 0;
    play (proc, 0.5, [] (int i) { return 0.3f * std::sin ((float) i * 0.05f); }, true);
    check (allocationsWhilePlaying.load() == 0, "no memory taken while sound plays through two plugins ("
                                                 + juce::String (allocationsWhilePlaying.load()) + ")");

    // The Amp plugin's level curve is measured in the background.
    check (waitFor ([&] { return ! proc.getHostedSlot (splitmix::amp).isMeasuring(); }, 20000), "the level curve is measured");
    check (! proc.getPluginList().isNotMeasured (*desc), "the test plugin could be measured");

    // Back to built in: Cab comes back as it was.
    proc.useBuiltIn (splitmix::amp);
    check (proc.getSlotInfo (splitmix::amp).source == splitmix::Source::builtIn, "the amp is built in again");
    check (about (getReal (proc, id::ampCab), 2.0f, 0.01f), "Cab is back to 2x12");
}

//==============================================================================
void testSaveAndLinks()
{
    std::cout << "\n--- Saving, and the knobs for the DAW\n";
    SplitMixProcessor proc;
    prepare (proc);
    const auto desc = testDelay (proc.getPluginList());
    if (! desc.has_value())
        return;

    proc.loadPlugin (splitmix::amp, *desc);
    proc.loadPlugin (splitmix::room, *desc);
    auto* gain = pluginParameter (proc.getHostedSlot (splitmix::amp).getInstance(), "Gain");
    check (gain != nullptr, "the plugin has a Gain");
    if (gain == nullptr)
        return;

    // Link Amp knob 1 by touching Gain in the plugin's window.
    proc.startLinking (splitmix::amp, 0);
    check (proc.getKnobInfo (splitmix::amp, 0).linking, "Link waits for a control to move");
    gain->beginChangeGesture();
    gain->setValueNotifyingHost (0.3f);
    gain->endChangeGesture();
    check (waitFor ([&] { return proc.getKnobInfo (splitmix::amp, 0).linked; }, 3000), "moving Gain links it");
    check (proc.getKnobInfo (splitmix::amp, 0).control == "Gain", "the knob says it turns \"Gain\"");
    auto* knob = proc.getState().getParameter (splitmix::params::knobId (true, 1));
    check (about (knob->getValue(), 0.3f, 0.01f), "the DAW knob starts where Gain is (" + juce::String (knob->getValue(), 3) + ")");

    knob->setValueNotifyingHost (0.9f);
    silenceThen (proc, 0.05);
    check (about (gain->getValue(), 0.9f, 0.01f), "the DAW knob turns Gain (" + juce::String (gain->getValue(), 3) + ")");

    gain->setValueNotifyingHost (0.2f);
    pump (300);
    check (about (knob->getValue(), 0.2f, 0.01f), "turning Gain in the plugin moves the DAW knob, so it can be recorded ("
                                                    + juce::String (knob->getValue(), 3) + ")");

    // A drag in the plugin's window while sound plays on its own thread: the plugin's own move is
    // never sent back to it, and the DAW gets one gesture for it (review finding 4).
    {
        pump (500);   // the move above has ended its gesture
        GestureCounter gestures (knob->getParameterIndex());
        proc.addListener (&gestures);
        std::atomic<bool> playing { true };
        std::thread audio ([&]
        {
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer m;
            while (playing.load())
            {
                b.clear();
                proc.processBlock (b, m);
                std::this_thread::sleep_for (std::chrono::milliseconds (2));
            }
        });
        bool backwards = false;
        float highest = gain->getValue();
        gain->beginChangeGesture();
        for (int step = 1; step <= 40; ++step)
        {
            // Steps between the DAW knob's own 0.001 marks, as a real drag gives.
            gain->setValueNotifyingHost (0.2f + 0.01537f * (float) step);
            for (int t = 0; t < 5; ++t)
            {
                pump (2);
                const auto now = gain->getValue();
                if (now < highest - 1.0e-4f)
                    backwards = true;
                highest = juce::jmax (highest, now);
            }
        }
        gain->endChangeGesture();
        pump (300);
        playing.store (false);
        audio.join();
        proc.removeListener (&gestures);
        check (! backwards, "a drag in the plugin's window never jumps back while sound plays");
        check (about (knob->getValue(), 0.8148f, 0.002f), "the DAW knob ends where the drag ended (" + juce::String (knob->getValue(), 4) + ")");
        check (gestures.begins.load() == 1 && gestures.ends.load() == 1,
               "the DAW gets one gesture for the drag (" + juce::String (gestures.begins.load()) + " begun, "
               + juce::String (gestures.ends.load()) + " ended)");
    }

    // The DAW moves the knob away and back to the plugin's last value: the plugin follows both
    // times (review finding 17: the skip of the plugin's own move happens once).
    {
        const auto end = knob->getValue();
        knob->setValueNotifyingHost (0.5f);
        silenceThen (proc, 0.05);
        check (about (gain->getValue(), 0.5f, 0.002f), "the DAW knob moves Gain away (" + juce::String (gain->getValue(), 4) + ")");
        knob->setValueNotifyingHost (end);
        silenceThen (proc, 0.05);
        check (about (gain->getValue(), end, 0.002f), "and back to where the plugin had it (" + juce::String (gain->getValue(), 4) + ")");
    }

    // Save, then load into a new copy of Split Mix. A VST3 takes a new value in its next block,
    // so a moment of sound plays first, as in a DAW. The plugin's own report of the knob's last
    // move (sent back to the host on a 60 Hz timer) is let in first, so it cannot land on top.
    pump (200);
    gain->setValueNotifyingHost (0.8f);
    silenceThen (proc, 0.05);
    pump (100);
    juce::MemoryBlock saved;
    proc.getStateInformation (saved);

    SplitMixProcessor other;
    prepare (other);
    other.setStateInformation (saved.getData(), (int) saved.getSize());
    check (other.getSlotInfo (splitmix::amp).status == Status::playing && other.getSlotInfo (splitmix::amp).name == "Split Mix Test Delay",
           "the project brings back the amp plugin");
    check (other.getSlotInfo (splitmix::room).status == Status::playing, "and the room plugin");
    auto* otherGain = pluginParameter (other.getHostedSlot (splitmix::amp).getInstance(), "Gain");
    check (otherGain != nullptr && about (otherGain->getValue(), 0.8f, 0.01f), "with its settings (Gain 0.8: " + juce::String (otherGain != nullptr ? otherGain->getValue() : -1.0f, 4) + ")");
    check (other.getKnobInfo (splitmix::amp, 0).linked && other.getKnobInfo (splitmix::amp, 0).control == "Gain", "and its knob link");
    auto* otherKnob = other.getState().getParameter (splitmix::params::knobId (true, 1));
    otherKnob->setValueNotifyingHost (0.4f);
    silenceThen (other, 0.05);
    check (otherGain != nullptr && about (otherGain->getValue(), 0.4f, 0.01f), "the link works after loading");

    // Saving again from the reloaded copy gives the same project.
    juce::MemoryBlock savedAgain;
    other.getStateInformation (savedAgain);
    SplitMixProcessor third;
    prepare (third);
    third.setStateInformation (savedAgain.getData(), (int) savedAgain.getSize());
    check (third.getSlotInfo (splitmix::amp).status == Status::playing, "a project saved again loads again");

    // Loading the same project over itself does not load the plugins again.
    auto* before = other.getHostedSlot (splitmix::amp).getInstance();
    other.setStateInformation (saved.getData(), (int) saved.getSize());
    check (other.getHostedSlot (splitmix::amp).getInstance() == before, "the same plugin takes new settings without a reload");

    // An older project (before phase 4) loads with built-in slots.
    juce::MemoryBlock old;
    {
        auto tree = proc.getState().copyState();
        tree.setProperty ("stateVersion", 2, nullptr);
        if (auto xml = tree.createXml())
            juce::AudioProcessor::copyXmlToBinary (*xml, old);
    }
    other.setStateInformation (old.getData(), (int) old.getSize());
    check (other.getSlotInfo (splitmix::amp).source == splitmix::Source::builtIn
           && other.getSlotInfo (splitmix::room).source == splitmix::Source::builtIn, "an older project loads with built-in slots");
}

//==============================================================================
void testMissingAndPedal()
{
    std::cout << "\n--- Missing plugins, and one that stopped the DAW\n";
    SplitMixProcessor proc;
    prepare (proc);
    plainMix (proc);
    const auto desc = testDelay (proc.getPluginList());
    if (! desc.has_value())
        return;

    auto gone = *desc;
    gone.name = "Gone Amp";
    gone.manufacturerName = "Nobody";
    gone.fileOrIdentifier = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Gone Amp.vst3").getFullPathName();
    gone.uniqueId = gone.deprecatedUid = 4242;
    proc.loadPlugin (splitmix::amp, gone);
    juce::MemoryBlock settings ("its settings", 12);
    proc.getHostedSlot (splitmix::amp).load (gone, settings, {}, true);
    check (proc.getSlotInfo (splitmix::amp).status == Status::missing, "a plugin this computer does not have shows as missing");

    auto out = click (proc);
    check (std::abs (out[2000]) > 0.9f, "the rest of the sound plays (clean: " + juce::String (out[2000], 3) + ")");

    juce::MemoryBlock saved;
    proc.getStateInformation (saved);
    SplitMixProcessor other;
    prepare (other);
    other.setStateInformation (saved.getData(), (int) saved.getSize());
    check (other.getSlotInfo (splitmix::amp).status == Status::missing && other.getSlotInfo (splitmix::amp).name == "Gone Amp",
           "the missing plugin is still named after a save");
    check (other.getHostedSlot (splitmix::amp).getStateForProject() == settings, "and its settings are kept, so a save loses nothing");

    // A plugin that stopped the DAW while it loaded is not tried again from the project.
    SplitMixProcessor withPlugin;
    prepare (withPlugin);
    const auto pedal = listFile.getSiblingFile ("Split Mix loading.txt");
    withPlugin.loadPlugin (splitmix::amp, *desc);
    check (pedal.loadFileAsString().startsWith (desc->createIdentifierString()),
           "the load pedal keeps the plugin's line while it starts (review finding 3)");
    silenceThen (withPlugin, 0.2);
    pump (100);
    check (pedal.loadFileAsString().trim().isEmpty(), "and lets go once it has played");
    juce::MemoryBlock project;
    withPlugin.getStateInformation (project);
    pedal.replaceWithText (desc->createIdentifierString());
    SplitMixProcessor reopened;
    prepare (reopened);
    reopened.setStateInformation (project.getData(), (int) project.getSize());
    check (reopened.getSlotInfo (splitmix::amp).status == Status::failed, "a plugin that stopped the DAW last time shows \"It did not load\"");
    check (reopened.getSlotInfo (splitmix::amp).problem.contains ("stopped your DAW"), "and says why");
    check (pedal.loadFileAsString().trim().isEmpty(), "the next try loads it again");
}

//==============================================================================
void testFiles()
{
    std::cout << "\n--- Capture files, room recordings and cab files\n";
    const juce::File sounds (SPLIT_MIX_TEST_SOUNDS);
    SplitMixProcessor proc;
    prepare (proc);
    plainMix (proc);

    proc.loadFile (splitmix::amp, sounds.getChildFile ("test-amp-crunch.nam"));
    check (waitFor ([&] { return ! proc.isReadingFile(); }, 20000), "a capture file is read");
    auto info = proc.getSlotInfo (splitmix::amp);
    check (info.source == splitmix::Source::file && info.status == Status::playing && info.name == "test-amp-crunch.nam",
           "the capture plays in the Amp slot, named after its file (" + juce::String ((int) info.source) + ", "
           + juce::String ((int) info.status) + ", " + info.name + ", " + proc.takeSlotMessage() + ")");

    setReal (proc, id::roomOn, 1.0f);
    proc.loadFile (splitmix::room, sounds.getChildFile ("test-room-hall.wav"));
    waitFor ([&] { return ! proc.isReadingFile(); }, 20000);
    check (proc.getSlotInfo (splitmix::room).source == splitmix::Source::file, "a room recording plays in the Room slot");

    proc.loadCabFile (sounds.getChildFile ("test-cab-4x12.wav"));
    waitFor ([&] { return ! proc.isReadingFile(); }, 20000);
    check (about (getReal (proc, id::ampCab), 4.0f, 0.01f) && proc.getCabFileName() == "test-cab-4x12.wav",
           "a cab file becomes Cab \"Your cab file\"");

    pump (200);   // the engine's worker makes the capture ready
    silenceThen (proc, 0.3);
    setReal (proc, id::cleanLevel, 0.0f);
    const auto out = play (proc, 0.5, [] (int i) { return 0.3f * std::sin ((float) i * 0.03f); });
    float peak = 0.0f;
    bool finite = true;
    for (auto v : out) { peak = juce::jmax (peak, std::abs (v)); finite = finite && std::isfinite (v); }
    check (finite && peak > 0.01f, "the capture, its cabinet and the room make sound (" + juce::String (peak, 3) + ")");

    juce::MemoryBlock saved;
    proc.getStateInformation (saved);
    SplitMixProcessor other;
    prepare (other);
    other.setStateInformation (saved.getData(), (int) saved.getSize());
    check (other.getSlotInfo (splitmix::amp).source == splitmix::Source::file && other.getSlotInfo (splitmix::amp).name == "test-amp-crunch.nam"
           && other.getSlotInfo (splitmix::amp).status == Status::playing, "the project keeps its own copy of the capture");
    check (other.getSlotInfo (splitmix::room).status == Status::playing && other.getCabFileName() == "test-cab-4x12.wav",
           "and of the room recording and the cab file");
    const auto raw = sounds.getChildFile ("test-amp-crunch.nam").getSize() + sounds.getChildFile ("test-room-hall.wav").getSize()
                   + sounds.getChildFile ("test-cab-4x12.wav").getSize();
    check ((juce::int64) saved.getSize() < raw, "the copies are compressed (" + juce::String ((int) saved.getSize()) + " of "
                                                 + juce::String ((int) raw) + " bytes)");

    // A capture type that would take memory or a lock while sound plays is refused.
    const auto convnet = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("split-mix-convnet.nam");
    convnet.replaceWithText (R"({"version":"0.5.4","architecture":"ConvNet","config":{},"weights":[]})");
    proc.useBuiltIn (splitmix::amp);
    while (proc.takeSlotMessage().isNotEmpty()) {}
    proc.loadFile (splitmix::amp, convnet);
    waitFor ([&] { return ! proc.isReadingFile(); }, 20000);
    const auto message = proc.takeSlotMessage();
    check (message.contains ("ConvNet") && proc.getSlotInfo (splitmix::amp).source == splitmix::Source::builtIn,
           "a ConvNet capture is refused, and the amp stays as it was (" + message + ")");
    convnet.deleteFile();

    // A file that is not a capture.
    proc.loadFile (splitmix::amp, sounds.getChildFile ("test-room-small.wav"));
    waitFor ([&] { return ! proc.isReadingFile(); }, 20000);
    check (proc.takeSlotMessage().contains ("not an amp capture"), "a sound file is not taken for a capture");

    // NAM's own example captures: a standard WaveNet plays; the slimmable kinds are refused.
    const juce::File examples (SPLIT_MIX_NAM_EXAMPLES);
    for (const auto& [name, plays] : { std::pair<const char*, bool> { "wavenet_a1_standard.nam", true }, { "lstm.nam", true },
                                       { "slimmable_wavenet.nam", false }, { "slimmable_container.nam", false } })
    {
        juce::MemoryBlock bytes;
        examples.getChildFile (name).loadFileAsData (bytes);
        juce::String problem;
        const auto capture = splitmix::user::readCapture (bytes, name, problem);
        check ((capture != nullptr) == plays, juce::String (name) + (plays ? " plays" : " is refused") + (problem.isNotEmpty() ? " (" + problem + ")" : juce::String()));
    }

    // Remove: the slot is empty and its layer silent.
    proc.removeFromSlot (splitmix::room);
    check (proc.getSlotInfo (splitmix::room).status == Status::empty, "Remove leaves the Room slot empty");
}

//==============================================================================
// A and B sides: different plugins with different delays stay lined up, knobs do not leak,
// and state v4 saves and restores both sides.
void testSides()
{
    std::cout << "\nA and B sides\n";
    SplitMixProcessor proc;
    prepare (proc);
    plainMix (proc);

    const auto desc = testDelay (proc.getPluginList());
    check (desc.has_value(), "test plugin ready for A/B tests");
    if (! desc.has_value())
        return;

    // Load TestDelay (64 samples default) in Side A Amp, link Amp knob 1 to Gain, set Clean level 80%.
    proc.loadPlugin (splitmix::amp, *desc);
    check (waitFor ([&] { return proc.getSlotInfo (splitmix::amp).status == Status::playing; }, 5000), "side A amp plugin loads");
    setReal (proc, id::cleanLevel, 80.0f);

    auto* gainA = pluginParameter (proc.getHostedSlot (0, splitmix::amp).getInstance(), "Gain");
    check (gainA != nullptr, "side A has Gain parameter");
    if (gainA != nullptr)
    {
        gainA->setValueNotifyingHost (0.8f);
        proc.startLinking (splitmix::amp, 0);
        gainA->setValueNotifyingHost (0.75f);
        check (waitFor ([&] { return proc.getKnobInfo (splitmix::amp, 0).linked; }, 2000), "side A knob 1 links to Gain");
    }
    check (! proc.hasSideB(), "side B is not created until first used");

    // First tap on B: copies A (parameters, plugin, settings and links).
    proc.hearSide (1);
    check (proc.hasSideB() && proc.getHeardSide() == 1, "first tap on B creates B and switches to it");
    check (waitFor ([&] { return proc.getSlotInfo (splitmix::amp).status == Status::playing; }, 5000), "side B copied the amp plugin");
    check (about (getReal (proc, id::cleanLevel), 80.0f, 0.5f), "side B starts with A's Clean level");
    check (proc.getKnobInfo (splitmix::amp, 0).linked, "side B copied A's knob link");

    // Make B different: Clean 40%, TestDelay switched to Long (256 samples), Gain = 0.25.
    setReal (proc, id::cleanLevel, 40.0f);
    auto* longB = pluginParameter (proc.getHostedSlot (1, splitmix::amp).getInstance(), "Long");
    auto* gainB = pluginParameter (proc.getHostedSlot (1, splitmix::amp).getInstance(), "Gain");
    if (longB != nullptr)
        longB->setValueNotifyingHost (1.0f);
    if (gainB != nullptr)
        gainB->setValueNotifyingHost (0.25f);
    pump (200);
    silenceThen (proc, 0.5);
    pump (300);
    check (waitFor ([&] { return proc.getLatencySamples() == 256; }, 3000),
           "latency grows to B's 256 samples (" + juce::String (proc.getLatencySamples()) + ")");
    const auto clickB = click (proc);
    const int peakB = peakAt (clickB);

    // Switch back to A (64-sample plugin): reported latency stays 256, click lands at the exact same sample,
    // and A's Clean level (80%) and Gain (~0.75) return without B's knob value leaking.
    allocationsWhilePlaying.store (0);
    proc.hearSide (0);
    check (proc.getHeardSide() == 0 && about (getReal (proc, id::cleanLevel), 80.0f, 0.5f), "switching back to A restores A's parameters");
    const auto clickA = click (proc);
    const int peakA = peakAt (clickA);
    check (proc.getLatencySamples() == 256, "reported latency stays 256 on A (" + juce::String (proc.getLatencySamples()) + ")");
    check (peakA == 2256 && peakB == 2256, "click lands at 2256 on both A (" + juce::String (peakA) + ") and B (" + juce::String (peakB) + ")");
    check (gainA != nullptr && about (gainA->getValue(), 0.75f, 0.03f), "B's Gain did not leak into A");
    check (gainB != nullptr && about (gainB->getValue(), 0.25f, 0.03f), "A's Gain did not leak into B");

    // Zero audio-thread allocations during A/B switch while playing.
    allocationsWhilePlaying.store (0);
    play (proc, 0.1, [] (int) { return 0.0f; }, true);
    proc.hearSide (1);
    play (proc, 0.1, [] (int) { return 0.0f; }, true);
    check (allocationsWhilePlaying.load() == 0, "no memory taken on the audio thread across an A/B switch (" + juce::String (allocationsWhilePlaying.load()) + ")");

    // State v4 saves and restores both sides, with B heard.
    juce::MemoryBlock saved;
    proc.getStateInformation (saved);
    SplitMixProcessor restored;
    prepare (restored);
    restored.setStateInformation (saved.getData(), (int) saved.getSize());
    check (waitFor ([&] { return restored.getSlotInfo (splitmix::amp).status == Status::playing
                              && restored.getHostedSlot (0, splitmix::amp).isPlaying(); }, 5000),
           "state v4 restores both A and B plugins");
    check (restored.getHeardSide() == 1 && restored.hasSideB(), "state v4 restores heard=B and sideBCreated");
    check (about (getReal (restored, id::cleanLevel), 40.0f, 0.5f), "restored side B has Clean 40%");
    restored.hearSide (0);
    check (about (getReal (restored, id::cleanLevel), 80.0f, 0.5f), "restored side A has Clean 80%");
}

//==============================================================================
// Undo and redo: gestures, coalescing, explicit groups, slot + plugin settings, exclusions, per-side.
// Level match catches up fast only when the engine is told that the sound changed (the engine
// tests cover how fast). This is the processor's part: it tells the engine about a setting in
// the user's own plugin, a DAW knob that turns one, A or B, and another sound in the slot.
void testLevelMatchIsTold()
{
    std::cout << "\n--- Level match is told when the user's own sound changes\n";
    SplitMixProcessor proc;
    prepare (proc);
    const auto desc = testDelay (proc.getPluginList());
    check (desc.has_value(), "test plugin ready for the Level match test");
    if (! desc.has_value())
        return;

    // Steady noise at about -20 dB, the same on every run.
    const auto noise = [] (int i)
    {
        auto x = (juce::uint32) i * 2654435761u;
        x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
        return ((float) (x & 0xffff) / 32768.0f - 1.0f) * 0.17f;
    };
    // How many seconds of sound Level match's measurements hold: 3 when settled. They start again
    // from nothing when it is told of a change, so half a second later they hold half a second,
    // or less when a second word came in that time (B's plugin and its level curve get ready).
    const auto full = [] (float seconds) { return about (seconds, 3.0f, 0.01f); };
    const auto soon = [&] { play (proc, 0.5, noise); return proc.getLevelMatchMeasuredSeconds(); };
    // Plays until nothing has told Level match of a change for 3 s of sound. A plugin that was
    // just loaded gets its level curve measured in the background, at a moment of its own, and
    // that counts as a change; so this may take a few turns, but it must end.
    const auto settle = [&]
    {
        auto seconds = 0.0f;
        for (int turn = 0; turn < 8 && ! full (seconds); ++turn)
        {
            play (proc, 3.6, noise);
            seconds = proc.getLevelMatchMeasuredSeconds();
        }
        return seconds;
    };
    const auto startedAgain = [] (float seconds) { return seconds < 0.55f; };
    const auto ready = [&]
    {
        const auto ok = waitFor ([&] { return proc.getSlotInfo (splitmix::amp).status == Status::playing; }, 5000);
        waitFor ([&] { return ! proc.getHostedSlot (splitmix::amp).isMeasuring(); }, 10000);
        return ok;
    };

    proc.loadPlugin (splitmix::amp, *desc);
    check (ready(), "the amp plugin plays");
    play (proc, 0.2, noise);   // its measured level curve reaches the engine

    auto seconds = settle();
    check (full (seconds), "with nothing changing, Level match's measurements hold 3 s of sound (" + juce::String (seconds, 2) + " s)");
    seconds = soon();
    check (full (seconds), "and they stay so: nothing tells it of a change that is not there (" + juce::String (seconds, 2) + " s)");

    auto* gain = pluginParameter (proc.getHostedSlot (splitmix::amp).getInstance(), "Gain");
    check (gain != nullptr, "the plugin has a Gain");
    if (gain == nullptr)
        return;

    gain->setValueNotifyingHost (0.3f);
    seconds = soon();
    check (startedAgain (seconds), "a setting in the user's plugin: Level match is told and starts again (its measurements hold "
                                       + juce::String (seconds, 2) + " s of sound 0.5 s later)");

    proc.startLinking (splitmix::amp, 0);
    gain->beginChangeGesture();
    gain->setValueNotifyingHost (0.35f);
    gain->endChangeGesture();
    check (waitFor ([&] { return proc.getKnobInfo (splitmix::amp, 0).linked; }, 3000), "Amp knob 1 is linked to Gain");
    pump (500);   // the link's own gesture has ended
    settle();
    proc.getState().getParameter (splitmix::params::knobId (true, 1))->setValueNotifyingHost (0.9f);
    seconds = soon();
    check (startedAgain (seconds) && about (gain->getValue(), 0.9f, 0.01f), "a DAW knob that turns Gain: Level match is told ("
                                                                                + juce::String (seconds, 2) + " s)");

    settle();
    proc.hearSide (1);
    check (ready(), "B plays a copy of the amp plugin");
    seconds = soon();
    check (startedAgain (seconds), "B in place of A: Level match is told (" + juce::String (seconds, 2) + " s)");

    settle();
    proc.useBuiltIn (splitmix::amp);
    pump (100);
    seconds = soon();
    check (startedAgain (seconds), "the built-in amp in place of the plugin: Level match is told (" + juce::String (seconds, 2) + " s)");
}

void testUndoRedo()
{
    std::cout << "\nUndo and redo\n";
    SplitMixProcessor proc;
    prepare (proc);

    check (! proc.canUndo() && ! proc.canRedo(), "undo and redo start empty");

    // 1. Single drag -> undo -> redo.
    const float initialClean = getReal (proc, id::cleanLevel);
    gestureReal (proc, id::cleanLevel, 42.0f);
    check (proc.canUndo() && ! proc.canRedo(), "gesture pushes an undo step");
    proc.undo();
    check (about (getReal (proc, id::cleanLevel), initialClean, 0.2f), "undo restores Clean level");
    check (! proc.canUndo() && proc.canRedo(), "undo moves step to redo");
    proc.redo();
    check (about (getReal (proc, id::cleanLevel), 42.0f, 0.2f), "redo restores Clean level");

    // 2. Rapid wheel/key coalescing on same param within 500 ms -> 1 step; after 550 ms -> 2nd step.
    const float initialAmp = getReal (proc, id::ampLevel);
    gestureReal (proc, id::ampLevel, 25.0f);
    gestureReal (proc, id::ampLevel, 35.0f);
    proc.undo();
    check (about (getReal (proc, id::ampLevel), initialAmp, 0.5f), "rapid steps on the same control coalesce into one undo step");
    proc.redo();
    check (about (getReal (proc, id::ampLevel), 35.0f, 0.5f), "redo restores coalesced end value");

    pump (560);
    gestureReal (proc, id::ampLevel, 55.0f);
    proc.undo();
    check (about (getReal (proc, id::ampLevel), 35.0f, 0.5f), "step after 500 ms is its own undo step");

    // 3. Explicit group (e.g. Level match handover: Output + Level match switch = 1 step).
    const float outBefore = getReal (proc, id::output);
    const float lmBefore = getReal (proc, id::levelMatch);
    proc.beginUndoGroup();
    gestureReal (proc, id::output, 3.5f);
    gestureReal (proc, id::levelMatch, 0.0f);
    proc.endUndoGroup();
    proc.undo();
    check (about (getReal (proc, id::output), outBefore, 0.1f) && about (getReal (proc, id::levelMatch), lmBefore, 0.1f),
           "explicit undo group restores Output and Level match in one step");

    // 4. Bypass is ignored by undo history.
    proc.redo();
    const float lmNow = getReal (proc, id::levelMatch);
    gestureReal (proc, id::bypass, 1.0f);
    proc.undo();
    check (about (getReal (proc, id::bypass), 1.0f, 0.1f) && ! about (getReal (proc, id::levelMatch), lmNow, 0.1f),
           "Bypass is ignored by undo");
    gestureReal (proc, id::bypass, 0.0f);

    // 5. Slot undo/redo keeps plugin settings, and plugin-window knob moves do not push Split Mix undo steps.
    const auto desc = testDelay (proc.getPluginList());
    if (desc.has_value())
    {
        const float cabBefore = getReal (proc, id::ampCab);
        proc.loadPlugin (splitmix::amp, *desc);
        check (waitFor ([&] { return proc.getSlotInfo (splitmix::amp).status == Status::playing; }, 5000), "plugin loaded for undo test");
        check (about (getReal (proc, id::ampCab), 0.0f, 0.1f), "loading amp plugin turned Cab off");

        // Link knob 1 to Gain, then move Gain inside the plugin window: must NOT add a Split Mix undo step.
        auto* gain = pluginParameter (proc.getHostedSlot (splitmix::amp).getInstance(), "Gain");
        if (gain != nullptr)
        {
            gain->setValueNotifyingHost (0.33f);
            pump (120);
        }

        // Remove plugin -> undo brings plugin AND Gain=0.33 back!
        proc.removeFromSlot (splitmix::amp);
        check (proc.getSlotInfo (splitmix::amp).status == Status::empty, "plugin removed from Amp slot");
        proc.undo();
        check (waitFor ([&] { return proc.getSlotInfo (splitmix::amp).status == Status::playing; }, 5000), "undo restores removed plugin");
        auto* restoredGain = pluginParameter (proc.getHostedSlot (splitmix::amp).getInstance(), "Gain");
        check (restoredGain != nullptr && about (restoredGain->getValue(), 0.33f, 0.03f), "undo restores plugin's own settings");

        // Undo the loadPlugin step -> built-in + original Cab back in 1 step!
        proc.undo();
        check (proc.getSlotInfo (splitmix::amp).source == splitmix::Source::builtIn
               && about (getReal (proc, id::ampCab), cabBefore, 0.1f),
               "undoing plugin load restores built-in amp and previous Cab in one step");
    }

    // 6. Per-side stacks: B has its own independent undo list.
    proc.hearSide (1);
    check (! proc.canUndo(), "side B starts with its own empty undo list");
    gestureReal (proc, id::cleanLevel, 15.0f);
    check (proc.canUndo(), "side B records its own undo step");
    proc.hearSide (0);
    check (proc.canUndo() && about (getReal (proc, id::cleanLevel), 42.0f, 0.2f), "side A kept its own stack and value");
    proc.hearSide (1);
    proc.undo();
    check (about (getReal (proc, id::cleanLevel), 42.0f, 0.2f), "undo on side B affects only side B");
}

//==============================================================================
// Presets: built-ins, save, load, validation, safe names, rename, delete + undo, step away/back, missing plugin.
void testPresets (const juce::File& presetFolder)
{
    std::cout << "\nPresets\n";
    presetFolder.deleteRecursively();
    presetFolder.createDirectory();

    SplitMixProcessor proc;
    prepare (proc);

    check (proc.getCurrentPresetName() == "Default" && ! proc.isCurrentPresetEdited(), "fresh processor starts on Default with no Edited dot");

    // Bypass and extra outputs must NOT set the Edited dot.
    gestureReal (proc, id::bypass, 1.0f);
    proc.setExtraOutputOn (splitmix::clean, true);
    pump (80);
    check (! proc.isCurrentPresetEdited(), "Bypass and extra outputs do not mark the preset Edited");
    gestureReal (proc, id::bypass, 0.0f);

    // Sound change sets the Edited dot.
    gestureReal (proc, id::cleanLevel, 33.0f);
    pump (80);
    check (proc.isCurrentPresetEdited(), "changing a sound control marks the preset Edited");

    // Every built-in preset loads cleanly.
    const auto& builtIns = splitmix::Presets::builtIns();
    check (builtIns.size() >= 10, "at least 10 built-in presets exist (" + juce::String ((int) builtIns.size()) + ")");
    for (const auto& b : builtIns)
    {
        proc.loadPreset ("builtin:" + b.name);
        check (proc.getCurrentPresetName() == b.name, "built-in preset loads: " + b.name);
    }

    // Save on a built-in preset creates a new user copy; A/B and plugins round-trip into a fresh processor.
    proc.loadPreset ("builtin:Default");
    gestureReal (proc, id::cleanLevel, 77.0f);
    proc.hearSide (1);
    gestureReal (proc, id::cleanLevel, 22.0f);
    const auto saveMsg = proc.savePreset();
    check (saveMsg.contains ("Default 2") && proc.getCurrentPresetName() == "Default 2" && ! proc.isCurrentPresetEdited(),
           "saving a built-in creates user copy \"Default 2\" (" + saveMsg + ")");
    check (presetFolder.getChildFile ("Default 2.splitmix").existsAsFile(), "preset file written to disk");

    // Load in a fresh processor; Bypass and extra outputs must remain untouched!
    SplitMixProcessor fresh;
    prepare (fresh);
    gestureReal (fresh, id::bypass, 1.0f);
    fresh.setExtraOutputOn (splitmix::room, true);
    fresh.loadPreset ("user:Default 2");
    check (fresh.getHeardSide() == 1 && about (getReal (fresh, id::cleanLevel), 22.0f, 0.5f), "fresh processor loads saved preset with side B heard");
    fresh.hearSide (0);
    check (about (getReal (fresh, id::cleanLevel), 77.0f, 0.5f), "saved preset keeps side A too");
    check (about (getReal (fresh, id::bypass), 1.0f, 0.1f) && fresh.isExtraOutputOn (splitmix::room),
           "loading a preset leaves Bypass and extra outputs untouched");

    // Stepping away and stepping back keeps in-memory edits.
    gestureReal (proc, id::ampDrive, 9.0f);
    pump (80);
    check (proc.isCurrentPresetEdited(), "edited Default 2 has Edited dot");
    proc.stepPreset (1);
    check (proc.getCurrentPresetName() != "Default 2", "stepPreset moves to next preset");
    proc.stepPreset (-1);
    check (proc.getCurrentPresetName() == "Default 2" && proc.isCurrentPresetEdited() && about (getReal (proc, id::ampDrive), 9.0f, 0.2f),
           "stepping back restores in-memory edits");

    // Name validation & case-insensitive collision.
    juce::String why;
    check (! splitmix::Presets::isValidName ("", why), "rejects empty name");
    check (! splitmix::Presets::isValidName (" lead", why), "rejects leading space");
    check (! splitmix::Presets::isValidName ("trail ", why), "rejects trailing space");
    check (! splitmix::Presets::isValidName (".hidden", why), "rejects leading dot");
    check (! splitmix::Presets::isValidName ("bad/name", why), "rejects slash");
    check (! splitmix::Presets::isValidName ("CON", why), "rejects Windows reserved CON");
    check (! splitmix::Presets::isValidName ("Default", why), "rejects built-in name");
    check (splitmix::Presets::isValidName ("Warm Lead 1", why), "accepts normal name");

    // Atomic rename updates file on disk and active selection.
    check (proc.renamePreset ("user:Default 2", "My Synth").isEmpty(), "rename succeeds");
    check (proc.getCurrentPresetName() == "My Synth" && presetFolder.getChildFile ("My Synth.splitmix").existsAsFile()
           && ! presetFolder.getChildFile ("Default 2.splitmix").exists(),
           "renamed file on disk and active name updated");
    proc.savePresetAsNew();
    check (proc.renamePreset ("user:My Synth 2", "my synth").isNotEmpty(), "case-insensitive collision refused");

    // Delete + Undo delete restores exact file.
    juce::String delMsg;
    check (proc.deletePreset ("user:My Synth", delMsg) && delMsg.contains ("Tap here"), "delete returns undo message");
    check (! presetFolder.getChildFile ("My Synth.splitmix").exists(), "deleted preset removed from disk");
    check (proc.undoDeletePreset() && presetFolder.getChildFile ("My Synth.splitmix").existsAsFile(), "undoDelete restores exact file");

    // Damaged, wrong-tag, newer-version and out-of-range preset files are rejected without touching sound!
    proc.loadPreset ("builtin:Default");
    gestureReal (proc, id::cleanLevel, 61.0f);
    const auto writeBad = [&] (const juce::String& name, const juce::String& xmlText)
    {
        const auto f = presetFolder.getChildFile (name + ".splitmix");
        juce::MemoryBlock block;
        juce::MemoryOutputStream out (block, false);
        out.write ("SMX1", 4);
        out.writeInt ((int) xmlText.getNumBytesAsUTF8());
        out.write (xmlText.toRawUTF8(), xmlText.getNumBytesAsUTF8());
        out.writeInt (0);
        splitmix::Presets::writeFileAtomically (f, block);
        proc.refreshPresets();
        while (proc.takeSlotMessage().isNotEmpty()) {}
        proc.loadPreset ("user:" + name);
        return proc.takeSlotMessage();
    };
    presetFolder.getChildFile ("Garbage.splitmix").replaceWithText ("not a preset at all");
    proc.refreshPresets();
    while (proc.takeSlotMessage().isNotEmpty()) {}
    proc.loadPreset ("user:Garbage");
    check (proc.takeSlotMessage().isNotEmpty() && about (getReal (proc, id::cleanLevel), 61.0f, 0.2f), "garbage preset rejected untouched");

    const auto newerMsg = writeBad ("NewerVer", R"(<SplitMixPreset presetVersion="99" heard="A"><PARAM id="clean_level" value="10"/></SplitMixPreset>)");
    check (newerMsg.contains ("newer version") && about (getReal (proc, id::cleanLevel), 61.0f, 0.2f), "newer presetVersion rejected untouched");

    const auto rangeMsg = writeBad ("BadRange", R"(<SplitMixPreset presetVersion="1" heard="A"><PARAM id="clean_level" value="999"/></SplitMixPreset>)");
    check (rangeMsg.contains ("out-of-range") && about (getReal (proc, id::cleanLevel), 61.0f, 0.2f), "out-of-range value rejected untouched");

    // Decimal comma inside preset XML loads cleanly.
    const auto commaMsg = writeBad ("CommaPreset", R"(<SplitMixPreset presetVersion="1" heard="A"><PARAM id="clean_level" value="44,5"/></SplitMixPreset>)");
    check (commaMsg.isEmpty() && about (getReal (proc, id::cleanLevel), 44.5f, 0.3f), "decimal comma preset loads cleanly");

    // Missing plugin in a preset: loads the rest, slot shows Not installed.
    const auto missingMsg = writeBad ("MissingPlug",
        R"(<SplitMixPreset presetVersion="1" heard="A"><PARAM id="clean_level" value="52"/><SLOT layer="amp" source="plugin"><PLUGIN name="GoneAmp" pluginFormatName="VST3" file="/no/such/GoneAmp.vst3" uniqueId="12345"/></SLOT></SplitMixPreset>)");
    check (missingMsg.isEmpty() && about (getReal (proc, id::cleanLevel), 52.0f, 0.3f)
           && proc.getSlotInfo (splitmix::amp).status == Status::missing,
           "missing plugin in preset loads the rest and marks slot Not installed");

    // Truncated SMX1 part or out-of-range part index rejected untouched (review finding 6).
    proc.loadPreset ("builtin:Default");
    gestureReal (proc, id::cleanLevel, 63.0f);
    {
        const auto badPartMsg = writeBad ("BadPartRef",
            R"(<SplitMixPreset presetVersion="1" heard="A"><PARAM id="clean_level" value="11"/><SLOT layer="amp" source="file" name="x.nam" part="5"/></SplitMixPreset>)");
        check (badPartMsg.isNotEmpty() && about (getReal (proc, id::cleanLevel), 63.0f, 0.2f),
               "preset with out-of-range part index rejected untouched");

        const auto truncFile = presetFolder.getChildFile ("Truncated.splitmix");
        const juce::String xmlText (R"(<SplitMixPreset presetVersion="1" heard="A"><PARAM id="clean_level" value="12"/></SplitMixPreset>)");
        juce::MemoryBlock block;
        juce::MemoryOutputStream out (block, false);
        out.write ("SMX1", 4);
        out.writeInt ((int) xmlText.getNumBytesAsUTF8());
        out.write (xmlText.toRawUTF8(), xmlText.getNumBytesAsUTF8());
        out.writeInt (1);       // claims 1 part
        out.writeInt (1000);    // claims 1000 bytes, none follow
        splitmix::Presets::writeFileAtomically (truncFile, block);
        proc.refreshPresets();
        while (proc.takeSlotMessage().isNotEmpty()) {}
        proc.loadPreset ("user:Truncated");
        check (proc.takeSlotMessage().isNotEmpty() && about (getReal (proc, id::cleanLevel), 63.0f, 0.2f),
               "truncated SMX1 preset file rejected untouched");
    }

    // Re-tapping active edited preset keeps newer live edits (review finding 9), and Delete undo preserves live Edited flag.
    proc.loadPreset ("user:My Synth");
    gestureReal (proc, id::cleanLevel, 41.0f);
    waitFor ([&] { return proc.isCurrentPresetEdited(); }, 500);
    proc.stepPreset (1);
    proc.stepPreset (-1);
    gestureReal (proc, id::cleanLevel, 88.0f);
    waitFor ([&] { return proc.isCurrentPresetEdited(); }, 500);
    proc.loadPreset ("user:My Synth");
    check (about (getReal (proc, id::cleanLevel), 88.0f, 0.2f) && proc.isCurrentPresetEdited(),
           "re-loading already-active edited preset keeps newer live edits");
    juce::String delMsg2;
    check (proc.deletePreset ("user:My Synth", delMsg2) && proc.undoDeletePreset() && proc.isCurrentPresetEdited(),
           "Delete undo preserves live Edited mark on active preset");

    // Non-48 kHz prepareToPlay reports exact built-in amp latency immediately (review finding 7).
    {
        SplitMixProcessor p44;
        p44.setPlayConfigDetails (2, 2, 44100.0, 512);
        p44.prepareToPlay (44100.0, 512);
        check (p44.getLatencySamples() > 0, "44.1 kHz prepareToPlay reports non-zero amp resampling latency at once (" + juce::String (p44.getLatencySamples()) + ")");
    }
}

//==============================================================================
// MIDI learn: continuous CC, fast CC press < 33 ms, Note-On vel 0 ignored, synth notes ignored
// while learning continuous, Note-On toggle, Cab step, persistence, zero audio-thread allocations.
void testMidiLearn (const juce::File& midiFile)
{
    std::cout << "\nMIDI learn\n";
    midiFile.deleteFile();

    SplitMixProcessor proc;
    prepare (proc);
    proc.clearAllMidiLinks();

    const auto feedMidi = [&] (const juce::MidiBuffer& inMidi, bool countAlloc = false)
    {
        juce::AudioBuffer<float> buf (2, 128);
        buf.clear();
        juce::MidiBuffer midi (inMidi);
        countingAllocations = countAlloc;
        proc.processBlock (buf, midi);
        countingAllocations = false;
    };

    // 1. Continuous control: synth Note-On is ignored while learning; CC 21 on ch 2 is learned.
    proc.startMidiLearn (id::cleanLevel);
    check (proc.getMidiLearningParam() == id::cleanLevel, "Learn armed for Clean level");
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        feedMidi (m);
        pump (100);
        check (proc.getMidiLearningParam() == id::cleanLevel, "synth Note-On does not hijack continuous Learn");
    }
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::controllerEvent (2, 21, 90), 0);
        feedMidi (m);
        waitFor ([&] { return proc.getMidiLearningParam().isEmpty(); }, 500);
        check (proc.getMidiLearningParam().isEmpty() && proc.getMidiLinkLabel (id::cleanLevel) == "CC 21, ch 2",
               "continuous Learn captures CC 21, ch 2 (" + proc.getMidiLinkLabel (id::cleanLevel) + ")");
    }
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::controllerEvent (2, 21, 64), 0);
        feedMidi (m);
        waitFor ([&] { return about (getReal (proc, id::cleanLevel), 100.0f * (64.0f / 127.0f), 1.0f); }, 500);
        check (about (getReal (proc, id::cleanLevel), 100.0f * (64.0f / 127.0f), 1.0f),
               "CC 21 moves Clean level (" + juce::String (getReal (proc, id::cleanLevel), 1) + "%)");
    }

    // 2. Toggle control (Amp mute): fast CC press (< 33 ms, 127 then 0 in one block!) learns and toggles.
    proc.startMidiLearn (id::ampMute);
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::controllerEvent (1, 30, 127), 0);
        m.addEvent (juce::MidiMessage::controllerEvent (1, 30, 0), 10);
        feedMidi (m);
        waitFor ([&] { return proc.getMidiLinkLabel (id::ampMute) == "CC 30"; }, 500);
        check (proc.getMidiLinkLabel (id::ampMute) == "CC 30", "Mute learned CC 30");
    }
    {
        check (getReal (proc, id::ampMute) < 0.5f, "Amp mute starts off");
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::controllerEvent (1, 30, 127), 0);
        m.addEvent (juce::MidiMessage::controllerEvent (1, 30, 0), 5);
        feedMidi (m);
        waitFor ([&] { return getReal (proc, id::ampMute) >= 0.5f; }, 500);
        check (getReal (proc, id::ampMute) >= 0.5f, "fast CC press (< 33 ms) flips Amp mute on");
        feedMidi (m);
        waitFor ([&] { return getReal (proc, id::ampMute) < 0.5f; }, 500);
        check (getReal (proc, id::ampMute) < 0.5f, "second fast CC press flips Amp mute off");
    }

    // 3. Note-On vel 0 ignored; Note-On vel > 0 learns and toggles Clean solo.
    proc.startMidiLearn (id::cleanSolo);
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 0), 0);
        feedMidi (m);
        pump (100);
        check (proc.getMidiLearningParam() == id::cleanSolo, "Note-On velocity 0 ignored during Learn");
    }
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        feedMidi (m);
        waitFor ([&] { return proc.getMidiLinkLabel (id::cleanSolo) == "Note C3"; }, 500);
        check (proc.getMidiLinkLabel (id::cleanSolo) == "Note C3", "Clean solo learned Note C3 (" + proc.getMidiLinkLabel (id::cleanSolo) + ")");
    }
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        feedMidi (m);
        waitFor ([&] { return getReal (proc, id::cleanSolo) >= 0.5f; }, 500);
        check (getReal (proc, id::cleanSolo) >= 0.5f, "Note C3 toggles Clean solo on");
    }

    // 4. Cab steps on press.
    proc.startMidiLearn (id::ampCab);
    {
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 0);
        feedMidi (m);
        waitFor ([&] { return proc.getMidiLinkLabel (id::ampCab) == "Note D3"; }, 500);
        check (proc.getMidiLinkLabel (id::ampCab) == "Note D3", "Cab learned Note D3");
    }
    {
        const int before = juce::roundToInt (getReal (proc, id::ampCab));
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 0);
        feedMidi (m);
        waitFor ([&] { return juce::roundToInt (getReal (proc, id::ampCab)) == (before + 1) % 4; }, 500);
        const int after = juce::roundToInt (getReal (proc, id::ampCab));
        check (after == (before + 1) % 4, "Note D3 steps Cab (" + juce::String (before) + " -> " + juce::String (after) + ")");
    }

    // 5. Persistence: a fresh MidiMap on the same file sees all links.
    {
        splitmix::MidiMap reloaded (midiFile);
        const auto links = reloaded.listLinks();
        check (links.size() == 4, "fresh MidiMap reloads all 4 persisted links (" + juce::String ((int) links.size()) + ")");
    }

    // 6. Zero allocations on the audio thread when processing dense MIDI including SysEx (review finding 3).
    {
        juce::MidiBuffer m;
        const juce::uint8 sysexData[24] { 0x7e, 0x7f, 0x06, 0x01, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20 };
        m.addEvent (juce::MidiMessage::createSysExMessage (sysexData, (int) sizeof (sysexData)), 0);
        for (int i = 0; i < 16; ++i)
        {
            m.addEvent (juce::MidiMessage::controllerEvent (2, 21, (i * 7) & 127), i + 1);
            m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), i + 20);
        }
        allocationsWhilePlaying.store (0);
        feedMidi (m, true);
        check (allocationsWhilePlaying.load() == 0, "zero audio-thread allocations in processBlock with CC, Note and SysEx MIDI (" + juce::String (allocationsWhilePlaying.load()) + ")");
    }
    proc.clearAllMidiLinks();
}

//==============================================================================
// Custom VST3 plugin folders persisted in PluginList <FOLDERS>.
void testPluginFolders()
{
    std::cout << "\nPlugin folders\n";
    const auto temp = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("split-mix-folders-test-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
    temp.createDirectory();
    const auto extraFolder = temp.getChildFile ("ExtraVST3");
    extraFolder.createDirectory();

    auto opts = testOptions();
    opts.listFile = temp.getChildFile ("plugins.xml");
    opts.vst3Folders = juce::FileSearchPath();

    {
        PluginList list (opts);
        check (list.getUserFolders().isEmpty(), "custom plugin folders start empty");
        list.addUserFolder (extraFolder);
        check (list.getUserFolders().size() == 1 && list.getUserFolders()[0] == extraFolder.getFullPathName(), "addUserFolder stores folder");
        list.addUserFolder (extraFolder);
        check (list.getUserFolders().size() == 1, "duplicate addUserFolder is ignored");
    }
    {
        PluginList reloaded (opts);
        check (reloaded.getUserFolders().size() == 1 && reloaded.getUserFolders()[0] == extraFolder.getFullPathName(),
               "custom plugin folders persist across PluginList reload");
        reloaded.removeUserFolder (extraFolder.getFullPathName());
        check (reloaded.getUserFolders().isEmpty(), "removeUserFolder removes folder");
    }
    {
        PluginList reloaded2 (opts);
        check (reloaded2.getUserFolders().isEmpty(), "removed plugin folder stays removed after reload");
    }
    temp.deleteRecursively();
}
} // namespace

// "--ir-folder <folder>": reads every WAV and AIFF file under a folder as a room recording and as
// a cab file, and says which ones Split Mix refuses and why. Not part of ctest: for a real
// collection of impulse responses on this computer.
static int checkImpulseFolder (const juce::File& folder)
{
    int total = 0, roomRefused = 0, cabRefused = 0;
    double slowest = 0.0;
    juce::String slowestName;
    for (const auto& entry : juce::RangedDirectoryIterator (folder, true, "*.wav;*.aif;*.aiff;*.WAV;*.AIF;*.AIFF"))
    {
        const auto file = entry.getFile();
        juce::MemoryBlock bytes;
        if (! file.loadFileAsData (bytes))
            continue;
        ++total;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        juce::String problem;
        const auto room = splitmix::user::readImpulse (bytes, file.getFileName(), true, problem);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        if (ms > slowest) { slowest = ms; slowestName = file.getFileName(); }
        if (room == nullptr)
        {
            ++roomRefused;
            std::cout << "room refused: " << file.getRelativePathFrom (folder) << ": " << problem << "\n";
        }
        juce::String cabProblem;
        if (splitmix::user::readImpulse (bytes, file.getFileName(), false, cabProblem) == nullptr)
            ++cabRefused;
    }
    std::cout << total << " files: " << roomRefused << " refused as a room, " << cabRefused << " as a cab. Slowest read "
              << juce::String (slowest, 0) << " ms (" << slowestName << ")\n";
    return 0;
}

static void testReviewHostFixes()
{
    using splitmix::host::HostedSlot;
    std::cout << "\nReview host fixes\n";
    // 1. reset() clears room tail and getTailLengthSeconds() tracks the real room tail.
    {
        SplitMixProcessor p;
        auto* ampOn = p.getState().getParameter (splitmix::params::id::ampOn);
        auto* cleanLevel = p.getState().getParameter (splitmix::params::id::cleanLevel);
        auto* roomLevel = p.getState().getParameter (splitmix::params::id::roomLevel);
        auto* roomModel = p.getState().getParameter (splitmix::params::id::roomModel);
        auto* roomSize = p.getState().getParameter (splitmix::params::id::roomSize);
        ampOn->setValueNotifyingHost (0.0f);
        cleanLevel->setValueNotifyingHost (0.0f);
        roomLevel->setValueNotifyingHost (1.0f);
        roomModel->setValueNotifyingHost (roomModel->convertTo0to1 (1.0f)); // hall
        roomSize->setValueNotifyingHost (1.0f);
        p.prepareToPlay (48000.0, 512);
        const auto hallTail = p.getTailLengthSeconds();
        check (hallTail > 1.5, "getTailLengthSeconds() reports hall room tail (" + juce::String (hallTail, 2) + " s)");

        // Feed a loud burst, then call reset(), then process silence.
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        for (int b = 0; b < 10; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                    buf.setSample (ch, i, (i % 17 == 0) ? 0.8f : -0.1f);
            p.processBlock (buf, midi);
        }
        p.reset();
        float peak = 0.0f;
        for (int b = 0; b < 4; ++b)
        {
            buf.clear();
            p.processBlock (buf, midi);
            peak = juce::jmax (peak, buf.getMagnitude (0, 512));
        }
        const auto peakDb = 20.0 * std::log10 (peak + 1.0e-12);
        check (peakDb < -100.0, "SplitMixProcessor::reset() clears room reverb tail (" + juce::String (peakDb, 1) + " dBFS)");
    }

    // 2. Newer stateVersion warns and preserves unknown <PARAM> entries on re-save.
    {
        SplitMixProcessor p;
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        juce::Array<juce::MemoryBlock> parts;
        auto xml = SplitMixProcessor::readProject (saved.getData(), (int) saved.getSize(), &parts);
        check (xml != nullptr, "readProject parses saved state");
        if (xml != nullptr)
        {
            xml->setAttribute ("stateVersion", SplitMixProcessor::stateVersion + 5);
            auto* futureParam = xml->createNewChildElement ("PARAM");
            futureParam->setAttribute ("id", "future_magic_knob");
            futureParam->setAttribute ("value", 42.0);

            juce::MemoryBlock modified;
            juce::AudioProcessor::copyXmlToBinary (*xml, modified);
            p.setStateInformation (modified.getData(), (int) modified.getSize());
            const auto msg = p.takeSlotMessage();
            check (msg.containsIgnoreCase ("newer version"), "loading a newer stateVersion warns the user: " + msg);

            juce::MemoryBlock resaved;
            p.getStateInformation (resaved);
            auto xmlAfter = SplitMixProcessor::readProject (resaved.getData(), (int) resaved.getSize());
            check (xmlAfter != nullptr && xmlAfter->getChildByAttribute ("id", "future_magic_knob") != nullptr,
                   "unknown future PARAM survives round-trip save");
        }
    }

    // 3. Failed/missing plugin recall preserves projectState and knob links when re-picked.
    {
        const auto effects = PluginList (testOptions()).getEffects();
        juce::PluginDescription delayDesc;
        for (const auto& d : effects)
            if (d.name.containsIgnoreCase ("Delay"))
                delayDesc = d;
        if (delayDesc.name.isNotEmpty())
        {
            SplitMixProcessor p;
            p.prepareToPlay (48000.0, 512);
            auto& slot = p.getHostedSlot (splitmix::amp);
            // Simulate a previous crash pedal so fromProject load puts the slot into Status::failed
            // while holding its saved state and knob links.
            const auto pedal = p.getPluginList().getListFile().getSiblingFile ("Split Mix loading.txt");
            pedal.replaceWithText (delayDesc.createIdentifierString() + "\t99999999\tdead\n");

            juce::MemoryBlock fakeState ("preserved-bytes", 15);
            std::array<HostedSlot::Link, HostedSlot::numKnobs> links {};
            links[0] = { "delay_samples", "Delay" };
            slot.load (delayDesc, fakeState, links, true);
            check (slot.getStatus() == HostedSlot::Status::failed, "pedal-blocked plugin starts in failed status with links held");

            // Now user re-picks the same plugin -> loads cleanly AND preserves saved knob links!
            p.loadPlugin (splitmix::amp, delayDesc);
            pump (100);
            check (slot.getStatus() == HostedSlot::Status::playing, "re-picking plugin transitions failed -> playing");
            check (slot.getLinks()[0].paramId == "delay_samples", "re-picking plugin preserves saved knob links");
        }
    }
}

//==============================================================================
// Phase 5b: A/B crossfader (dual hosted plugins with different latencies, same-plugin linked knob
// morphing without modifying other APVTS params, state v5 recall & v4 migration, MIDI learn,
// undo/redo and Edited mark).
static void testAbMorphHost (const juce::File& presetFolder, const juce::File& midiFile)
{
    std::cout << "\nPhase 5b: A/B morph (host)\n";

    const auto findDelayDesc = [] () -> juce::PluginDescription
    {
        const auto effects = PluginList (testOptions()).getEffects();
        for (const auto& d : effects)
            if (d.name.containsIgnoreCase ("Delay"))
                return d;
        return {};
    };

    // 1. State v5 round-trip + v4 migration (heard="B" without ab_morph loads at 100%).
    {
        SplitMixProcessor p;
        prepare (p);
        gestureReal (p, id::cleanLevel, 20.0f);
        p.hearSide (1);
        gestureReal (p, id::cleanLevel, 80.0f);
        gestureReal (p, id::abMorph, 42.0f);
        pump (60);
        check (p.isCurrentPresetEdited(), "moving ab_morph marks preset Edited");

        juce::MemoryBlock saved;
        p.getStateInformation (saved);

        SplitMixProcessor restored;
        prepare (restored);
        restored.setStateInformation (saved.getData(), (int) saved.getSize());
        pump (60);
        check (about (getReal (restored, id::abMorph), 42.0f, 0.2f), "state v5 restores ab_morph at 42%");
        check (restored.hasSideB() && restored.getHeardSide() == 1, "state v5 restores Side B and editSide");

        // User preset round-trips ab_morph too.
        const auto msg = p.savePresetAsNew();
        const auto presetName = p.getCurrentPresetName();
        SplitMixProcessor fromPreset;
        prepare (fromPreset);
        fromPreset.loadPreset ("user:" + presetName);
        pump (60);
        check (about (getReal (fromPreset, id::abMorph), 42.0f, 0.2f), "user preset restores ab_morph (" + msg + ")");

        // Simulate a Phase 5 (stateVersion 4) project with heard="B" and no ab_morph entry.
        juce::Array<juce::MemoryBlock> parts;
        auto xml = SplitMixProcessor::readProject (saved.getData(), (int) saved.getSize(), &parts);
        if (xml != nullptr)
        {
            xml->setAttribute ("stateVersion", 4);
            xml->setAttribute ("heard", "B");
            if (auto* mElem = xml->getChildByAttribute ("id", id::abMorph))
                xml->removeChildElement (mElem, true);
            juce::MemoryBlock v4;
            juce::AudioProcessor::copyXmlToBinary (*xml, v4);
            SplitMixProcessor migrated;
            prepare (migrated);
            migrated.setStateInformation (v4.getData(), (int) v4.getSize());
            pump (60);
            check (about (getReal (migrated, id::abMorph), 100.0f, 0.2f), "v4 state with heard=B initializes ab_morph to 100%");
        }
        juce::ignoreUnused (presetFolder);
    }

    // 2. Undo/Redo includes ab_morph; DAW automation of ab_morph lazily creates Side B without touching other params.
    {
        SplitMixProcessor p;
        prepare (p);
        gestureReal (p, id::cleanLevel, 25.0f);
        gestureReal (p, id::abMorph, 50.0f);
        pump (80);
        check (p.hasSideB(), "moving ab_morph off 0% lazily creates Side B");
        check (p.getHeardSide() == 0, "lazy Side B creation keeps editSide on A");
        check (about (getReal (p, id::cleanLevel), 25.0f, 0.2f), "moving ab_morph leaves clean_level untouched");

        p.undo();
        check (about (getReal (p, id::abMorph), 0.0f, 0.2f), "Undo takes back ab_morph move");
        p.redo();
        check (about (getReal (p, id::abMorph), 50.0f, 0.2f), "Redo restores ab_morph move");
    }

    // 3. MIDI learn on ab_morph slides smoothly via CC.
    {
        midiFile.deleteFile();
        SplitMixProcessor p;
        prepare (p);
        p.startMidiLearn (id::abMorph);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        buf.clear();
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 27, 64), 0);
        p.processBlock (buf, midi);
        waitFor ([&] { return p.getMidiLinkLabel (id::abMorph).contains ("CC 27"); }, 500);
        check (p.getMidiLinkLabel (id::abMorph).contains ("CC 27"), "MIDI learn links CC 27 to ab_morph");

        midi.clear();
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 27, 100), 0);
        p.processBlock (buf, midi);
        waitFor ([&] { return getReal (p, id::abMorph) > 70.0f; }, 500);
        check (about (getReal (p, id::abMorph), 100.0f * (100.0f / 127.0f), 1.5f), "MIDI CC 27 moves ab_morph smoothly");
        p.clearAllMidiLinks();
    }

    // 4. Same hosted plugin on A and B: linked knob slides mid-morph without writing back to other APVTS params.
    if (const auto delayDesc = findDelayDesc(); delayDesc.name.isNotEmpty())
    {
        SplitMixProcessor p;
        prepare (p);
        p.loadPlugin (splitmix::amp, delayDesc);
        waitFor ([&] { return p.getHostedSlot (0, splitmix::amp).isPlaying(); }, 3000);
        check (p.getHostedSlot (0, splitmix::amp).isPlaying(), "test delay plugin loads on Side A");

        // Link Amp knob 1 to the test plugin's Delay/Gain parameter (index 0).
        auto* instA = p.getHostedSlot (0, splitmix::amp).getInstance();
        if (instA != nullptr && ! instA->getParameters().isEmpty())
        {
            p.startLinking (splitmix::amp, 0);
            instA->getParameters()[0]->setValueNotifyingHost (0.2f);
            waitFor ([&] { return p.getKnobInfo (splitmix::amp, 0).linked; }, 1000);
            check (p.getKnobInfo (splitmix::amp, 0).linked, "Amp knob 1 links to hosted plugin parameter");

            const auto knob1Id = splitmix::params::knobId (true, 1);
            gestureReal (p, knob1Id.toRawUTF8(), 20.0f);
            pump (60);

            // Switch to Side B (clones same plugin & link), set Amp knob 1 to 80% on B, return to A.
            p.hearSide (1);
            waitFor ([&] { return p.getHostedSlot (1, splitmix::amp).isPlaying() && p.getHeardSide() == 1; }, 3000);
            gestureReal (p, knob1Id.toRawUTF8(), 80.0f);
            pump (60);
            p.hearSide (0);
            pump (60);
            check (about (getReal (p, knob1Id.toRawUTF8()), 20.0f, 0.5f), "Side A keeps Amp knob 1 at 20%");

            // Automate ab_morph to 50%: plugin parameter glides to ~0.5 while APVTS Amp knob 1 stays at 20%!
            if (auto* mp = p.getState().getParameter (id::abMorph))
                mp->setValueNotifyingHost (0.5f);
            juce::AudioBuffer<float> buf (2, 256);
            juce::MidiBuffer midi;
            for (int b = 0; b < 8; ++b)
            {
                buf.clear();
                p.processBlock (buf, midi);
            }
            pump (100);
            auto* instB = p.getHostedSlot (1, splitmix::amp).getInstance();
            const float valA = instA->getParameters()[0]->getValue();
            const float valB = instB != nullptr ? instB->getParameters()[0]->getValue() : -1.0f;
            check (about (valA, 0.5f, 0.03f) && about (valB, 0.5f, 0.03f),
                   "at 50% morph, linked knob slides both plugin copies to 0.5 (got " + juce::String (valA, 2) + ", " + juce::String (valB, 2) + ")");
            check (about (getReal (p, knob1Id.toRawUTF8()), 20.0f, 0.5f),
                   "morphing linked knob never overwrites APVTS Amp knob 1 (stayed " + juce::String (getReal (p, knob1Id.toRawUTF8()), 1) + "%)");

            // Review regression (Finding 6): saving mid-morph at 50% and reloading keeps Side A at 20% and Side B at 80%.
            juce::MemoryBlock midSaved;
            p.getStateInformation (midSaved);
            SplitMixProcessor midRestored;
            prepare (midRestored);
            midRestored.setStateInformation (midSaved.getData(), (int) midSaved.getSize());
            waitFor ([&] { return midRestored.getHostedSlot (0, splitmix::amp).isPlaying()
                               && midRestored.getHostedSlot (1, splitmix::amp).isPlaying(); }, 3000);
            pump (100);
            check (about (getReal (midRestored, knob1Id.toRawUTF8()), 20.0f, 0.5f)
                   && about (midRestored.getSideParamValue (1, knob1Id), 80.0f, 0.5f),
                   "mid-morph project save/reload keeps Side A (20%) and Side B (80%) knobs uncorrupted ("
                   + juce::String (getReal (midRestored, knob1Id.toRawUTF8()), 1) + "%, "
                   + juce::String (midRestored.getSideParamValue (1, knob1Id), 1) + "%)");

            // Return ab_morph to 0%: Side A restores to 0.2 cleanly.
            if (auto* mp = p.getState().getParameter (id::abMorph))
                mp->setValueNotifyingHost (0.0f);
            for (int b = 0; b < 8; ++b)
            {
                buf.clear();
                p.processBlock (buf, midi);
            }
            pump (100);
            check (about (instA->getParameters()[0]->getValue(), 0.2f, 0.03f),
                   "returning morph to 0% restores Side A plugin parameter to 0.2");

            // 5. Different latencies across A (64 samples) and B (256 samples): reported latency stays 256
            //    at 0%, 50%, and 100%, and both sides align on one impulse at 50%.
            if (instB != nullptr && instB->getParameters().size() >= 2)
            {
                p.hearSide (1);
                pump (60);
                instB->getParameters()[1]->setValueNotifyingHost (1.0f);   // "Long" = 256 samples on B
                waitFor ([&]
                {
                    buf.clear();
                    p.processBlock (buf, midi);
                    return p.getLatencySamples() == 256;
                }, 2000);
                check (p.getLatencySamples() == 256, "reported latency updates to 256 when Side B uses Long delay (" + juce::String (p.getLatencySamples()) + ")");

                p.hearSide (0);
                if (auto* mp = p.getState().getParameter (id::abMorph))
                    mp->setValueNotifyingHost (0.5f);
                for (int b = 0; b < 12; ++b)
                {
                    buf.clear();
                    p.processBlock (buf, midi);
                }
                pump (80);
                check (p.getLatencySamples() == 256, "reported latency stays 256 while morphing between 64 and 256 (" + juce::String (p.getLatencySamples()) + ")");
            }
        }
    }
}

static void testPhase5cRoomThrows (const juce::File& midiFile)
{
    std::cout << "\nRoom send throws (phase 5c host)\n";

    // 1. State v6 save/reload preserves Clean and Amp throws on both Side A and Side B.
    {
        SplitMixProcessor a;
        prepare (a);
        gestureReal (a, id::roomSendClean, 62.5f);
        gestureReal (a, id::roomSendAmp, 40.0f);
        pump (40);
        a.hearSide (1);
        pump (40);
        gestureReal (a, id::roomSendClean, 15.0f);
        gestureReal (a, id::roomSendAmp, 85.0f);
        a.hearSide (0);
        pump (40);

        juce::MemoryBlock saved;
        a.getStateInformation (saved);

        SplitMixProcessor b;
        prepare (b);
        b.setStateInformation (saved.getData(), (int) saved.getSize());
        pump (60);
        check (about (getReal (b, id::roomSendClean), 62.5f, 0.2f) && about (getReal (b, id::roomSendAmp), 40.0f, 0.2f),
               "state v6 restores Side A Clean (62.5%) and Amp (40%) room throws");
        check (about (b.getSideParamValue (1, id::roomSendClean), 15.0f, 0.2f)
               && about (b.getSideParamValue (1, id::roomSendAmp), 85.0f, 0.2f),
               "state v6 restores Side B Clean (15%) and Amp (85%) room throws");
    }

    // 2. Legacy v5 migration: room_hears=1 or amp_on=0 migrates missing room_send_clean to 100%.
    {
        SplitMixProcessor a;
        prepare (a);
        gestureReal (a, id::roomHears, 1.0f);
        juce::MemoryBlock saved;
        a.getStateInformation (saved);
        auto xml = SplitMixProcessor::readProject (saved.getData(), (int) saved.getSize(), nullptr);
        check (xml != nullptr, "readProject parses saved v6 state");
        if (xml != nullptr)
        {
            xml->setAttribute ("stateVersion", 5);
            for (auto* c = xml->getFirstChildElement(); c != nullptr;)
            {
                auto* next = c->getNextElement();
                const auto pid = c->getStringAttribute ("id");
                if (c->hasTagName ("PARAM") && (pid == id::roomSendClean || pid == id::roomSendAmp))
                    xml->removeChildElement (c, true);
                c = next;
            }
            juce::MemoryBlock v5;
            juce::AudioProcessor::copyXmlToBinary (*xml, v5);

            SplitMixProcessor migrated;
            prepare (migrated);
            migrated.setStateInformation (v5.getData(), (int) v5.getSize());
            pump (60);
            check (about (getReal (migrated, id::roomSendClean), 100.0f, 0.2f)
                   && about (getReal (migrated, id::roomSendAmp), 100.0f, 0.2f),
                   "v5 state with room_hears=1 migrates room_send_clean to 100% and room_send_amp to 100%");
        }
    }

    // 2b. Legacy v5 migration: amp_on=0 on Side A and room_hears=1 on unheard Side B (<SIDE>) both migrate;
    //     v6 state with amp_on=0 and explicit room_send_clean=0 is never overwritten.
    {
        SplitMixProcessor a;
        prepare (a);
        gestureReal (a, id::ampOn, 0.0f);
        gestureReal (a, id::roomSendClean, 0.0f);
        a.hearSide (1);
        pump (40);
        gestureReal (a, id::roomHears, 1.0f);
        a.hearSide (0);
        pump (40);

        juce::MemoryBlock savedV6;
        a.getStateInformation (savedV6);

        // v6 reload must preserve explicit room_send_clean = 0% even though amp_on = 0.
        {
            SplitMixProcessor reloaded;
            prepare (reloaded);
            reloaded.setStateInformation (savedV6.getData(), (int) savedV6.getSize());
            pump (60);
            check (about (getReal (reloaded, id::roomSendClean), 0.0f, 0.2f),
                   "v6 state with amp_on=0 and explicit room_send_clean=0 keeps 0%");
        }

        // Strip room_send_* from both heard and unheard <SIDE> to simulate a v5 project.
        auto xml = SplitMixProcessor::readProject (savedV6.getData(), (int) savedV6.getSize(), nullptr);
        if (xml != nullptr)
        {
            xml->setAttribute ("stateVersion", 5);
            const auto stripThrows = [] (juce::XmlElement& el)
            {
                for (auto* c = el.getFirstChildElement(); c != nullptr;)
                {
                    auto* next = c->getNextElement();
                    const auto pid = c->getStringAttribute ("id");
                    if (c->hasTagName ("PARAM") && (pid == id::roomSendClean || pid == id::roomSendAmp))
                        el.removeChildElement (c, true);
                    c = next;
                }
            };
            stripThrows (*xml);
            if (auto* sideXml = xml->getChildByName ("SIDE"))
                stripThrows (*sideXml);

            juce::MemoryBlock v5;
            juce::AudioProcessor::copyXmlToBinary (*xml, v5);

            SplitMixProcessor migrated;
            prepare (migrated);
            migrated.setStateInformation (v5.getData(), (int) v5.getSize());
            pump (60);
            check (about (getReal (migrated, id::roomSendClean), 100.0f, 0.2f),
                   "v5 state with amp_on=0 migrates missing room_send_clean to 100%");
            check (about (migrated.getSideParamValue (1, id::roomSendClean), 100.0f, 0.2f),
                   "v5 unheard Side B with room_hears=1 migrates missing room_send_clean to 100%");
        }
    }

    // 3. MIDI learn works on room_send_clean and room_send_amp.
    {
        midiFile.deleteFile();
        SplitMixProcessor p;
        prepare (p);
        p.startMidiLearn (id::roomSendClean);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        buf.clear();
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 28, 64), 0);
        p.processBlock (buf, midi);
        waitFor ([&] { return p.getMidiLinkLabel (id::roomSendClean).contains ("CC 28"); }, 500);
        check (p.getMidiLinkLabel (id::roomSendClean).contains ("CC 28"), "MIDI learn links CC 28 to room_send_clean");

        midi.clear();
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 28, 127), 0);
        p.processBlock (buf, midi);
        waitFor ([&] { return getReal (p, id::roomSendClean) > 95.0f; }, 500);
        check (about (getReal (p, id::roomSendClean), 100.0f, 1.0f), "MIDI CC 28 throws room_send_clean to 100%");
        p.clearAllMidiLinks();
    }

    // 4. Factory preset "Clean with a little air" sets Clean throw to 100% and Amp throw to 100%.
    {
        SplitMixProcessor p;
        prepare (p);
        p.loadPreset ("builtin:Clean with a little air");
        pump (60);
        check (about (getReal (p, id::roomSendClean), 100.0f, 0.2f) && about (getReal (p, id::roomSendAmp), 100.0f, 0.2f),
               "factory preset 'Clean with a little air' loads with Clean throw 100% and Amp throw 100%");
    }
}

//==============================================================================
// Full-processor harness: hitting the A or B button while a long room reverb tail is ringing
// must let the departing room's tail spill over naturally instead of cutting off abruptly.
static void testAbReverbSpillover()
{
    std::cout << "\nA/B button reverb spillover (full processor harness)\n";

    SplitMixProcessor p;
    prepare (p);

    // Side A: Stairwell (index 5), Room only, Size 100%, Clean throw 100%, Level match off.
    gestureReal (p, id::cleanLevel, 0.0f);
    gestureReal (p, id::ampLevel, 0.0f);
    gestureReal (p, id::roomLevel, 100.0f);
    gestureReal (p, id::ampOn, 0.0f);
    gestureReal (p, id::roomOn, 1.0f);
    gestureReal (p, id::roomSendClean, 100.0f);
    gestureReal (p, id::roomSendAmp, 0.0f);
    gestureReal (p, id::roomSize, 100.0f);
    gestureReal (p, id::roomModel, 5.0f);   // Stairwell
    gestureReal (p, id::levelMatch, 0.0f);

    // Side B: Large hall (index 4), different room so A and B use two stages.
    p.hearSide (1);
    pump (60);
    gestureReal (p, id::roomModel, 4.0f);   // Large hall
    p.hearSide (0);
    pump (120);

    const auto renderRmsDb = [&p] (int totalSamples, bool withBurst, float& maxStep) -> double
    {
        juce::AudioBuffer<float> buf (8, 256);
        juce::MidiBuffer midi;
        double sumSq = 0.0;
        float prevL = 0.0f;
        bool hasPrev = false;
        maxStep = 0.0f;
        int done = 0;
        while (done < totalSamples)
        {
            const int n = juce::jmin (256, totalSamples - done);
            buf.setSize (8, n, false, false, true);
            buf.clear();
            if (withBurst)
            {
                for (int i = 0; i < n; ++i)
                {
                    const float t = (float) (done + i) / 48000.0f;
                    const float s = 0.5f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * t)
                                  + 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * 660.0f * t);
                    buf.setSample (0, i, s);
                    buf.setSample (1, i, s);
                }
            }
            midi.clear();
            p.processBlock (buf, midi);
            const auto* l = buf.getReadPointer (0);
            for (int i = 0; i < n; ++i)
            {
                sumSq += (double) l[i] * (double) l[i];
                if (hasPrev)
                    maxStep = juce::jmax (maxStep, std::abs (l[i] - prevL));
                prevL = l[i];
                hasPrev = true;
            }
            done += n;
        }
        return 10.0 * std::log10 (juce::jmax (sumSq / (double) juce::jmax (1, totalSamples), 1.0e-12));
    };

    // Let IrWorker AND JUCE's background Convolution FFT builder finish loading Stairwell (11 s) and Large hall.
    float step = 0.0f;
    for (int i = 0; i < 6; ++i)
    {
        renderRmsDb (4800, false, step);
        pump (120);
    }

    // Direction 1: Hit a 60 ms note on A, let Stairwell ring for 400 ms, then press B button!
    renderRmsDb (2880, true, step);
    const double beforeBDb = renderRmsDb (19200, false, step);
    p.hearSide (1);   // exact B button action (setEditSide(1, true) -> ab_morph = 100%)
    pump (20);
    const double afterBDb = renderRmsDb (14400, false, step);   // next 300 ms after pressing B
    check (beforeBDb > -45.0 && afterBDb > beforeBDb - 18.0 && step < 0.25f,
           "pressing B while A's Stairwell rings spills over smoothly (" + juce::String (beforeBDb, 1)
           + " dBFS before -> " + juce::String (afterBDb, 1) + " dBFS after, max step " + juce::String (step, 4) + ")");

    // Direction 2: Wait for A to quiet down, hit a 60 ms note on B, let Large hall ring 400 ms, then press A button!
    renderRmsDb (96000, false, step);
    renderRmsDb (2880, true, step);
    const double beforeADb = renderRmsDb (19200, false, step);
    p.hearSide (0);   // exact A button action (setEditSide(0, true) -> ab_morph = 0%)
    pump (20);
    const double afterADb = renderRmsDb (14400, false, step);   // next 300 ms after pressing A
    check (beforeADb > -45.0 && afterADb > beforeADb - 18.0 && step < 0.25f,
           "pressing A while B's Large hall rings spills over smoothly (" + juce::String (beforeADb, 1)
           + " dBFS before -> " + juce::String (afterADb, 1) + " dBFS after, max step " + juce::String (step, 4) + ")");
}

//==============================================================================
// Phase 5d: Local IPC control, splitmix-ctl CLI, and splitmix-ctl mcp stdio server.
static void testLocalControlCliAndMcp()
{
    std::cout << "\nPhase 5d: local IPC control (splitmix-ctl CLI + MCP)\n";

    const juce::File ctlBin (SPLIT_MIX_TEST_CTL);
    check (ctlBin.existsAsFile(), "splitmix-ctl binary exists at " + ctlBin.getFullPathName());
    if (! ctlBin.existsAsFile())
        return;

    // Use a short temp dir so POSIX sun_path stays well under 104 bytes.
    const auto tag = juce::String::toHexString (juce::Random::getSystemRandom().nextInt());
   #if JUCE_WINDOWS
    const auto ipcDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("smx-" + tag);
   #else
    const juce::File ipcDir ("/tmp/smx-" + tag);
   #endif
    ipcDir.createDirectory();

    const auto setEnv = [] (const char* k, const char* v)
    {
       #if JUCE_WINDOWS
        _putenv_s (k, v != nullptr ? v : "");
       #else
        if (v != nullptr) setenv (k, v, 1);
        else              unsetenv (k);
       #endif
    };

    const auto prevDir = juce::SystemStats::getEnvironmentVariable ("SPLIT_MIX_IPC_DIR", {});
    const auto prevOn  = juce::SystemStats::getEnvironmentVariable ("SPLIT_MIX_LOCAL_CONTROL", {});
    setEnv ("SPLIT_MIX_IPC_DIR", ipcDir.getFullPathName().toRawUTF8());
    setEnv ("SPLIT_MIX_LOCAL_CONTROL", "1");

    const auto restoreEnv = juce::ScopeGuard ([&]
    {
        setEnv ("SPLIT_MIX_IPC_DIR", prevDir.isNotEmpty() ? prevDir.toRawUTF8() : nullptr);
        setEnv ("SPLIT_MIX_LOCAL_CONTROL", prevOn.isNotEmpty() ? prevOn.toRawUTF8() : nullptr);
        ipcDir.deleteRecursively();
    });

    // Helper: run splitmix-ctl on a worker thread while pumping JUCE's message loop so
    // LocalControl's callAsync dispatch executes immediately.
    const auto runCtl = [&ctlBin] (const juce::StringArray& extraArgs, int& outExit) -> juce::String
    {
        juce::StringArray cmd;
        cmd.add (ctlBin.getFullPathName());
        cmd.addArray (extraArgs);

        std::atomic<bool> finished { false };
        juce::String output;
        int exitCode = -1;

        std::thread worker ([&]
        {
            juce::ChildProcess child;
            if (child.start (cmd, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
            {
                output = child.readAllProcessOutput();
                child.waitForProcessToFinish (8000);
                exitCode = (int) child.getExitCode();
            }
            finished.store (true, std::memory_order_release);
        });

        const auto deadline = juce::Time::getMillisecondCounter() + 10000;
        while (! finished.load (std::memory_order_acquire) && juce::Time::getMillisecondCounter() < deadline)
            pump (10);

        worker.join();
        outExit = exitCode;
        return output;
    };

    juce::String endpointPath;
    {
        SplitMixProcessor p;
        prepare (p);
        juce::AudioProcessor::TrackProperties tp;
        tp.name = "Prophet-6 Lead";
        p.updateTrackProperties (tp);

        // Push one live block so meters snapshot has non-silent peaks.
        juce::AudioBuffer<float> buf (8, 256);
        buf.clear();
        for (int i = 0; i < 256; ++i)
        {
            const float s = 0.5f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * (float) i / 48000.0f);
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        juce::MidiBuffer midi;
        p.processBlock (buf, midi);

        check (p.getLocalControl() != nullptr && p.getLocalControl()->isRunning(),
               "LocalControl starts IPC server when SPLIT_MIX_LOCAL_CONTROL=1");
        endpointPath = p.getLocalControl()->getEndpoint();

        // Plant a stale socket/pipe file to verify list prunes dead endpoints.
       #if JUCE_WINDOWS
        const auto staleFile = ipcDir.getChildFile ("999999-99.pipe");
        staleFile.replaceWithText ("\\\\.\\pipe\\splitmix-dead-999999-99");
       #else
        const auto staleFile = ipcDir.getChildFile ("999999-99.sock");
        staleFile.create();
       #endif

        // 1. list --json
        int code = -1;
        const auto listOut = runCtl ({ "list", "--json" }, code);
        const auto listJson = juce::JSON::parse (listOut);
        check (code == 0 && (int) listJson.getProperty ("count", 0) == 1,
               "splitmix-ctl list discovers live instance (exit " + juce::String (code) + ")");
        const auto* instArr = listJson.getProperty ("instances", {}).getArray();
        check (instArr != nullptr && instArr->size() == 1
                   && (*instArr)[0].getProperty ("track", {}).toString() == "Prophet-6 Lead",
               "list reports DAW track name ('Prophet-6 Lead')");
        check (! staleFile.existsAsFile(), "list prunes stale socket/pipe files from dead hosts");

        // 2. set + state
        const auto setOut = runCtl ({ "set", "room_model", "Stairwell", "clean_level", "75", "room_send_clean", "60" }, code);
        const auto setJson = juce::JSON::parse (setOut);
        check (code == 0 && (bool) setJson.getProperty ("ok", false),
               "splitmix-ctl set updates choice name and continuous params atomically");

        const auto stateOut = runCtl ({ "state" }, code);
        const auto stateJson = juce::JSON::parse (stateOut);
        bool sawStairwell = false, sawClean75 = false, sawSend60 = false;
        if (const auto* paramsArr = stateJson.getProperty ("params", {}).getArray())
        {
            for (const auto& pv : *paramsArr)
            {
                const auto pid = pv.getProperty ("id", {}).toString();
                if (pid == "room_model" && pv.getProperty ("text", {}).toString() == "Stairwell") sawStairwell = true;
                if (pid == "clean_level" && std::abs ((double) pv.getProperty ("value", 0.0) - 75.0) < 0.5) sawClean75 = true;
                if (pid == "room_send_clean" && std::abs ((double) pv.getProperty ("value", 0.0) - 60.0) < 0.5) sawSend60 = true;
            }
        }
        check (sawStairwell && sawClean75 && sawSend60,
               "splitmix-ctl state reads back updated Stairwell, clean_level 75, room_send_clean 60");

        // 3. meters (non-destructive: must not zero UI takePeaks)
        const auto metersOut = runCtl ({ "meters" }, code);
        const auto metersJson = juce::JSON::parse (metersOut);
        const double inPeakDb = (double) metersJson.getProperty ("input", {}).getProperty ("peakDb", -120.0);
        const auto uiPeaks = p.takePeaks (false);
        check (code == 0 && inPeakDb > -15.0 && uiPeaks[0] > 0.2f,
               "splitmix-ctl meters reads live peaks (" + juce::String (inPeakDb, 1) + " dBFS) without stealing UI peaks");

        // 4. side B + undo
        const auto sideOut = runCtl ({ "side", "B" }, code);
        const auto sideJson = juce::JSON::parse (sideOut);
        check (code == 0 && sideJson.getProperty ("heardSide", {}).toString() == "B" && p.getHeardSide() == 1,
               "splitmix-ctl side B switches processor to Side B");

        runCtl ({ "side", "A" }, code);
        const auto undoOut = runCtl ({ "undo" }, code);
        const auto undoJson = juce::JSON::parse (undoOut);
        check (code == 0 && (bool) undoJson.getProperty ("performed", false),
               "splitmix-ctl undo reverts the last change on Side A");

        // 5. hosted plugin load + hosted-params + hosted-set
        p.getPluginList().startScan (false);
        waitFor ([&] { return ! p.getPluginList().isScanning(); }, 15000);
        const auto loadOut = runCtl ({ "slot-plugin", "amp", "Split Mix Test Delay" }, code);
        const auto loadJson = juce::JSON::parse (loadOut);
        waitFor ([&] { return p.getHostedSlot (splitmix::amp).isPlaying(); }, 10000);
        check (code == 0 && (bool) loadJson.getProperty ("ok", false) && p.getHostedSlot (splitmix::amp).isPlaying(),
               "splitmix-ctl slot-plugin loads hosted VST3 into Amp slot");

        const auto hpOut = runCtl ({ "hosted-params", "amp" }, code);
        const auto hpJson = juce::JSON::parse (hpOut);
        const auto* hpArr = hpJson.getProperty ("params", {}).getArray();
        check (code == 0 && hpArr != nullptr && ! hpArr->isEmpty(),
               "splitmix-ctl hosted-params inspects hosted plugin parameters");

        const auto hsOut = runCtl ({ "hosted-set", "amp", "0", "0.25" }, code);
        const auto hsJson = juce::JSON::parse (hsOut);
        check (code == 0 && (bool) hsJson.getProperty ("ok", false),
               "splitmix-ctl hosted-set modifies hosted plugin parameter");

        // Invalid model on slot-builtin must fail WITHOUT unloading the hosted Amp plugin.
        const auto badBuiltInOut = runCtl ({ "slot-builtin", "amp", "NoSuchAmp" }, code);
        const auto badBuiltInJson = juce::JSON::parse (badBuiltInOut);
        check (code != 0 && ! (bool) badBuiltInJson.getProperty ("ok", true) && p.getHostedSlot (splitmix::amp).isPlaying(),
               "invalid slot-builtin model fails without unloading hosted plugin");

        // Invalid side on hosted-params must return an error.
        const auto badSideOut = runCtl ({ "hosted-params", "amp", "--side", "C" }, code);
        const auto badSideJson = juce::JSON::parse (badSideOut);
        check (code != 0 && ! (bool) badSideJson.getProperty ("ok", true),
               "invalid --side on hosted-params returns an error");

        // 6. presets list + load
        const auto preOut = runCtl ({ "presets" }, code);
        const auto preJson = juce::JSON::parse (preOut);
        check (code == 0 && preJson.getProperty ("presets", {}).getArray() != nullptr
                   && ! preJson.getProperty ("presets", {}).getArray()->isEmpty(),
               "splitmix-ctl presets lists factory presets");
        const auto loadPreOut = runCtl ({ "preset-load", "Clean with a little air" }, code);
        const auto loadPreJson = juce::JSON::parse (loadPreOut);
        check (code == 0 && loadPreJson.getProperty ("preset", {}).toString() == "Clean with a little air",
               "splitmix-ctl preset-load loads factory preset by name");

        // 7. Full MCP stdio JSON-RPC 2.0 session via `splitmix-ctl mcp`.
       #if ! JUCE_WINDOWS
        {
            const auto mcpInputFile = ipcDir.getChildFile ("mcp-in.ndjson");
            const juce::String mcpRequests =
                "not-valid-json\n"
                "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2024-11-05\"}}\n"
                "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n"
                "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}\n"
                "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"splitmix_list\",\"arguments\":{}}}\n"
                "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"splitmix_set_params\",\"arguments\":{\"params\":{\"amp_level\":88}}}}\n";
            mcpInputFile.replaceWithText (mcpRequests);

            std::atomic<bool> mcpDone { false };
            juce::String mcpOut;
            int mcpCode = -1;
            std::thread mcpThread ([&]
            {
                juce::ChildProcess child;
                const juce::String shellCmd = "'" + ctlBin.getFullPathName().replace ("'", "'\\''") + "' mcp < '"
                                            + mcpInputFile.getFullPathName().replace ("'", "'\\''") + "'";
                if (child.start (juce::StringArray { "/bin/sh", "-c", shellCmd }))
                {
                    mcpOut = child.readAllProcessOutput();
                    child.waitForProcessToFinish (8000);
                    mcpCode = (int) child.getExitCode();
                }
                mcpDone.store (true, std::memory_order_release);
            });

            const auto deadline = juce::Time::getMillisecondCounter() + 10000;
            while (! mcpDone.load (std::memory_order_acquire) && juce::Time::getMillisecondCounter() < deadline)
                pump (10);
            mcpThread.join();

            auto lines = juce::StringArray::fromLines (mcpOut.trim());
            lines.removeEmptyStrings();
            bool parseErrOk = false, initOk = false, toolsOk = false, listToolOk = false, setToolOk = false;
            if (lines.size() == 5)
            {
                const auto r0 = juce::JSON::parse (lines[0]);
                const auto r1 = juce::JSON::parse (lines[1]);
                const auto r2 = juce::JSON::parse (lines[2]);
                const auto r3 = juce::JSON::parse (lines[3]);
                const auto r4 = juce::JSON::parse (lines[4]);
                parseErrOk = (int) r0.getProperty ("error", {}).getProperty ("code", 0) == -32700;
                initOk = r1.getProperty ("result", {}).getProperty ("serverInfo", {}).getProperty ("name", {}).toString() == "splitmix-ctl";
                const auto* tArr = r2.getProperty ("result", {}).getProperty ("tools", {}).getArray();
                toolsOk = tArr != nullptr && tArr->size() >= 14;
                listToolOk = ! (bool) r3.getProperty ("result", {}).getProperty ("isError", true);
                setToolOk  = ! (bool) r4.getProperty ("result", {}).getProperty ("isError", true);
            }
            const auto ampVal = p.getState().getParameter (id::ampLevel)->convertFrom0to1 (
                p.getState().getParameter (id::ampLevel)->getValue());
            check (mcpCode == 0 && parseErrOk && initOk && toolsOk && listToolOk && setToolOk && std::abs (ampVal - 88.0f) < 0.5f,
                   "splitmix-ctl mcp handles parse error (-32700), initialize, tools/list, and tools/call over stdio (lines="
                   + juce::String (lines.size()) + ", amp_level=" + juce::String (ampVal, 1) + ")");
        }
       #endif
    }

    // After SplitMixProcessor is destroyed, its socket/pipe discovery file must be gone.
   #if ! JUCE_WINDOWS
    check (! juce::File (endpointPath).exists(), "destructor unlinks local IPC socket cleanly");
   #endif
}

int main (int argc, char* argv[])
{
    std::cout << std::unitbuf;   // each line shows at once, so a crash shows where it was
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc == 3 && juce::String (argv[1]) == "--ir-folder")
        return checkImpulseFolder (juce::File (juce::String (argv[2])));

    const auto testTemp = juce::File::getSpecialLocation (juce::File::tempDirectory)
                              .getChildFile ("split-mix-host-phase5-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
    const auto presetDir = testTemp.getChildFile ("presets");
    const auto midiFile = testTemp.getChildFile ("midi.xml");
    splitmix::Presets::useOptionsForTests ({ presetDir, true });
    splitmix::MidiMap::useFileForTests (midiFile);

    testScan();
    PluginList::useOptionsForTests (testOptions());
    testLoadAndTiming();
    testSaveAndLinks();
    testMissingAndPedal();
    testFiles();
    testSides();
    testLevelMatchIsTold();
    testUndoRedo();
    testPresets (presetDir);
    testMidiLearn (midiFile);
    testPluginFolders();
    testReviewHostFixes();
    testAbMorphHost (presetDir, midiFile);
    testPhase5cRoomThrows (midiFile);
    testAbReverbSpillover();
    testLocalControlCliAndMcp();

    pump (200);
    splitmix::Presets::clearTestOptions();
    splitmix::MidiMap::clearTestFile();
    testTemp.deleteRecursively();
    std::cout << "\n" << (checks - failures) << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
