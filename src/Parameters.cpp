#include "Parameters.h"
#include "engine/FilterMap.h"

#include <cmath>

namespace splitmix::params
{
namespace
{
using juce::String;
using Float  = juce::AudioParameterFloat;
using Bool   = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using FloatAttr  = juce::AudioParameterFloatAttributes;
using BoolAttr   = juce::AudioParameterBoolAttributes;
using ChoiceAttr = juce::AudioParameterChoiceAttributes;

juce::ParameterID pid (const String& id, int version = firstVersion) { return { id, version }; }

int roundToInt (float x) { return juce::roundToInt (x); }

// Value text. It follows the mockup (`design/mockup/kit.js`), with a plain minus sign for DAWs.

String percentText (float v, int) { return String (roundToInt (v)) + "%"; }

String decibelText (float db, int)
{
    if (std::abs (db) < 0.05f)
        return "0.0 dB";
    return (db > 0.0f ? "+" : "") + String (db, 1) + " dB";
}

String panText (float v, int)
{
    const auto n = roundToInt (std::abs (v));
    if (n == 0)
        return "Center";
    return (v < 0.0f ? "Left " : "Right ") + String (n);
}

String widthText (float v, int)
{
    const auto n = roundToInt (v);
    return n == 0 ? String ("Mono") : String (n) + "%";
}

String toneText (float v, int)
{
    const auto n = roundToInt (v);
    if (n == 0)
        return "Flat";
    return n > 0 ? "Bright " + String (n) : "Dark " + String (-n);
}

String distanceText (float ms, int)
{
    const auto wholeMs = roundToInt (ms);
    const auto metres = (float) wholeMs * 0.343f;
    const auto m = metres < 10.0f ? String (metres, 1) : String (roundToInt (metres));
    return m + " m, " + String (wholeMs) + " ms";
}

// The Filter: "Off" in the middle, then "Low cut 110 Hz" above it or "High cut 1.8 kHz" below it.
String filterText (float v, int)
{
    const auto side = filter::side (v);
    if (side == 0)
        return "Off";
    return (side > 0 ? "Low cut " : "High cut ") + filterHzText (v);
}

// Text typed into a DAW, back to a value. Words such as "Off" or "Left 30" work too.

float firstNumber (const String& text) { return text.retainCharacters ("0123456789.-+").getFloatValue(); }

float signedFromWords (const String& text, const char* negativeWord, const char* zeroWord)
{
    const auto t = text.trim();
    if (t.startsWithIgnoreCase (zeroWord))
        return 0.0f;
    const auto n = std::abs (firstNumber (t));
    if (t.startsWithIgnoreCase (negativeWord) || t.startsWithChar ('-'))
        return -n;
    return n;
}

// Typed text back to the Filter. "Off" or "flat" is the middle. "Low cut 120 Hz" and "High cut 5 kHz"
// work, and so does a bare frequency: up to 500 Hz is a low cut, 1 kHz and up is a high cut.
// A bare number with no unit is the knob itself, -100 to +100.
float filterFromText (const String& raw)
{
    const auto t = raw.trim().toLowerCase();
    if (t.startsWith ("off") || t.startsWith ("flat"))
        return 0.0f;

    const auto number = std::abs (firstNumber (t));
    const bool hasHz = t.contains ("hz");
    const auto hz = t.contains ("khz") || (t.endsWithChar ('k')) ? number * 1000.0f : number;

    if (t.contains ("low"))
        return filter::fromLowCutHz (hasHz || number > filter::range ? hz : number);
    if (t.contains ("high"))
        return filter::fromHighCutHz (hasHz || number > filter::range ? hz : number * 1000.0f);
    if (hasHz || t.endsWithChar ('k') || number > filter::range)
        return hz <= 750.0f ? filter::fromLowCutHz (hz) : filter::fromHighCutHz (hz);
    return juce::jlimit (-filter::range, filter::range, firstNumber (t));
}

std::unique_ptr<Float> filterKnob (const char* id, const char* name, int version)
{
    return std::make_unique<Float> (pid (id, version), name, juce::NormalisableRange<float> (-filter::range, filter::range, 0.1f), 0.0f,
                                    FloatAttr().withStringFromValueFunction (filterText)
                                               .withValueFromStringFunction (filterFromText));
}

std::unique_ptr<Float> level (const char* id, const char* name, float def)
{
    return std::make_unique<Float> (pid (id), name, juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                    FloatAttr().withLabel ("%").withStringFromValueFunction (percentText));
}

std::unique_ptr<Bool> toggle (const char* id, const char* name, bool def)
{
    return std::make_unique<Bool> (pid (id), name, def);
}

std::unique_ptr<Float> pan (const char* id, const char* name)
{
    return std::make_unique<Float> (pid (id), name, juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                                    FloatAttr().withStringFromValueFunction (panText)
                                               .withValueFromStringFunction ([] (const String& t) { return signedFromWords (t, "L", "C"); }));
}

std::unique_ptr<Float> width (const char* id, const char* name)
{
    return std::make_unique<Float> (pid (id), name, juce::NormalisableRange<float> (0.0f, 150.0f, 1.0f), 100.0f,
                                    FloatAttr().withLabel ("%").withStringFromValueFunction (widthText)
                                               .withValueFromStringFunction ([] (const String& t) { return t.trim().startsWithIgnoreCase ("M") ? 0.0f : firstNumber (t); }));
}

std::unique_ptr<Float> decibels (const char* id, const char* name, float lo, float hi)
{
    return std::make_unique<Float> (pid (id), name, juce::NormalisableRange<float> (lo, hi, 0.1f), 0.0f,
                                    FloatAttr().withLabel ("dB").withStringFromValueFunction (decibelText)
                                               .withValueFromStringFunction ([] (const String& t) { return firstNumber (t); }));
}

std::unique_ptr<Float> tone (const char* id, const char* name)
{
    return std::make_unique<Float> (pid (id), name, juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                                    FloatAttr().withStringFromValueFunction (toneText)
                                               .withValueFromStringFunction ([] (const String& t) { return signedFromWords (t, "D", "F"); }));
}

std::unique_ptr<Float> knob (bool amp, int number)
{
    const auto name = String (amp ? "Amp" : "Room") + " knob " + String (number);
    return std::make_unique<Float> (pid (knobId (amp, number)), name, juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                    FloatAttr().withLabel ("%").withStringFromValueFunction (percentText));
}
} // namespace

// The corner frequency alone, as the tile shows it: "110 Hz", "1.8 kHz", "12 kHz".
String filterHzText (float v)
{
    if (filter::side (v) > 0)
    {
        const auto hz = filter::lowCutHz (v);
        return String (hz < 100.0f ? roundToInt (hz) : roundToInt (hz / 5.0f) * 5) + " Hz";
    }
    const auto hz = filter::highCutHz (v);
    return hz >= 9950.0f ? String (roundToInt (hz / 1000.0f)) + " kHz" : String (hz / 1000.0f, 1) + " kHz";
}

String knobId (bool amp, int number) { return String (amp ? "amp" : "room") + "_knob_" + String (number); }

namespace
{
juce::StringArray padChoices (juce::StringArray items)
{
    while (items.size() < choiceCapacity)
        items.add ("Reserved " + juce::String (items.size() + 1));
    return items;
}
} // namespace

juce::StringArray cabChoices()       { return padChoices ({ "Off", "1x12", "2x12", "4x12", "Your cab file" }); }
juce::StringArray ampModelChoices()  { return padChoices ({ "Tweed combo", "Black panel clean", "British crunch", "Chime top boost", "High gain stack", "Bass tube head" }); }
juce::StringArray roomModelChoices() { return padChoices ({ "Small studio", "Wood room", "Tiled room", "Garage", "Large hall", "Stairwell" }); }
juce::StringArray roomHearsChoices() { return { "Amp", "Amp and clean" }; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // The order below is fixed for good. Add new parameters at the end only.

    layout.add (level (id::cleanLevel, "Clean level", 70.0f),
                level (id::ampLevel,   "Amp level",   60.0f),
                level (id::roomLevel,  "Room level",  35.0f));

    layout.add (toggle (id::cleanMute, "Clean mute", false),
                toggle (id::ampMute,   "Amp mute",   false),
                toggle (id::roomMute,  "Room mute",  false),
                toggle (id::cleanSolo, "Clean solo", false),
                toggle (id::ampSolo,   "Amp solo",   false),
                toggle (id::roomSolo,  "Room solo",  false));

    layout.add (pan (id::cleanPan, "Clean pan"),
                pan (id::ampPan,   "Amp pan"),
                pan (id::roomPan,  "Room pan"),
                width (id::cleanWidth, "Clean width"),
                width (id::ampWidth,   "Amp width"),
                width (id::roomWidth,  "Room width"));

    layout.add (decibels (id::input,  "Input",  -24.0f, 24.0f),
                decibels (id::output, "Output", -24.0f, 12.0f));

    layout.add (toggle (id::levelMatch, "Level match", true));

    layout.add (std::make_unique<Bool> (pid (id::bypass), "Bypass", false));

    layout.add (toggle (id::ampOn,  "Amp on",  true),
                toggle (id::roomOn, "Room on", true));

    // Was "Amp low cut" until phase 3b: the one exception to the rules in Parameters.h.
    layout.add (filterKnob (id::ampFilter, "Amp filter", firstVersion));

    layout.add (decibels (id::ampDrive, "Amp drive", -24.0f, 24.0f),
                tone (id::ampTone, "Amp tone"));

    layout.add (std::make_unique<Choice> (pid (id::ampCab), "Amp cab", cabChoices(), 2));

    layout.add (toggle (id::ampFlip, "Amp flip", false));

    layout.add (std::make_unique<Bool> (pid (id::ampStereo), "Amp stereo", false,
                                        BoolAttr().withStringFromValueFunction ([] (bool on, int) { return on ? String ("Stereo") : String ("Mono"); })
                                                  .withValueFromStringFunction ([] (const String& t) { return t.trim().startsWithIgnoreCase ("S"); })));

    layout.add (std::make_unique<Choice> (pid (id::ampModel), "Built-in amp", ampModelChoices(), 0));

    layout.add (std::make_unique<Float> (pid (id::roomSize), "Room size", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                         FloatAttr().withLabel ("%").withStringFromValueFunction (percentText)));

    layout.add (std::make_unique<Float> (pid (id::roomDistance), "Room distance", juce::NormalisableRange<float> (0.0f, 60.0f, 0.1f), 9.0f,
                                         FloatAttr().withLabel ("ms").withStringFromValueFunction (distanceText)
                                                    .withValueFromStringFunction ([] (const String& t)
                                                    {
                                                        // "9 ms" or "3.1 m, 9 ms": the number before "ms" wins.
                                                        const auto msPart = t.containsChar (',') ? t.fromLastOccurrenceOf (",", false, false) : t;
                                                        return juce::jlimit (0.0f, 60.0f, firstNumber (msPart));
                                                    })));

    layout.add (tone (id::roomTone, "Room tone"),
                toggle (id::roomFlip, "Room flip", false));

    layout.add (std::make_unique<Choice> (pid (id::roomModel), "Built-in room", roomModelChoices(), 0),
                std::make_unique<Choice> (pid (id::roomHears), "Room hears", roomHearsChoices(), 0));

    for (int n = 1; n <= knobsPerSlot; ++n)
        layout.add (knob (true, n));

    for (int n = 1; n <= knobsPerSlot; ++n)
        layout.add (knob (false, n));

    // Phase 3b. New parameters go here, at the end, with a higher version hint.
    layout.add (filterKnob (id::roomFilter, "Room filter", phase3bVersion));

    // Phase 5. Room stretch: 50% to 200% on a log2 scale so 100% is the exact centre.
    const juce::NormalisableRange<float> stretchRange (
        50.0f, 200.0f,
        [] (float lo, float hi, float norm) { return juce::jlimit (lo, hi, 50.0f * std::pow (4.0f, juce::jlimit (0.0f, 1.0f, norm))); },
        [] (float lo, float hi, float val)  { return juce::jlimit (0.0f, 1.0f, 0.5f * std::log2 (juce::jlimit (lo, hi, val) / 50.0f)); },
        [] (float lo, float hi, float val)  { return juce::jlimit (lo, hi, std::round (val * 10.0f) * 0.1f); });
    layout.add (std::make_unique<Float> (pid (id::roomStretch, phase5Version), "Room stretch", stretchRange, 100.0f,
                                         FloatAttr().withLabel ("%").withStringFromValueFunction (percentText)
                                                    .withValueFromStringFunction ([] (const String& t) { return juce::jlimit (50.0f, 200.0f, firstNumber (t)); })));

    // Phase 5b. A/B morph: 0% is A, 100% is B.
    layout.add (std::make_unique<Float> (pid (id::abMorph, phase5bVersion), "A/B morph",
                                         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                         FloatAttr().withLabel ("%").withStringFromValueFunction (percentText)
                                                    .withValueFromStringFunction ([] (const String& t)
                                                    {
                                                        const auto s = t.trim();
                                                        if (s.equalsIgnoreCase ("A")) return 0.0f;
                                                        if (s.equalsIgnoreCase ("B")) return 100.0f;
                                                        return juce::jlimit (0.0f, 100.0f, firstNumber (s));
                                                    })));

    // Phase 5c. Independent pre-fader room throw faders: Clean (0% default) and Amp (100% default).
    layout.add (std::make_unique<Float> (pid (id::roomSendClean, phase5cVersion), "Room send clean",
                                         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                         FloatAttr().withLabel ("%").withStringFromValueFunction (percentText)
                                                    .withValueFromStringFunction ([] (const String& t) { return juce::jlimit (0.0f, 100.0f, firstNumber (t)); })),
                std::make_unique<Float> (pid (id::roomSendAmp, phase5cVersion), "Room send amp",
                                         juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                         FloatAttr().withLabel ("%").withStringFromValueFunction (percentText)
                                                    .withValueFromStringFunction ([] (const String& t) { return juce::jlimit (0.0f, 100.0f, firstNumber (t)); })));

    return layout;
}

juce::StringArray allIdsInOrder()
{
    juce::StringArray ids { id::cleanLevel, id::ampLevel, id::roomLevel,
                            id::cleanMute, id::ampMute, id::roomMute,
                            id::cleanSolo, id::ampSolo, id::roomSolo,
                            id::cleanPan, id::ampPan, id::roomPan,
                            id::cleanWidth, id::ampWidth, id::roomWidth,
                            id::input, id::output, id::levelMatch, id::bypass,
                            id::ampOn, id::roomOn,
                            id::ampFilter, id::ampDrive, id::ampTone, id::ampCab, id::ampFlip, id::ampStereo, id::ampModel,
                            id::roomSize, id::roomDistance, id::roomTone, id::roomFlip, id::roomModel, id::roomHears };

    for (int n = 1; n <= knobsPerSlot; ++n)
        ids.add (knobId (true, n));

    for (int n = 1; n <= knobsPerSlot; ++n)
        ids.add (knobId (false, n));

    ids.add (id::roomFilter);
    ids.add (id::roomStretch);
    ids.add (id::abMorph);
    ids.add (id::roomSendClean);
    ids.add (id::roomSendAmp);
    return ids;
}
} // namespace splitmix::params
