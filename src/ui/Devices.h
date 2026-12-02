#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

// The standalone app's sound and MIDI devices, as the rows of the settings sheet show them.
// In a DAW these rows do not exist: the DAW sets the devices.

namespace splitmix::ui
{
struct DeviceRow
{
    juce::String label;                               // "Sound comes in from"
    juce::String value;                               // "Inputs 1 and 2"
    std::function<void (juce::PopupMenu&)> choices;   // fills the list that a tap on the value opens
};

std::vector<DeviceRow> deviceRows (juce::AudioDeviceManager&);

// The standalone app can start with a buffer of 0 samples, and then makes no sound
// (seen with JUCE 9.0.6 when the input and the output are two devices). This sets 256.
void fixEmptyBuffer (juce::AudioDeviceManager&);
} // namespace splitmix::ui
