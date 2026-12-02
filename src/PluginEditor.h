#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class SplitMixProcessor;

// The plain phase 1 window: the logos, the name and the version.
// The real screen from `design/mockup/` comes in phase 3.
class SplitMixEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SplitMixEditor (SplitMixProcessor&);
    ~SplitMixEditor() override = default;

    void paint (juce::Graphics&) override;

    // Draws the Split Mix horn (the `IC.logo` drawing in `design/mockup/kit.js`) into a square.
    static void drawHorn (juce::Graphics&, juce::Rectangle<float> square);

private:
    juce::Image noiseMeldLogo;
    juce::Typeface::Ptr unboundedLight, outfitRegular;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SplitMixEditor)
};
