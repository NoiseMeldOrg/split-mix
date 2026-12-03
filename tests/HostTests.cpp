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

int main (int argc, char* argv[])
{
    std::cout << std::unitbuf;   // each line shows at once, so a crash shows where it was
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc == 3 && juce::String (argv[1]) == "--ir-folder")
        return checkImpulseFolder (juce::File (juce::String (argv[2])));

    testScan();
    PluginList::useOptionsForTests (testOptions());
    testLoadAndTiming();
    testSaveAndLinks();
    testMissingAndPedal();
    testFiles();
    testSides();

    pump (200);
    std::cout << "\n" << (checks - failures) << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
