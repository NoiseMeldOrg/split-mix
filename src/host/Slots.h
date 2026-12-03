#pragma once

#include "engine/EngineParams.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace splitmix::host
{
class PluginList;

// What the screen asks about the Amp and Room slots, and what it can do to them (phase 4).
// SplitMixProcessor implements it. Message thread only. `layer` is Layer::amp or Layer::room.
class Slots
{
public:
    virtual ~Slots() = default;

    enum class Status { playing, loading, empty, missing, failed };

    struct Info
    {
        Source source = Source::builtIn;   // built in, the user's plugin, a file, or nothing
        Status status = Status::playing;
        juce::String name;                  // the plugin's or the file's name; empty for built in
        juce::String maker;                 // the plugin's maker
        juce::String problem;               // why it is missing or did not load
        double latencyMs = 0.0;             // the delay the user's plugin adds
        static constexpr double maxLinedUpMs = 1000.0;   // Engine::maxSlotDelaySeconds: more is not lined up
        bool windowOpen = false;
        bool loadingFile = false;           // a file is being read for this slot
    };
    virtual Info getSlotInfo (int layer) const = 0;
    // The user's plugin in a slot (or the one a project named, when it is missing).
    virtual juce::PluginDescription getPluginDescription (int layer) const = 0;

    virtual PluginList& getPluginList() = 0;

    virtual void useBuiltIn (int layer) = 0;     // the built-in sounds (the DAW's choice picks which)
    virtual void loadPlugin (int layer, const juce::PluginDescription&) = 0;
    virtual void loadFile (int layer, const juce::File&) = 0;   // an amp capture or a room recording
    virtual void removeFromSlot (int layer) = 0;
    virtual void openPluginWindow (int layer) = 0;

    virtual void loadCabFile (const juce::File&) = 0;
    virtual juce::String getCabFileName() const = 0;   // empty when none

    struct KnobInfo
    {
        bool linked = false;
        bool linking = false;   // waiting for a control to move in the plugin's window
        juce::String control;   // the linked control's name
    };
    virtual KnobInfo getKnobInfo (int layer, int knob) const = 0;
    virtual void startLinking (int layer, int knob) = 0;
    virtual void cancelLinking (int layer) = 0;
    virtual void clearLink (int layer, int knob) = 0;

    // A message for the user (a file refused, a plugin that did not load), taken once.
    virtual juce::String takeSlotMessage() = 0;
    // Goes up on every change to a slot, so the screen knows to redraw.
    virtual int getSlotChangeCount() const = 0;
};
} // namespace splitmix::host
