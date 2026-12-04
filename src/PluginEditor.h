#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "ui/KeyMonitor.h"
#include "ui/LocalSettings.h"
#include "ui/Screen.h"

class SplitMixProcessor;

// The plugin's window. It holds the screen (src/ui/Screen.h), which is laid out once on a
// 960 by 736 grid, and scales it from 75% to 200%. The size is a setting on this computer.
class SplitMixEditor final : public juce::AudioProcessorEditor,
                             private splitmix::ui::Host,
                             private juce::ChangeListener
{
public:
    explicit SplitMixEditor (SplitMixProcessor&);
    ~SplitMixEditor() override;

    void parentHierarchyChanged() override;

    // Windows: ask for real touch input. Without it JUCE 9 leaves touch off, and Windows turns a
    // long touch into a right click, which would open a sheet from a mix bar's track.
    bool usesWindowsMultiTouch() const override { return true; }

    // The window sizes on offer. Only the ones that fit on the screen are shown.
    static constexpr float windowScales[] { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };

private:
    // What the screen needs from the plugin and from this computer.
    std::array<float, 2> takePeaks (bool output) override;
    splitmix::ui::LayerPeaks takeLayerPeaks() override;
    juce::uint32 readScope (const std::array<float*, 4>& dest, int count) override;
    double sampleRate() const override;
    int numChannels (bool output) const override;
    float levelMatchDb() const override;
    double latencyMs() const override;
    bool extraOutputOn (int layer) const override;
    void setExtraOutputOn (int layer, bool) override;
    splitmix::ui::LocalSettings& localSettings() override { return *settings; }
    std::vector<float> windowScalesThatFit() const override;
    float windowScale() const override { return scale; }
    void setWindowScale (float) override;
    juce::AudioDeviceManager* audioDevices() override;
    splitmix::host::Slots& slots() override;
    splitmix::Session& session() override;
    void chooseFile (const juce::String& title, const juce::String& patterns, std::function<void (const juce::File&)> chosen) override;
    void chooseFolder (const juce::String& title, std::function<void (const juce::File&)> chosen) override;
    void openWebPage (const juce::String& url) override;
    void keysForTyping (juce::Component* target) override;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { applyScale(); }
    void applyScale();

    SplitMixProcessor& splitMix;
    // One settings file for every Split Mix window in this program.
    juce::SharedResourcePointer<splitmix::ui::LocalSettings> settings;
    float scale = 1.0f;
    std::unique_ptr<juce::FileChooser> fileChooser;
    splitmix::ui::KeyMonitor keyMonitor;
    splitmix::ui::Screen screen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SplitMixEditor)
};
