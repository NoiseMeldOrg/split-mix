#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"

namespace
{
const juce::Identifier stateTag { "SplitMix" };
const juce::Identifier stateVersionKey { "stateVersion" };
const juce::Identifier pluginVersionKey { "pluginVersion" };
} // namespace

SplitMixProcessor::SplitMixProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, stateTag, splitmix::params::createLayout())
{
    bypass = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (splitmix::params::id::bypass));
    bypassValue = state.getRawParameterValue (splitmix::params::id::bypass);
    jassert (bypass != nullptr && bypassValue != nullptr);
}

void SplitMixProcessor::prepareToPlay (double, int)
{
    // Nothing to prepare yet. Phase 2 sets up the amp, the room and the delay line here.
    setLatencySamples (0);
}

// Mono in with mono out, mono in with stereo out, and stereo in with stereo out.
bool SplitMixProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    const auto monoOrStereo = [] (const juce::AudioChannelSet& s)
    {
        return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo();
    };

    if (! monoOrStereo (in) || ! monoOrStereo (out))
        return false;

    // Stereo in with mono out would throw half the sound away.
    return ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

// Runs while sound plays: no memory, no locks, no files, no logging.
void SplitMixProcessor::passThrough (juce::AudioBuffer<float>& buffer)
{
    const auto numIn  = getTotalNumInputChannels();
    const auto numOut = getTotalNumOutputChannels();
    const auto numSamples = buffer.getNumSamples();

    if (numIn == 1 && numOut >= 2)
    {
        // A mono sound on a stereo output: the same sound on both sides.
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
        for (int ch = 2; ch < numOut; ++ch)
            buffer.clear (ch, 0, numSamples);
        return;
    }

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);
}

void SplitMixProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    const auto bypassed = bypassValue->load (std::memory_order_relaxed) >= 0.5f;

    if (bypassed)
    {
        // Phase 2: the dry sound, delayed by the plugin's own delay, with a short fade.
        passThrough (buffer);
        return;
    }

    // Phase 2: the three layers. For now the sound passes through unchanged.
    passThrough (buffer);
}

juce::AudioProcessorEditor* SplitMixProcessor::createEditor()
{
    return new SplitMixEditor (*this);
}

void SplitMixProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty (stateVersionKey, stateVersion, nullptr);
    tree.setProperty (pluginVersionKey, SPLIT_MIX_VERSION_STRING, nullptr);

    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void SplitMixProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (stateTag.toString()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);

    // A newer Split Mix may have saved this. Its known parameters still load; the rest is ignored.
    state.replaceState (tree);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SplitMixProcessor();
}
