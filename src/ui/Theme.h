#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The colors and fonts of the screen. The source is the top of `design/mockup/kit.css`
// and the table in `design/README.md`. To change a color, change the mockup first.

namespace splitmix::ui
{
// Clean, Amp, Room: the same numbers as splitmix::Layer in the engine.
enum LayerIndex { cleanLayer = 0, ampLayer = 1, roomLayer = 2 };

struct Palette
{
    bool dark = false;

    juce::Colour bg, tile, sheet, veil;
    juce::Colour ink, muted, dim;
    juce::Colour hi, lo;      // the light and the dark side of a raised shape
    juce::Colour ihi, ilo;    // the same, for a shape pressed into the surface
    juce::Colour line, tick, offline;
    juce::Colour red, lamp;
    juce::Colour amp, room, roomLine, clean, solo;

    // A mix bar's fill: top of the fill, bottom of the fill, muted, and the line on top.
    struct Bar { juce::Colour top, bottom, muted, line; };
    std::array<Bar, 3> bar;

    // The color of a layer's icon, switch and check mark.
    juce::Colour layer (int k) const { return k == ampLayer ? amp : k == roomLayer ? roomLine : clean; }
};

const Palette& lightPalette();
const Palette& darkPalette();

// Outfit for text, Unbounded for the name. Sizes are in points of the 960 by 628 layout.
class Fonts
{
public:
    Fonts();

    juce::Font text (float points, int weight = 400) const;   // weight: 300, 400, 500 or 600
    juce::Font name (float points) const;                     // Unbounded Light

private:
    juce::Typeface::Ptr light, regular, medium, semiBold, unbounded;
};
} // namespace splitmix::ui
