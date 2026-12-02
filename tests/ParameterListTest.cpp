// Guards the DAW parameter list.
//
// Saved automation in every DAW depends on each parameter's id, name, order and range.
// This test prints the list and compares it with `tests/parameters.golden.txt`.
// If it fails, a change broke users' projects. Undo the change; do not update the golden file.
// The one allowed change: new parameters added at the end of the list.
//
// It also checks the order Logic sees for the AU (`tests/au-order.golden.txt`).
//
// Usage: SplitMixParameterTest <parameter golden file> <AU order golden file> [--write]

#include "../src/Parameters.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <iostream>
#include <vector>

namespace
{
class ListOnlyProcessor final : public juce::AudioProcessor
{
public:
    ListOnlyProcessor() : state (*this, nullptr, "SplitMix", splitmix::params::createLayout()) {}

    const juce::String getName() const override { return "test"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState state;
};

juce::String describe (juce::AudioProcessor& p)
{
    juce::StringArray lines;
    const auto& params = p.getParameters();

    for (int i = 0; i < params.size(); ++i)
    {
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (params[i]);
        if (param == nullptr)
        {
            lines.add (juce::String (i) + " | not a ranged parameter");
            continue;
        }

        const auto& range = param->getNormalisableRange();
        const auto def = param->getDefaultValue();

        juce::String line;
        line << i
             << " | " << param->getParameterID()
             << " | v" << param->getVersionHint()
             << " | " << param->getName (100)
             << " | label '" << param->getLabel() << "'"
             << " | range " << juce::String (range.start, 3) << " to " << juce::String (range.end, 3)
             << " | steps " << param->getNumSteps()
             << " | default " << juce::String (range.convertFrom0to1 (def), 3) << " (" << param->getText (def, 100) << ")";

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
            line << " | choices " << choice->choices.joinIntoString (", ");

        // Text at a few points, so a change to a range's shape shows up too.
        line << " | at 0, 0.25, 0.5, 1: "
             << param->getText (0.0f, 100) << "; "
             << param->getText (0.25f, 100) << "; "
             << param->getText (0.5f, 100) << "; "
             << param->getText (1.0f, 100);

        lines.add (line);
    }

    return lines.joinIntoString ("\n") + "\n";
}

// The order Logic and GarageBand see. They find an AU parameter by its place in this list,
// not by its id. JUCE's AU wrapper sorts by the hashed id (top bit cleared, as
// JUCE_USE_STUDIO_ONE_COMPATIBLE_PARAMETERS does by default), then by version hint, keeping ties
// in place. See juce_audio_plugin_client_AU_1.mm, GetParameterList.
// A new parameter keeps this list safe only with a version hint higher than every earlier one.
juce::String describeAuOrder (juce::AudioProcessor& p)
{
    struct Entry { juce::String id; juce::uint32 hash; int hint; };
    std::vector<Entry> entries;

    for (auto* param : p.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (param))
            entries.push_back ({ withId->paramID,
                                 static_cast<juce::uint32> (withId->paramID.hashCode()) & 0x7fffffffu,
                                 param->getVersionHint() });

    std::sort (entries.begin(), entries.end(), [] (const auto& a, const auto& b) { return a.hash < b.hash; });
    std::stable_sort (entries.begin(), entries.end(), [] (const auto& a, const auto& b) { return a.hint < b.hint; });

    juce::StringArray lines;
    for (size_t i = 0; i < entries.size(); ++i)
        lines.add (juce::String ((int) i) + " | " + entries[i].id + " | v" + juce::String (entries[i].hint));

    return lines.joinIntoString ("\n") + "\n";
}

// Every line in the golden file must still be there, the same, in the same place.
// New lines at the end are allowed. Returns true when the check passes.
bool matchesGolden (const juce::File& golden, const juce::String& actual, const char* what)
{
    if (! golden.existsAsFile())
    {
        std::cerr << "FAIL: no golden file at " << golden.getFullPathName() << "\n";
        return false;
    }

    juce::StringArray want, got;
    want.addLines (golden.loadFileAsString().replace ("\r\n", "\n").trimEnd());
    got.addLines (actual.trimEnd());

    bool same = got.size() >= want.size();
    if (! same)
        std::cerr << "FAIL: " << what << " lost entries. Saved projects depend on it.\n";

    for (int i = 0; i < want.size(); ++i)
    {
        if (want[i] != got[i])
        {
            if (same)
                std::cerr << "FAIL: " << what << " changed. Saved projects depend on it.\n\n";
            same = false;
            std::cerr << "expected: " << want[i] << "\n     got: " << got[i] << "\n";
        }
    }

    if (same && got.size() > want.size())
        std::cout << what << ": new entries at the end (allowed). Add them to the golden file with --write.\n";

    if (same)
        std::cout << "OK: " << what << ", the first " << want.size() << " lines unchanged.\n";

    return same;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juce;

    if (argc < 3)
    {
        std::cerr << "Usage: SplitMixParameterTest <parameter golden file> <AU order golden file> [--write]\n";
        return 2;
    }

    ListOnlyProcessor processor;

    // The ids in the list must match the fixed order in Parameters.cpp.
    juce::StringArray ids;
    for (auto* p : processor.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            ids.add (withId->paramID);

    if (ids != splitmix::params::allIdsInOrder())
    {
        std::cerr << "FAIL: the parameter order does not match allIdsInOrder().\n";
        return 1;
    }

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto parameterGolden = cwd.getChildFile (argv[1]);
    const auto auGolden = cwd.getChildFile (argv[2]);
    const auto parameters = describe (processor);
    const auto auOrder = describeAuOrder (processor);

    if (argc > 3 && juce::String (argv[3]) == "--write")
    {
        parameterGolden.replaceWithText (parameters, false, false, "\n");
        auGolden.replaceWithText (auOrder, false, false, "\n");
        std::cout << "Wrote both golden files (" << ids.size() << " parameters)\n";
        return 0;
    }

    const auto parametersOk = matchesGolden (parameterGolden, parameters, "The parameter list");
    const auto auOk = matchesGolden (auGolden, auOrder, "The AU parameter order");
    return parametersOk && auOk ? 0 : 1;
}

