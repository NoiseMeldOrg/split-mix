#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace splitmix
{
// A host that runs with a decimal comma can save "0,7" for 0.7, and JUCE would read it as 0.
// This rewrites every PARAM value in a saved state as a number, with a point or a comma
// accepted. Text that is not a plain number is removed, so that parameter loads its default.
// Message thread (or wherever the host restores state); allocates.
void cleanStateNumbers (juce::ValueTree& state);

// One value: true and the number when the text is a plain number, with "." or "," as the mark.
bool parseStateNumber (const juce::String& text, double& result);
} // namespace splitmix
