#include "PluginEditor.h"
#include "PluginProcessor.h"

#include "ui/Devices.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

SplitMixEditor::SplitMixEditor (SplitMixProcessor& p)
    : AudioProcessorEditor (p), splitMix (p), screen (p.getState(), *this)
{
    // Take keyboard focus only when the user tabs in, so the DAW keeps its space bar.
    setWantsKeyboardFocus (false);
    setOpaque (true);

    addAndMakeVisible (screen);
    settings->addChangeListener (this);
    applyScale();

    // The standalone app must never start with a buffer of 0 samples (it then makes no sound).
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SplitMixEditor> (this)]
    {
        if (safe != nullptr)
            if (auto* devices = safe->audioDevices())
                splitmix::ui::fixEmptyBuffer (*devices);
    });
}

SplitMixEditor::~SplitMixEditor()
{
    fileChooser.reset();
    keyMonitor.stop();
    settings->removeChangeListener (this);
    // The user's plugin windows close with Split Mix's own (phase 4).
    splitMix.closePluginWindows();
}

void SplitMixEditor::parentHierarchyChanged()
{
    // Windows touch. The VST3 and LV2 wrappers read usesWindowsMultiTouch(). The standalone
    // window and the CLAP wrapper do not, so ask their windows here. Other systems ignore it.
    if (auto* window = dynamic_cast<juce::TopLevelWindow*> (getTopLevelComponent()))
        window->setUsingWindowsMultiTouch (true);
    else if (auto* peer = getPeer())
        peer->setWindowsCanUseMultiTouch (true);

    // The window is on a screen now. Check that the saved size fits on it.
    applyScale();
}

//==============================================================================
std::vector<float> SplitMixEditor::windowScalesThatFit() const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = getPeer() != nullptr ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();

    std::vector<float> fit;
    for (const auto s : windowScales)
    {
        // Leave room for the window's title bar and the DAW's own strip above the plugin.
        const bool fits = display == nullptr
                          || ((float) splitmix::ui::Screen::width * s <= (float) display->userBounds.getWidth()
                              && (float) splitmix::ui::Screen::height * s + 60.0f <= (float) display->userBounds.getHeight());
        if (fits || fit.empty())
            fit.push_back (s);
    }
    return fit;
}

void SplitMixEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    applyScale();
    splitMix.refreshLocalControl();
}

void SplitMixEditor::applyScale()
{
    // The saved size, or the biggest size on offer that is not bigger.
    const auto wanted = settings->getWindowScale();
    auto best = windowScales[0];
    for (const auto s : windowScalesThatFit())
        if (s <= wanted + 0.001f)
            best = s;

    scale = best;
    screen.setTransform (juce::AffineTransform::scale (scale));
    screen.setTopLeftPosition (0, 0);
    setSize (juce::roundToInt ((float) splitmix::ui::Screen::width * scale),
             juce::roundToInt ((float) splitmix::ui::Screen::height * scale));
}

void SplitMixEditor::setWindowScale (float s)
{
    settings->setWindowScale (s);
    applyScale();
}

//==============================================================================
std::array<float, 2> SplitMixEditor::takePeaks (bool output) { return splitMix.takePeaks (output); }
splitmix::ui::LayerPeaks SplitMixEditor::takeLayerPeaks() { return splitMix.takeLayerPeaks(); }
juce::uint32 SplitMixEditor::readScope (const std::array<float*, 4>& dest, int count) { return splitMix.readScope (dest, count); }
double SplitMixEditor::sampleRate() const { return splitMix.getScopeRate(); }

int SplitMixEditor::numChannels (bool output) const
{
    return output ? splitMix.getMainBusNumOutputChannels() : splitMix.getMainBusNumInputChannels();
}

float SplitMixEditor::levelMatchDb() const { return splitMix.getLevelMatchDb(); }

double SplitMixEditor::latencyMs() const
{
    const auto rate = splitMix.getSampleRate();
    return rate > 0.0 ? 1000.0 * (double) splitMix.getLatencySamples() / rate : 0.0;
}

bool SplitMixEditor::extraOutputOn (int layer) const { return splitMix.isExtraOutputOn (layer); }
void SplitMixEditor::setExtraOutputOn (int layer, bool on) { splitMix.setExtraOutputOn (layer, on); }

juce::AudioDeviceManager* SplitMixEditor::audioDevices()
{
   #if JucePlugin_Build_Standalone
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        return &holder->deviceManager;
   #endif
    return nullptr;
}

//==============================================================================
// The slots (phase 4).
splitmix::host::Slots& SplitMixEditor::slots()
{
    return splitMix;
}

splitmix::Session& SplitMixEditor::session()
{
    return splitMix;
}

void SplitMixEditor::chooseFile (const juce::String& title, const juce::String& patterns, std::function<void (const juce::File&)> chosen)
{
    // The system's file chooser, from the folder used last time (or the home folder).
    static juce::File lastFolder = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    fileChooser = std::make_unique<juce::FileChooser> (title, lastFolder, patterns);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [chosen] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();
                                  if (! file.existsAsFile())
                                      return;
                                  lastFolder = file.getParentDirectory();
                                  chosen (file);
                              });
}

void SplitMixEditor::chooseFolder (const juce::String& title, std::function<void (const juce::File&)> chosen)
{
    static juce::File lastFolder = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    fileChooser = std::make_unique<juce::FileChooser> (title, lastFolder);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [chosen] (const juce::FileChooser& chooser)
                              {
                                  const auto folder = chooser.getResult();
                                  if (! folder.isDirectory())
                                      return;
                                  lastFolder = folder;
                                  chosen (folder);
                              });
}

void SplitMixEditor::openWebPage (const juce::String& url)
{
    juce::URL (url).launchInDefaultBrowser();
}

void SplitMixEditor::keysForTyping (juce::Component* target)
{
    if (target != nullptr)
        keyMonitor.start (*this, *target);
    else
        keyMonitor.stop();
}
