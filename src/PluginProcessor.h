#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Split Mix, phase 1: the sound passes through unchanged.
// The three layers come in phase 2.
class SplitMixProcessor final : public juce::AudioProcessor
{
public:
    SplitMixProcessor();
    ~SplitMixProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    // Bypass is a Split Mix parameter (getBypassParameter), so every DAW calls processBlock
    // and leaves the bypass to it. processBlockBypassed is never called; do not override it.
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }   // for MIDI learn in phase 5
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // One program. Presets are Split Mix's own, in phase 5.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass; }

    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }

    // The saved state carries this number, so a later version can read an older project.
    static constexpr int stateVersion = 1;

private:
    void passThrough (juce::AudioBuffer<float>&);

    juce::AudioProcessorValueTreeState state;
    juce::AudioParameterBool* bypass = nullptr;      // for the DAW, through getBypassParameter
    std::atomic<float>* bypassValue = nullptr;       // for the audio thread

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SplitMixProcessor)
};
