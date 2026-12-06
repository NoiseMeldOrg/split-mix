#pragma once

#include <juce_core/juce_core.h>

// What each thing does, in one or two plain sentences. Help mode shows these.
// The texts are `H` in `design/mockup/kit.js`. To change one, change the mockup first.

namespace splitmix::ui
{
juce::String helpText (const juce::String& key);
juce::String helpIntro();
juce::String firstStartHint();   // shown one time, at the first start on a computer
} // namespace splitmix::ui
