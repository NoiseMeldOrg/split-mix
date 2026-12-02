#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "engine/Engine.h"

#include <array>

// Split Mix: one sound, played clean, through an amp and through a room.
// The sound itself is in engine/; this class connects it to the DAW.
class SplitMixProcessor final : public juce::AudioProcessor
{
public:
    SplitMixProcessor();
    ~SplitMixProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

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
    double getTailLengthSeconds() const override { return 3.0; }   // the longest room rings about 3 s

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
    // 2 (phase 3b): "Amp low cut" became "Amp filter". An older project's low cut is dropped,
    // and its Amp filter starts in the middle (flat).
    static constexpr int stateVersion = 2;

    float getLevelMatchDb() const noexcept { return engine.getLevelMatchDb(); }

    // For the meters on the screen: the loudest sample of each channel since the last call.
    std::array<float, 2> takePeaks (bool output) noexcept { return engine.takePeaks (output); }
    // For the bright part of the mix bars, and the display across the top (phase 3b).
    std::array<float, 3> takeLayerPeaks() noexcept { return engine.takeLayerPeaks(); }
    juce::uint32 readScope (const std::array<float*, 4>& dest, int count) const noexcept { return engine.readScope (dest, count); }
    double getScopeRate() const noexcept { return engine.getSampleRate(); }

    // The extra outputs: one switch per layer, in the settings sheet. Off by default, and
    // saved with the project. A switch that is on sends its layer to its own output, when the
    // DAW shows that output. These are not DAW parameters.
    bool isExtraOutputOn (int layer) const noexcept { return extraOutputOn[(size_t) layer].load (std::memory_order_relaxed); }
    void setExtraOutputOn (int layer, bool shouldBeOn);

private:
    static BusesProperties makeBuses();

    // The parameters' values, read once per block on the audio thread.
    splitmix::EngineParams readParams() const noexcept;

    juce::AudioProcessorValueTreeState state;
    juce::AudioParameterBool* bypass = nullptr;      // for the DAW, through getBypassParameter

    struct RawParameters
    {
        std::array<std::atomic<float>*, 3> level {}, mute {}, solo {}, pan {}, width {};
        std::atomic<float>* input = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* levelMatch = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* ampOn = nullptr;
        std::atomic<float>* roomOn = nullptr;
        std::atomic<float>* ampFilter = nullptr;
        std::atomic<float>* roomFilter = nullptr;
        std::atomic<float>* drive = nullptr;
        std::atomic<float>* ampTone = nullptr;
        std::atomic<float>* cab = nullptr;
        std::atomic<float>* ampFlip = nullptr;
        std::atomic<float>* ampStereo = nullptr;
        std::atomic<float>* ampModel = nullptr;
        std::atomic<float>* roomSize = nullptr;
        std::atomic<float>* roomDistance = nullptr;
        std::atomic<float>* roomTone = nullptr;
        std::atomic<float>* roomFlip = nullptr;
        std::atomic<float>* roomModel = nullptr;
        std::atomic<float>* roomHears = nullptr;
    } raws;

    std::array<std::atomic<bool>, splitmix::numLayers> extraOutputOn { false, false, false };
    // Each switch fades its output in and out over about 30 ms, so it never clicks.
    std::array<juce::SmoothedValue<float>, splitmix::numLayers> extraOutputGain;

    splitmix::Engine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SplitMixProcessor)
};
