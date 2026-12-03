// "Split Mix Test Delay": a tiny effect for the host tests (tests/HostTests.cpp). Never shipped,
// never installed. It delays its input by 64 samples (256 with "Long") and scales it by Gain
// (0 to 2, 1 in the middle), and tells its host about the delay, so the tests can check that
// Split Mix keeps every layer in time and saves the plugin's settings.

#include <juce_audio_processors/juce_audio_processors.h>

namespace
{
class TestDelay final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    TestDelay()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "TestDelay",
                 { std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "gain", 1 }, "Gain", 0.0f, 1.0f, 0.5f),
                   std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "long", 1 }, "Long", false) })
    {
        state.addParameterListener ("long", this);
        setLatencySamples (64);
    }

    ~TestDelay() override { state.removeParameterListener ("long", this); }

    void prepareToPlay (double, int) override
    {
        ring.setSize (2, 1024);
        ring.clear();
        write = 0;
        setLatencySamples (delay());
    }

    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == l.getMainOutputChannelSet() && ! l.getMainInputChannelSet().isDisabled()
            && l.getMainInputChannelSet().size() <= 2;
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        const auto gain = 2.0f * state.getRawParameterValue ("gain")->load();
        const auto d = delay();
        const auto channels = juce::jmin (2, buffer.getNumChannels());
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            for (int ch = 0; ch < channels; ++ch)
            {
                ring.setSample (ch, write, buffer.getSample (ch, i));
                buffer.setSample (ch, i, gain * ring.getSample (ch, (write - d + 1024) % 1024));
            }
            write = (write + 1) % 1024;
        }
    }

    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    const juce::String getName() const override { return "Split Mix Test Delay"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& data) override
    {
        if (auto xml = state.copyState().createXml())
            copyXmlToBinary (*xml, data);
    }

    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            state.replaceState (juce::ValueTree::fromXml (*xml));
    }

private:
    int delay() const { return state.getRawParameterValue ("long")->load() >= 0.5f ? 256 : 64; }

    void parameterChanged (const juce::String&, float) override
    {
        setLatencySamples (delay());
    }

    juce::AudioProcessorValueTreeState state;
    juce::AudioBuffer<float> ring;
    int write = 0;
};
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TestDelay();
}
