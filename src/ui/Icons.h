#pragma once

#include "Theme.h"

// The icons of the screen. Each one is the same drawing as `IC` in `design/mockup/kit.js`,
// on the same 100 by 100 grid, and each redraws from its value (0 to 1) over the whole range.
// To change an icon, change the mockup first.

namespace splitmix::ui::icons
{
using Box = juce::Rectangle<float>;

void clean   (juce::Graphics&, Box, float v, juce::Colour);
void amp     (juce::Graphics&, Box, float v, juce::Colour);
void room    (juce::Graphics&, Box, float v, juce::Colour);
void input   (juce::Graphics&, Box, float v, juce::Colour);
void drive   (juce::Graphics&, Box, float v, juce::Colour);
void output  (juce::Graphics&, Box, float v, juce::Colour);
void tilt    (juce::Graphics&, Box, float v, juce::Colour);
void cab     (juce::Graphics&, Box, int choice, juce::Colour);   // 0 off, 1 to 3 speakers, 4 your file
void filter  (juce::Graphics&, Box, float knob, juce::Colour);   // the Filter knob, -100 to +100
void decay   (juce::Graphics&, Box, float v, juce::Colour);
void distance (juce::Graphics&, Box, float v, juce::Colour);
void stretch (juce::Graphics&, Box, float v, juce::Colour);

// The Split Mix logo (2026-12-04): a loudspeaker dish with a notch for its throat, and three sound
// waves, all in one color: the Noise Meld orange, or gray while Split Mix is bypassed. The waves are
// the three layers, Clean, Amp and Room from the dish outward. `strength` (0 to 1) is how strongly
// each wave shows, so the waves can pulse with the layers.
void logo (juce::Graphics&, Box, juce::Colour, std::array<float, 3> strength = { 1.0f, 1.0f, 1.0f });

// The small line icons of the header and the buttons, on a 24 by 24 grid.
enum class Line { left, right, down, into, undo, redo, power, gear };
void line (juce::Graphics&, Box, Line, juce::Colour);
} // namespace splitmix::ui::icons
