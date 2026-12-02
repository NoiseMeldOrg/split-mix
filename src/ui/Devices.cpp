#include "Devices.h"

namespace splitmix::ui
{
namespace
{
using Setup = juce::AudioDeviceManager::AudioDeviceSetup;

juce::String channelsText (const juce::BigInteger& active, bool input)
{
    const auto count = active.countNumberOfSetBits();
    if (count == 0)
        return "None";

    const auto first = active.findNextSetBit (0);
    const juce::String word (input ? "Input" : "Output");
    if (count == 1)
        return word + " " + juce::String (first + 1);
    if (count == 2 && active[first + 1])
        return word + "s " + juce::String (first + 1) + " and " + juce::String (first + 2);
    return juce::String (count) + (input ? " inputs" : " outputs");
}

void apply (juce::AudioDeviceManager& dm, const Setup& setup)
{
    dm.setAudioDeviceSetup (setup, true);
    fixEmptyBuffer (dm);
}

// One mono channel, or a pair, of the current device.
void addChannelChoices (juce::PopupMenu& menu, juce::AudioDeviceManager& dm, bool input)
{
    auto* device = dm.getCurrentAudioDevice();
    if (device == nullptr)
    {
        menu.addItem ("No sound device", false, false, [] {});
        return;
    }

    const auto names = input ? device->getInputChannelNames() : device->getOutputChannelNames();
    const auto active = input ? device->getActiveInputChannels() : device->getActiveOutputChannels();
    const auto choose = [&dm, input] (juce::BigInteger bits)
    {
        auto setup = dm.getAudioDeviceSetup();
        (input ? setup.useDefaultInputChannels : setup.useDefaultOutputChannels) = false;
        (input ? setup.inputChannels : setup.outputChannels) = bits;
        apply (dm, setup);
    };

    for (int i = 0; i + 1 < names.size(); i += 2)
    {
        juce::BigInteger bits;
        bits.setRange (i, 2, true);
        menu.addItem (channelsText (bits, input), true, active == bits, [choose, bits] { choose (bits); });
    }

    if (input || names.size() == 1)
    {
        if (names.size() > 1)
            menu.addSeparator();
        for (int i = 0; i < names.size(); ++i)
        {
            juce::BigInteger bits;
            bits.setBit (i);
            menu.addItem (channelsText (bits, input), true, active == bits, [choose, bits] { choose (bits); });
        }
    }

    if (names.isEmpty())
        menu.addItem (input ? "This device has no inputs" : "This device has no outputs", false, false, [] {});
}

juce::String bufferText (int samples, double rate)
{
    auto text = juce::String (samples) + " samples";
    if (rate > 0.0)
        text << ", " << juce::String ((double) samples * 1000.0 / rate, 1) << " ms";
    return text;
}

juce::String rateText (double rate)
{
    const auto khz = rate / 1000.0;
    return (std::abs (khz - std::round (khz)) < 0.001 ? juce::String (juce::roundToInt (khz)) : juce::String (khz, 1)) + " kHz";
}
} // namespace

void fixEmptyBuffer (juce::AudioDeviceManager& dm)
{
    auto* device = dm.getCurrentAudioDevice();
    if (device == nullptr || device->getCurrentBufferSizeSamples() > 0)
        return;

    auto setup = dm.getAudioDeviceSetup();
    setup.bufferSize = 256;
    dm.setAudioDeviceSetup (setup, true);
}

std::vector<DeviceRow> deviceRows (juce::AudioDeviceManager& dm)
{
    std::vector<DeviceRow> rows;
    auto* device = dm.getCurrentAudioDevice();
    const auto setup = dm.getAudioDeviceSetup();

    rows.push_back ({ "Sound comes in from",
                      device != nullptr ? channelsText (device->getActiveInputChannels(), true) : juce::String ("None"),
                      [&dm] (juce::PopupMenu& m) { addChannelChoices (m, dm, true); } });

    rows.push_back ({ "Sound goes out to",
                      device != nullptr ? channelsText (device->getActiveOutputChannels(), false) : juce::String ("None"),
                      [&dm] (juce::PopupMenu& m) { addChannelChoices (m, dm, false); } });

    // The device. On the Mac the input and the output can be two devices.
    {
        auto value = setup.outputDeviceName.isNotEmpty() ? setup.outputDeviceName : juce::String ("None");
        if (setup.inputDeviceName.isNotEmpty() && setup.inputDeviceName != setup.outputDeviceName)
            value = setup.inputDeviceName + ", " + value;

        rows.push_back ({ "Sound device", value, [&dm] (juce::PopupMenu& m)
        {
            auto* type = dm.getCurrentDeviceTypeObject();
            const auto current = dm.getAudioDeviceSetup();
            if (type != nullptr)
            {
                const bool separate = type->hasSeparateInputsAndOutputs();
                const auto pick = [&dm] (const juce::String& name, bool asInput, bool asOutput)
                {
                    auto s = dm.getAudioDeviceSetup();
                    if (asInput)  { s.inputDeviceName = name;  s.useDefaultInputChannels = true; }
                    if (asOutput) { s.outputDeviceName = name; s.useDefaultOutputChannels = true; }
                    apply (dm, s);
                };

                if (separate)
                    m.addSectionHeader ("Sound goes out to");
                for (const auto& name : type->getDeviceNames (false))
                    m.addItem (name, true, name == current.outputDeviceName, [pick, name, separate] { pick (name, ! separate, true); });

                if (separate)
                {
                    m.addSectionHeader ("Sound comes in from");
                    for (const auto& name : type->getDeviceNames (true))
                        m.addItem (name, true, name == current.inputDeviceName, [pick, name] { pick (name, true, false); });
                }
            }

            // Windows and Linux have more than one kind of sound driver.
            if (dm.getAvailableDeviceTypes().size() > 1)
            {
                m.addSectionHeader ("Driver");
                for (auto* t : dm.getAvailableDeviceTypes())
                {
                    const auto name = t->getTypeName();
                    m.addItem (name, true, name == dm.getCurrentAudioDeviceType(), [&dm, name]
                    {
                        dm.setCurrentAudioDeviceType (name, true);
                        fixEmptyBuffer (dm);
                    });
                }
            }
        } });
    }

    rows.push_back ({ "Quality (sample rate)",
                      device != nullptr ? rateText (device->getCurrentSampleRate()) : juce::String ("None"),
                      [&dm] (juce::PopupMenu& m)
                      {
                          if (auto* d = dm.getCurrentAudioDevice())
                              for (const auto rate : d->getAvailableSampleRates())
                                  m.addItem (rateText (rate), true, juce::approximatelyEqual (rate, d->getCurrentSampleRate()), [&dm, rate]
                                  {
                                      auto s = dm.getAudioDeviceSetup();
                                      s.sampleRate = rate;
                                      apply (dm, s);
                                  });
                      } });

    rows.push_back ({ "Response time (buffer)",
                      device != nullptr ? bufferText (device->getCurrentBufferSizeSamples(), device->getCurrentSampleRate()) : juce::String ("None"),
                      [&dm] (juce::PopupMenu& m)
                      {
                          if (auto* d = dm.getCurrentAudioDevice())
                              for (const auto size : d->getAvailableBufferSizes())
                                  if (size > 0)
                                      m.addItem (bufferText (size, d->getCurrentSampleRate()), true, size == d->getCurrentBufferSizeSamples(), [&dm, size]
                                      {
                                          auto s = dm.getAudioDeviceSetup();
                                          s.bufferSize = size;
                                          apply (dm, s);
                                      });
                      } });

    // MIDI controllers: each one can be on or off.
    {
        const auto inputs = juce::MidiInput::getAvailableDevices();
        int on = 0;
        juce::String onlyName;
        for (const auto& d : inputs)
            if (dm.isMidiInputDeviceEnabled (d.identifier))
            {
                ++on;
                onlyName = d.name;
            }

        const auto value = inputs.isEmpty()      ? juce::String ("No controller found")
                         : on == 0               ? juce::String ("None")
                         : on == inputs.size()   ? juce::String ("All controllers")
                         : on == 1               ? onlyName
                                                 : juce::String (on) + " controllers";

        rows.push_back ({ "MIDI comes in from", value, [&dm] (juce::PopupMenu& m)
        {
            const auto all = juce::MidiInput::getAvailableDevices();
            if (all.isEmpty())
                m.addItem ("No controller found", false, false, [] {});
            for (const auto& d : all)
            {
                const bool enabled = dm.isMidiInputDeviceEnabled (d.identifier);
                m.addItem (d.name, true, enabled, [&dm, id = d.identifier, enabled] { dm.setMidiInputDeviceEnabled (id, ! enabled); });
            }
        } });
    }

    return rows;
}
} // namespace splitmix::ui
