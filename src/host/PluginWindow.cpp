#include "PluginWindow.h"

namespace splitmix::host
{
PluginWindow::PluginWindow (const juce::String& title, juce::AudioProcessor& plugin, std::function<void()> onCloseButton)
    : juce::DocumentWindow (title, juce::Colours::black, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
      onClose (std::move (onCloseButton))
{
    juce::AudioProcessorEditor* editor = plugin.hasEditor() ? plugin.createEditorAndMakeActive() : nullptr;
    if (editor == nullptr)
        editor = new juce::GenericAudioProcessorEditor (plugin);

    setUsingNativeTitleBar (true);
    setContentOwned (editor, true);
    setResizable (editor->isResizable(), false);
    setAlwaysOnTop (true);   // above the DAW, as the DAW's own plugin windows are
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
    toFront (true);
}

PluginWindow::~PluginWindow()
{
    clearContentComponent();   // the editor goes first, while its plugin is still there
}

void PluginWindow::closeButtonPressed()
{
    if (onClose)
        onClose();
}
} // namespace splitmix::host
