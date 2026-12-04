#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The colors and fonts of the screen. The source is the top of `design/mockup/kit.css`
// and the tables in `design/README.md`. To change a color, change the mockup first.
//
// A theme is a set of colors (light or dark) plus a surface style (phase 3b). The layout and
// the icons never change between them. Screen is the default style; Soft, the raised look of
// phase 3, is the second choice in Settings.

namespace splitmix::ui
{
// Clean, Amp, Room: the same numbers as splitmix::Layer in the engine.
enum LayerIndex { cleanLayer = 0, ampLayer = 1, roomLayer = 2 };

enum class Style { screen, soft };

struct Palette
{
    bool dark = false;
    Style style = Style::soft;
    bool screen() const noexcept { return style == Style::screen; }

    juce::Colour bg, tile, sheet, veil;
    juce::Colour ink, muted, dim;
    juce::Colour hi, lo;      // Soft: the light and the dark side of a raised shape
    juce::Colour ihi, ilo;    // Soft: the same, for a shape pressed into the surface
    juce::Colour panel, well, edge, edgeHi, lip;   // Screen: panel, groove, 1 pt edge, 1 pt light line, 2 pt lip
    juce::Colour line, tick, offline;
    juce::Colour red, lamp;
    juce::Colour amp, room, roomLine, clean, solo;
    juce::Colour muteFill;    // a muted, soloed-out or bypassed bar

    // The In and Out bars (2026-12-04): the meter's green under the fader's handle (brighter) and
    // over it, and the shade under Output's handle. (Input's shade is its bar's `set` color.)
    juce::Colour meterUnder, meterOver, outFill;

    // A mix bar (2026-12-04: drawn like the In and Out bars). under and over: its meter under the
    // handle (brighter) and over it. set: the shade under the handle, the level you set.
    struct Bar { juce::Colour under, over, set; };
    std::array<Bar, 3> bar;

    // Screen: a bar's key and track.
    juce::Colour barKey, barTrack;

    // The display across the top.
    struct Display
    {
        juce::Colour bg, grid, out, label, edge;   // edge: the screen's rim (Screen style)
        std::array<juce::Colour, 3> layer;
        bool glow = true;
    } display;

    // Screen: values sit in small dark windows, in their layer's color.
    bool valueWindows = false;
    juce::Colour windowBg, windowEdge, windowInk, windowDim, windowRed;
    std::array<juce::Colour, 3> windowLayer;

    // The color of a layer's icon, switch and check mark.
    juce::Colour layer (int k) const { return k == ampLayer ? amp : k == roomLayer ? roomLine : clean; }
};

const Palette& palette (Style, bool dark);
// The Screen style's Mix panel is a dark screen in both themes: charcoal in the light theme,
// near-black in the dark one. Its parts use these colors.
const Palette& mixScreenPalette (bool dark);

// Outfit for text, Unbounded for the name. Sizes are in points of the 960 by 736 layout.
class Fonts
{
public:
    Fonts();

    juce::Font text (float points, int weight = 400) const;   // weight: 300, 400, 500 or 600
    juce::Font name (float points) const;                     // Unbounded Light
    // The Screen style's panel names: Unbounded, in capitals, a little spaced.
    juce::Font title (float points) const;

private:
    juce::Typeface::Ptr light, regular, medium, semiBold, unbounded;
};
} // namespace splitmix::ui
