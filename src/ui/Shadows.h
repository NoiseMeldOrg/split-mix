#pragma once

#include "Theme.h"

#include <unordered_map>

// The soft shadows of the design. A blurred shadow is slow to draw, and JUCE has no inner
// shadow of its own. So each shadow is drawn once into an image, for its size, its colors and
// the screen's pixel scale, and that image is reused. Fills, icons and text are drawn on top
// as plain shapes, so they stay sharp at every window size.

namespace splitmix::ui
{
// One CSS box-shadow: offset, blur radius (as in CSS) and color.
struct Shadow
{
    float dx = 0.0f, dy = 0.0f, blur = 0.0f;
    juce::Colour colour;
};

class ShadowCache
{
public:
    // Shadows that fall outside a rounded box. The first one is on top, as in CSS.
    // Draw the box's own fill after this call.
    void drawOuter (juce::Graphics&, juce::Rectangle<float> box, float radius, std::initializer_list<Shadow>);

    // Shadows that fall inside a rounded box (CSS "inset"). Draw the box's fill before this call.
    void drawInner (juce::Graphics&, juce::Rectangle<float> box, float radius, std::initializer_list<Shadow>);

    void clear() { images.clear(); }
    int getNumImages() const noexcept { return (int) images.size(); }
    // The memory the saved images take, in bytes.
    juce::int64 getBytes() const noexcept
    {
        juce::int64 bytes = 0;
        for (const auto& item : images)
            bytes += (juce::int64) item.second.image.getWidth() * item.second.image.getHeight() * 4;
        return bytes;
    }

    // Off only for the cost measurement: every shadow is then blurred again on every paint.
    bool reuse = true;

private:
    struct Entry
    {
        juce::Image image;
        float pad = 0.0f;                  // how far the image reaches outside the box, in points
        juce::Point<float> size;           // the image's size in points
    };

    void draw (juce::Graphics&, juce::Rectangle<float> box, float radius, std::initializer_list<Shadow>, bool inner);
    static Entry render (float width, float height, float radius, std::initializer_list<Shadow>, bool inner, float scale);
    // How far the shadows reach outside the box, in points. Inner shadows stay inside.
    static float reach (std::initializer_list<Shadow>, bool inner);

    std::unordered_map<juce::String, Entry> images;
};

// The box styles of the design, by the names used in `design/mockup/kit.css`. Each one draws
// by the palette's style: soft shadows (Soft), or flat plates with hard edges and lips (Screen).
namespace box
{
    // `.tile`: a big raised tile. Pressed, it sinks into the surface.
    void tile (juce::Graphics&, ShadowCache&, const Palette&, juce::Rectangle<float>, float radius, bool pressed);

    // `.raised`: a raised button. Pressed, it sinks.
    void raised (juce::Graphics&, ShadowCache&, const Palette&, juce::Rectangle<float>, float radius, bool pressed);

    // The small raised chip of a chosen segment (`.seg button.on`, `.ab button.on`).
    void chip (juce::Graphics&, ShadowCache&, const Palette&, juce::Rectangle<float>, float radius);

    // A shape pressed into the surface. `depth` is the offset and `blur` the softness.
    void inset (juce::Graphics&, ShadowCache&, const Palette&, juce::Rectangle<float>, float radius, float depth = 2.0f, float blur = 5.0f);

    // An on and off switch: a groove with a round knob.
    void toggle (juce::Graphics&, ShadowCache&, const Palette&, juce::Rectangle<float>, bool on, juce::Colour knobWhenOn);

    // A panel: pressed into the surface (Soft), or a flat raised plate with hard edges (Screen).
    void panel (juce::Graphics&, ShadowCache&, const Palette&, juce::Rectangle<float>, float radius);

    // A near-black screen set into the body: the display, and the Mix panel in the Screen style.
    void darkScreen (juce::Graphics&, ShadowCache&, const Palette& outer, juce::Colour fill, juce::Colour edge, juce::Rectangle<float>, float radius);

    // A soft glow of one color around a shape (a lit knob, the bright part of a bar, a clip light).
    void glow (juce::Graphics&, ShadowCache&, juce::Rectangle<float>, float radius, float blur, juce::Colour);
}
} // namespace splitmix::ui
