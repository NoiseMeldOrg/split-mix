#include "Parameters.h"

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

juce::ParameterID pid (const String& id) { return { id, firstVersion }; }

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

String lowCutText (float hz, int)
{
    if (hz <= lowCutOffHz + 0.01f)
        return "Off";
    const auto shown = hz < 100.0f ? roundToInt (hz) : roundToInt (hz / 5.0f) * 5;
    return String (shown) + " Hz";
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

// Low cut runs from 20 to 500 Hz on a log scale, like the mockup (20 x 25^v). 20 Hz shows as Off.
juce::NormalisableRange<float> lowCutRange()
{
    return { lowCutOffHz, 500.0f,
             [] (float, float, float v) { return lowCutOffHz * std::pow (25.0f, v); },
             [] (float, float, float hz) { return std::log (hz / lowCutOffHz) / std::log (25.0f); },
             [] (float, float, float hz) { return juce::jlimit (lowCutOffHz, 500.0f, hz); } };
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

String knobId (bool amp, int number) { return String (amp ? "amp" : "room") + "_knob_" + String (number); }

juce::StringArray cabChoices()       { return { "Off", "1x12", "2x12", "4x12", "Your cab file" }; }
juce::StringArray ampModelChoices()  { return { "Tweed combo", "Black panel clean", "British crunch", "Chime top boost", "High gain stack", "Bass tube head" }; }
juce::StringArray roomModelChoices() { return { "Small studio", "Wood room", "Tiled room", "Garage", "Large hall", "Stairwell" }; }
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

    layout.add (std::make_unique<Float> (pid (id::ampLowCut), "Amp low cut", lowCutRange(), lowCutOffHz,
                                         FloatAttr().withLabel ("Hz").withStringFromValueFunction (lowCutText)
                                                    .withValueFromStringFunction ([] (const String& t)
                                                    {
                                                        return t.trim().startsWithIgnoreCase ("Off") ? lowCutOffHz
                                                                                                     : juce::jlimit (lowCutOffHz, 500.0f, firstNumber (t));
                                                    })));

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
                            id::ampLowCut, id::ampDrive, id::ampTone, id::ampCab, id::ampFlip, id::ampStereo, id::ampModel,
                            id::roomSize, id::roomDistance, id::roomTone, id::roomFlip, id::roomModel, id::roomHears };

    for (int n = 1; n <= knobsPerSlot; ++n)
        ids.add (knobId (true, n));

    for (int n = 1; n <= knobsPerSlot; ++n)
        ids.add (knobId (false, n));

    return ids;
}
} // namespace splitmix::params
