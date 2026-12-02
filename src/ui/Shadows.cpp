#include "Shadows.h"

#include <cmath>
#include <vector>

namespace splitmix::ui
{
namespace
{
// One pass of a box blur along the rows. Pixels outside the image count as `border`.
void boxBlurRows (const std::vector<float>& src, std::vector<float>& dst, int w, int h, int r, float border)
{
    const auto norm = 1.0f / (float) (2 * r + 1);
    for (int y = 0; y < h; ++y)
    {
        const auto* in = src.data() + (size_t) y * (size_t) w;
        auto* out = dst.data() + (size_t) y * (size_t) w;
        const auto at = [&] (int x) { return x < 0 || x >= w ? border : in[x]; };

        float acc = 0.0f;
        for (int x = -r; x <= r; ++x)
            acc += at (x);

        for (int x = 0; x < w; ++x)
        {
            out[x] = acc * norm;
            acc += at (x + r + 1) - at (x - r);
        }
    }
}

// The same along the columns.
void boxBlurColumns (const std::vector<float>& src, std::vector<float>& dst, int w, int h, int r, float border)
{
    const auto norm = 1.0f / (float) (2 * r + 1);
    std::vector<float> acc ((size_t) w, 0.0f);
    const auto row = [&] (int y) -> const float* { return y < 0 || y >= h ? nullptr : src.data() + (size_t) y * (size_t) w; };
    const auto add = [&] (int y, float sign)
    {
        if (const auto* in = row (y))
            for (int x = 0; x < w; ++x) acc[(size_t) x] += sign * in[x];
        else
            for (int x = 0; x < w; ++x) acc[(size_t) x] += sign * border;
    };

    for (int y = -r; y <= r; ++y)
        add (y, 1.0f);

    for (int y = 0; y < h; ++y)
    {
        auto* out = dst.data() + (size_t) y * (size_t) w;
        for (int x = 0; x < w; ++x)
            out[x] = acc[(size_t) x] * norm;
        add (y + r + 1, 1.0f);
        add (y - r, -1.0f);
    }
}

// Three box blurs come close to a Gaussian blur. `sigma` is in pixels.
void gaussianBlur (std::vector<float>& pixels, int w, int h, float sigma, float border)
{
    if (sigma < 0.3f)
        return;

    const auto ideal = std::sqrt (12.0f * sigma * sigma / 3.0f + 1.0f);
    auto lower = (int) std::floor (ideal);
    if (lower % 2 == 0)
        --lower;
    lower = juce::jmax (1, lower);
    const auto upper = lower + 2;
    const auto passesWithLower = juce::roundToInt ((12.0f * sigma * sigma - 3.0f * (float) (lower * lower) - 12.0f * (float) lower - 9.0f)
                                                   / (-4.0f * (float) lower - 4.0f));

    std::vector<float> other (pixels.size());
    for (int pass = 0; pass < 3; ++pass)
    {
        const auto r = ((pass < passesWithLower ? lower : upper) - 1) / 2;
        if (r < 1)
            continue;
        boxBlurRows (pixels, other, w, h, r, border);
        boxBlurColumns (other, pixels, w, h, r, border);
    }
}

// How much of each pixel a rounded box covers, 0 to 1.
std::vector<float> coverage (int w, int h, juce::Rectangle<float> shape, float radius, float scale)
{
    juce::Image mask (juce::Image::SingleChannel, w, h, true, juce::SoftwareImageType());
    {
        juce::Graphics g (mask);
        g.addTransform (juce::AffineTransform::scale (scale));
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (shape, juce::jmin (radius, shape.getWidth() * 0.5f, shape.getHeight() * 0.5f));
    }

    std::vector<float> out ((size_t) w * (size_t) h);
    const juce::Image::BitmapData data (mask, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < h; ++y)
    {
        const auto* line = data.getLinePointer (y);
        for (int x = 0; x < w; ++x)
            out[(size_t) y * (size_t) w + (size_t) x] = (float) line[x * data.pixelStride] / 255.0f;
    }
    return out;
}
} // namespace

ShadowCache::Entry ShadowCache::render (float width, float height, float radius, std::initializer_list<Shadow> shadows, bool inner, float scale)
{
    // A very soft shadow has no fine detail. Half the pixels are enough for it.
    float softest = 1.0e9f;
    for (const auto& s : shadows)
        softest = juce::jmin (softest, s.blur);
    if (! inner && softest >= 30.0f)
        scale = juce::jmin (scale, 1.0f);

    Entry e;
    e.pad = reach (shadows, inner);

    const auto w = juce::jmax (1, (int) std::ceil ((width + 2.0f * e.pad) * scale));
    const auto h = juce::jmax (1, (int) std::ceil ((height + 2.0f * e.pad) * scale));
    e.size = { (float) w / scale, (float) h / scale };

    const juce::Rectangle<float> shape (e.pad, e.pad, width, height);
    const auto own = inner ? coverage (w, h, shape, radius, scale) : std::vector<float>();

    // Premultiplied color, built up shadow by shadow. The first shadow in the list is on top.
    std::vector<float> a ((size_t) w * (size_t) h, 0.0f), r (a), g (a), b (a);

    for (auto it = std::rbegin (shadows); it != std::rend (shadows); ++it)
    {
        auto cover = coverage (w, h, shape.translated (it->dx, it->dy), radius, scale);
        if (inner)
            for (auto& v : cover)
                v = 1.0f - v;

        gaussianBlur (cover, w, h, it->blur * 0.5f * scale, inner ? 1.0f : 0.0f);

        const auto ca = it->colour.getFloatAlpha();
        const auto cr = it->colour.getFloatRed(), cg = it->colour.getFloatGreen(), cb = it->colour.getFloatBlue();
        for (size_t i = 0; i < cover.size(); ++i)
        {
            const auto sa = cover[i] * ca * (inner ? own[i] : 1.0f);
            const auto keep = 1.0f - sa;
            a[i] = sa + a[i] * keep;
            r[i] = cr * sa + r[i] * keep;
            g[i] = cg * sa + g[i] * keep;
            b[i] = cb * sa + b[i] * keep;
        }
    }

    e.image = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    {
    juce::Image::BitmapData data (e.image, juce::Image::BitmapData::writeOnly);
    const auto byte = [] (float v) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (v * 255.0f)); };
    for (int y = 0; y < h; ++y)
    {
        auto* line = (juce::PixelARGB*) data.getLinePointer (y);
        for (int x = 0; x < w; ++x)
        {
            const auto i = (size_t) y * (size_t) w + (size_t) x;
            line[x].setARGB (byte (a[i]), byte (r[i]), byte (g[i]), byte (b[i]));   // already premultiplied
        }
    }
    }

    // Keep the picture in the system's own image type. A software image would be copied again
    // (on Windows: sent to the graphics card again) on every draw.
    e.image = juce::NativeImageType().convert (e.image);
    return e;
}

float ShadowCache::reach (std::initializer_list<Shadow> shadows, bool inner)
{
    float pad = 0.0f;
    if (! inner)
        for (const auto& s : shadows)
            pad = juce::jmax (pad, std::ceil (juce::jmax (std::abs (s.dx), std::abs (s.dy)) + s.blur * 1.5f));
    return pad;
}

void ShadowCache::draw (juce::Graphics& g, juce::Rectangle<float> box, float radius, std::initializer_list<Shadow> shadows, bool inner)
{
    // Nothing to do when the shadow lies outside the area that is being redrawn.
    if (box.isEmpty() || ! g.clipRegionIntersects (box.expanded (reach (shadows, inner)).getSmallestIntegerContainer()))
        return;

    const auto scale = juce::jlimit (0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor());

    const auto paint = [&] (const Entry& e)
    {
        g.setOpacity (1.0f);
        g.drawImage (e.image, { box.getX() - e.pad, box.getY() - e.pad, e.size.x, e.size.y });
    };

    if (! reuse)
    {
        paint (render (box.getWidth(), box.getHeight(), radius, shadows, inner, scale));
        return;
    }

    juce::String key;
    key.preallocateBytes (96);
    key << (inner ? "i" : "o") << juce::roundToInt (box.getWidth() * 8.0f) << "x" << juce::roundToInt (box.getHeight() * 8.0f)
        << "r" << juce::roundToInt (radius * 8.0f) << "s" << juce::roundToInt (scale * 64.0f);
    for (const auto& s : shadows)
        key << "|" << juce::roundToInt (s.dx * 8.0f) << "," << juce::roundToInt (s.dy * 8.0f) << "," << juce::roundToInt (s.blur * 8.0f)
            << "," << juce::String::toHexString ((int) s.colour.getARGB());

    auto found = images.find (key);
    if (found == images.end())
    {
        // A new window size or theme makes new images. Drop the old ones before they pile up.
        if (images.size() > 220)
            images.clear();
        found = images.emplace (key, render (box.getWidth(), box.getHeight(), radius, shadows, inner, scale)).first;
    }
    paint (found->second);
}

void ShadowCache::drawOuter (juce::Graphics& g, juce::Rectangle<float> b, float radius, std::initializer_list<Shadow> s) { draw (g, b, radius, s, false); }
void ShadowCache::drawInner (juce::Graphics& g, juce::Rectangle<float> b, float radius, std::initializer_list<Shadow> s) { draw (g, b, radius, s, true); }

//==============================================================================
namespace box
{
namespace
{
// Screen: a flat shape with a 1 pt edge all round and a 1 pt light line along its top
// (CSS: inset 0 1px 0 edgeHi, inset 0 0 0 1px edge).
void edged (juce::Graphics& g, juce::Rectangle<float> b, float radius, juce::Colour fill, juce::Colour edge, juce::Colour top)
{
    const auto r = juce::jmin (radius, b.getHeight() * 0.5f, b.getWidth() * 0.5f);
    g.setColour (top);
    g.fillRoundedRectangle (b, r);
    g.setColour (edge);
    g.fillRoundedRectangle (b.withTrimmedTop (1.0f), r);
    g.setColour (fill);
    g.fillRoundedRectangle (b.reduced (1.0f), juce::jmax (0.0f, r - 1.0f));
}

// Screen: a key that sits on a 2 pt lip. Pressed, it sinks onto the lip.
void key (juce::Graphics& g, const Palette& p, juce::Rectangle<float> b, float radius, bool pressed)
{
    if (pressed)
    {
        const auto k = b.translated (0.0f, 2.0f);
        g.setColour (p.edge);
        g.fillRoundedRectangle (k, radius);
        g.setColour (p.tile);
        g.fillRoundedRectangle (k.reduced (1.0f), juce::jmax (0.0f, radius - 1.0f));
        return;
    }
    g.setColour (p.lip);
    g.fillRoundedRectangle (b.translated (0.0f, 2.0f), radius);
    edged (g, b, radius, p.tile, p.edge, p.edgeHi);
}

// Screen: a groove pressed into the panel: a 1 pt edge, and a second dark line along the top.
void groove (juce::Graphics& g, const Palette& p, juce::Rectangle<float> b, float radius)
{
    const auto r = juce::jmin (radius, b.getHeight() * 0.5f, b.getWidth() * 0.5f);
    g.setColour (p.edge);
    g.fillRoundedRectangle (b, r);
    g.setColour (p.well);
    g.fillRoundedRectangle ({ b.getX() + 1.0f, b.getY() + 2.0f, b.getWidth() - 2.0f, b.getHeight() - 3.0f }, juce::jmax (0.0f, r - 1.0f));
}
} // namespace

void tile (juce::Graphics& g, ShadowCache& c, const Palette& p, juce::Rectangle<float> b, float radius, bool pressed)
{
    if (p.screen())
    {
        key (g, p, b, radius, pressed);
        return;
    }
    if (! pressed)
        c.drawOuter (g, b, radius, { { 7.0f, 7.0f, 16.0f, p.lo }, { -7.0f, -7.0f, 16.0f, p.hi } });
    g.setColour (p.tile);
    g.fillRoundedRectangle (b, radius);
    if (pressed)
        c.drawInner (g, b, radius, { { 3.0f, 3.0f, 8.0f, p.ilo }, { -3.0f, -3.0f, 8.0f, p.ihi } });
}

void raised (juce::Graphics& g, ShadowCache& c, const Palette& p, juce::Rectangle<float> b, float radius, bool pressed)
{
    if (p.screen())
    {
        key (g, p, b, radius, pressed);
        return;
    }
    if (! pressed)
        c.drawOuter (g, b, radius, { { 3.0f, 3.0f, 8.0f, p.lo }, { -3.0f, -3.0f, 8.0f, p.hi } });
    g.setColour (p.tile);
    g.fillRoundedRectangle (b, radius);
    if (pressed)
        c.drawInner (g, b, radius, { { 2.0f, 2.0f, 5.0f, p.ilo }, { -2.0f, -2.0f, 5.0f, p.ihi } });
}

void chip (juce::Graphics& g, ShadowCache& c, const Palette& p, juce::Rectangle<float> b, float radius)
{
    if (p.screen())
    {
        key (g, p, b, radius, false);
        return;
    }
    c.drawOuter (g, b, radius, { { 2.0f, 2.0f, 6.0f, p.lo }, { -2.0f, -2.0f, 6.0f, p.hi } });
    g.setColour (p.tile);
    g.fillRoundedRectangle (b, radius);
}

void inset (juce::Graphics& g, ShadowCache& c, const Palette& p, juce::Rectangle<float> b, float radius, float depth, float blur)
{
    if (p.screen())
    {
        groove (g, p, b, radius);
        return;
    }
    c.drawInner (g, b, radius, { { depth, depth, blur, p.ilo }, { -depth, -depth, blur, p.ihi } });
}

void panel (juce::Graphics& g, ShadowCache& c, const Palette& p, juce::Rectangle<float> b, float radius)
{
    if (p.screen())
    {
        edged (g, b, radius, p.panel, p.edge, p.edgeHi);
        return;
    }
    // Soft: the panel is pressed into the surface, with a faint line round it.
    c.drawInner (g, b, radius, { { 2.0f, 2.0f, 6.0f, p.ilo }, { -2.0f, -2.0f, 6.0f, p.ihi } });
    g.setColour (p.line);
    g.drawRoundedRectangle (b.reduced (0.5f), radius - 0.5f, 1.0f);
}

void darkScreen (juce::Graphics& g, ShadowCache& c, const Palette& outer, juce::Colour fill, juce::Colour edge, juce::Rectangle<float> b, float radius)
{
    if (outer.screen())
    {
        // A dark screen set into the body: a 1 pt light line under it, a dark edge, and a 2 pt
        // dark line along the top inside (CSS: inset 0 2px 0 edge, inset 0 0 0 1px edge, 0 1px 0 hi).
        g.setColour (outer.edgeHi);
        g.fillRoundedRectangle (b.translated (0.0f, 1.0f), radius);
        g.setColour (edge);
        g.fillRoundedRectangle (b, radius);
        g.setColour (fill);
        g.fillRoundedRectangle ({ b.getX() + 1.0f, b.getY() + 2.0f, b.getWidth() - 2.0f, b.getHeight() - 3.0f }, juce::jmax (0.0f, radius - 1.0f));
        return;
    }
    // Soft: a dark screen pressed deep into the surface.
    g.setColour (fill);
    g.fillRoundedRectangle (b, radius);
    c.drawInner (g, b, radius, { { 3.0f, 3.0f, 10.0f, juce::Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.7f) },
                                 { -2.0f, -2.0f, 6.0f, juce::Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, 0.07f) } });
}

void glow (juce::Graphics& g, ShadowCache& c, juce::Rectangle<float> b, float radius, float blur, juce::Colour colour)
{
    c.drawOuter (g, b, radius, { { 0.0f, 0.0f, blur, colour } });
}

void toggle (juce::Graphics& g, ShadowCache& c, const Palette& p, juce::Rectangle<float> b, bool on, juce::Colour knobWhenOn)
{
    inset (g, c, p, b, b.getHeight() * 0.5f, 2.0f, 4.0f);
    const juce::Rectangle<float> knob (b.getX() + (on ? 27.0f : 3.0f), b.getY() + 3.0f, 24.0f, 24.0f);
    if (p.screen())
    {
        if (on)
        {
            glow (g, c, knob, 12.0f, 8.0f, knobWhenOn);   // a lit knob glows in its color
            g.setColour (knobWhenOn);
            g.fillEllipse (knob);
        }
        else
        {
            edged (g, knob, 12.0f, p.tile, p.edge, p.edgeHi);
        }
        return;
    }
    c.drawOuter (g, knob, 12.0f, { { 2.0f, 2.0f, 5.0f, p.lo } });
    g.setColour (on ? knobWhenOn : p.tile);
    g.fillEllipse (knob);
}
} // namespace box
} // namespace splitmix::ui
