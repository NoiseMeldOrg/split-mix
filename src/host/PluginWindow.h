#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace splitmix::host
{
// The window of a plugin loaded in a slot: its own editor (or JUCE's plain list of its controls
// when it has none), kept above the DAW. Closed with Split Mix's own window, and before the
// plugin itself goes away.
class PluginWindow final : public juce::DocumentWindow
{
public:
    PluginWindow (const juce::String& title, juce::AudioProcessor& plugin, std::function<void()> onCloseButton);
    ~PluginWindow() override;

    void closeButtonPressed() override;

private:
    std::function<void()> onClose;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginWindow)
};
} // namespace splitmix::host
