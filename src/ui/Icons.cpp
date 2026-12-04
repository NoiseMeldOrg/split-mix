#include "Icons.h"

#include "../engine/FilterMap.h"

#include <cmath>

namespace splitmix::ui::icons
{
namespace
{
constexpr float pi = juce::MathConstants<float>::pi;

float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }

// Draws on the mockup's 100 by 100 grid, scaled into a box.
struct Pen
{
    Pen (juce::Graphics& gr, Box b, juce::Colour c, float grid = 100.0f)
        : g (gr), colour (c), scale (b.getWidth() / grid),
          t (juce::AffineTransform::scale (scale).translated (b.getX(), b.getY())) {}

    void stroke (const juce::Path& p, float width, float opacity = 1.0f) const
    {
        g.setColour (colour.withMultipliedAlpha (opacity));
        g.strokePath (p, juce::PathStrokeType (width * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
    }

    void dashed (const juce::Path& p, float width, float dash, float gap, float opacity) const
    {
        juce::Path out;
        const float lengths[] { dash, gap };
        juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createDashedStroke (out, p, lengths, 2);
        g.setColour (colour.withMultipliedAlpha (opacity));
        g.fillPath (out, t);
    }

    void fill (const juce::Path& p, float opacity = 1.0f) const
    {
        g.setColour (colour.withMultipliedAlpha (opacity));
        g.fillPath (p, t);
    }

    juce::Graphics& g;
    juce::Colour colour;
    float scale;
    juce::AffineTransform t;
};

juce::Path lineBetween (float x1, float y1, float x2, float y2)
{
    juce::Path p;
    p.startNewSubPath (x1, y1);
    p.lineTo (x2, y2);
    return p;
}

// An arc around a centre that opens to the right, from -halfAngle to +halfAngle.
juce::Path rightArc (float cx, float cy, float r, float halfAngle)
{
    juce::Path p;
    p.addCentredArc (cx, cy, r, r, 0.0f, pi * 0.5f - halfAngle, pi * 0.5f + halfAngle, true);   // JUCE angles start at 12 o'clock
    return p;
}

juce::Path roundedSquare (float x, float y, float size, float r)
{
    juce::Path p;
    p.addRoundedRectangle (x, y, size, size, r);
    return p;
}
} // namespace

void clean (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // A sine wave that grows with the level. At 0 it is a flat line.
    const auto amount = 34.0f * v;
    juce::Path p;
    for (int i = 0; i <= 60; ++i)
    {
        const auto x = 12.0f + 76.0f * (float) i / 60.0f;
        const auto y = 50.0f - amount * std::sin ((float) i / 60.0f * pi * 3.0f);
        i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
    }
    Pen (g, b, c).stroke (p, 4.5f);
}

void amp (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // A guitar amp (2026-12-04; it was a horn): a box with a handle, a strip of knobs and a
    // speaker. Its sound waves grow and spread as the value rises.
    const Pen pen (g, b, c);

    juce::Path handle;
    handle.startNewSubPath (27.0f, 24.0f);
    handle.lineTo (27.0f, 20.0f);
    handle.quadraticTo (27.0f, 16.0f, 31.0f, 16.0f);
    handle.lineTo (41.0f, 16.0f);
    handle.quadraticTo (45.0f, 16.0f, 45.0f, 20.0f);
    handle.lineTo (45.0f, 24.0f);
    pen.stroke (handle, 4.0f);

    juce::Path box;
    box.addRoundedRectangle (10.0f, 24.0f, 52.0f, 58.0f, 9.0f);
    pen.stroke (box, 4.5f);
    pen.stroke (lineBetween (10.0f, 41.0f, 62.0f, 41.0f), 3.5f);

    juce::Path dots;
    for (const float x : { 22.0f, 32.0f, 42.0f })
        dots.addEllipse (x - 2.6f, 32.5f - 2.6f, 5.2f, 5.2f);
    dots.addEllipse (36.0f - 3.6f, 62.0f - 3.6f, 7.2f, 7.2f);   // the middle of the speaker
    pen.fill (dots);

    juce::Path speaker;
    speaker.addEllipse (36.0f - 13.0f, 62.0f - 13.0f, 26.0f, 26.0f);
    pen.stroke (speaker, 4.0f);

    for (int i = 0; i < 3; ++i)
    {
        const auto t = clamp01 (v * 3.0f - (float) i);
        if (t <= 0.0f)
            continue;
        const auto r = 36.0f + (float) i * 9.0f;   // around the speaker
        pen.stroke (rightArc (36.0f, 62.0f, r, pi / 6.5f * (0.6f + 0.4f * t)), 4.5f, 0.25f + 0.75f * t);
    }
}

void room (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // The outer wall is always there. Echo lines fill it in as the level rises.
    const Pen pen (g, b, c);
    pen.stroke (roundedSquare (14.0f, 14.0f, 72.0f, 14.0f), 4.5f);
    for (int k = 0; k < 3; ++k)
    {
        const auto t = clamp01 (v * 3.0f - (float) k);
        if (t <= 0.0f)
            continue;
        const auto size = 54.0f - (float) k * 16.0f;
        pen.stroke (roundedSquare (50.0f - size * 0.5f, 50.0f - size * 0.5f, size, 10.0f - (float) k * 2.5f), 4.0f, 0.25f + 0.75f * t);
    }
    juce::Path dot;
    dot.addEllipse (46.0f, 46.0f, 8.0f, 8.0f);
    pen.fill (dot);
}

void input (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // Arrows going into a line. Each arrow grows with the value.
    const Pen pen (g, b, c);
    pen.stroke (lineBetween (82.0f, 22.0f, 82.0f, 78.0f), 5.0f);
    const float q[] { clamp01 ((v - 0.4f) / 0.6f), clamp01 (v / 0.6f), 1.0f };
    const float h[] { 6.0f + 13.0f * q[0], 6.0f + 13.0f * q[1], 12.0f + 7.0f * v };
    const float xs[] { 18.0f, 38.0f, 58.0f };
    for (int i = 0; i < 3; ++i)
    {
        if (q[i] <= 0.02f)
            continue;
        juce::Path p;
        p.startNewSubPath (xs[i], 50.0f - h[i]);
        p.lineTo (xs[i] + 13.0f, 50.0f);
        p.lineTo (xs[i], 50.0f + h[i]);
        pen.stroke (p, 5.0f, 0.3f + 0.7f * q[i]);
    }
}

void drive (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // A wave that is round at low drive, a little flattened at 0 dB, and square at the top.
    const auto gain = 0.35f + 9.0f * v * v * v;
    const auto norm = std::tanh (gain);
    juce::Path p;
    for (int i = 0; i <= 80; ++i)
    {
        const auto x = 12.0f + 76.0f * (float) i / 80.0f;
        const auto y = 50.0f - 30.0f * std::tanh (gain * std::sin ((float) i / 80.0f * pi * 4.0f)) / norm;
        i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
    }
    Pen (g, b, c).stroke (p, 4.5f);
}

void output (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    const Pen pen (g, b, c);
    const float parts[] { 0.45f, 0.72f, 1.0f, 0.72f, 0.45f };
    for (int i = 0; i < 5; ++i)
    {
        const auto h = 6.0f + 58.0f * v * parts[i];
        const auto x = 26.0f + (float) i * 12.0f;
        pen.stroke (lineBetween (x, 50.0f + h * 0.5f, x, 50.0f - h * 0.5f), 6.0f);
    }
}

void tilt (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // A shelf that tips around a pivot. Right side up is brighter. Level means flat.
    const Pen pen (g, b, c);
    const auto t = (v - 0.5f) * 2.0f;
    const auto y1 = 50.0f + t * 20.0f, y2 = 50.0f - t * 20.0f;
    pen.dashed (lineBetween (14.0f, 50.0f, 86.0f, 50.0f), 2.0f, 3.0f, 6.0f, 0.3f);
    juce::Path p;
    p.startNewSubPath (14.0f, y1);
    p.cubicTo (42.0f, y1, 58.0f, y2, 86.0f, y2);
    pen.stroke (p, 4.5f);
    juce::Path dot;
    dot.addEllipse (45.0f, 45.0f, 10.0f, 10.0f);
    pen.fill (dot);
}

void cab (juce::Graphics& g, Box b, int choice, juce::Colour c)
{
    // A speaker cabinet. 0 is off, then one, two or four speakers. 4 is the user's own file.
    const Pen pen (g, b, c);
    const auto frame = roundedSquare (14.0f, 14.0f, 72.0f, 13.0f);
    if (choice == 0)
        pen.dashed (frame, 4.5f, 6.0f, 7.0f, 1.0f);
    else
        pen.stroke (frame, 4.5f);

    const auto speaker = [&] (float cx, float cy, float r)
    {
        juce::Path ring, dot;
        ring.addEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        pen.stroke (ring, 4.0f);
        const auto d = r * 0.28f;
        dot.addEllipse (cx - d, cy - d, d * 2.0f, d * 2.0f);
        pen.fill (dot);
    };

    if (choice == 1) speaker (50.0f, 50.0f, 21.0f);
    if (choice == 2) { speaker (33.0f, 50.0f, 13.0f); speaker (67.0f, 50.0f, 13.0f); }
    if (choice == 3) { speaker (34.0f, 34.0f, 11.5f); speaker (66.0f, 34.0f, 11.5f); speaker (34.0f, 66.0f, 11.5f); speaker (66.0f, 66.0f, 11.5f); }
    if (choice == 4)
    {
        juce::Path wave;
        wave.startNewSubPath (30.0f, 50.0f);
        wave.lineTo (38.0f, 36.0f); wave.lineTo (46.0f, 62.0f); wave.lineTo (54.0f, 40.0f); wave.lineTo (62.0f, 58.0f); wave.lineTo (70.0f, 50.0f);
        pen.stroke (wave, 4.0f);
    }
}

void filter (juce::Graphics& g, Box b, float knob, juce::Colour c)
{
    // What is left of the sound from low notes (left) to high notes (right). The middle is flat,
    // with a dot. Above it a low cut moves right; below it a high cut moves left.
    const Pen pen (g, b, c);
    const auto side = splitmix::filter::side (knob);
    if (side == 0)
    {
        pen.stroke (lineBetween (12.0f, 40.0f, 88.0f, 40.0f), 4.5f);
        juce::Path dot;
        dot.addEllipse (45.0f, 35.0f, 10.0f, 10.0f);
        pen.fill (dot);
        return;
    }
    const auto a = splitmix::filter::amount (knob);
    juce::Path p;
    if (side > 0)
    {
        const auto x = 24.0f + 44.0f * a;
        pen.dashed (lineBetween (12.0f, 40.0f, x, 40.0f), 2.0f, 3.0f, 6.0f, 0.3f);
        p.startNewSubPath (x - 14.0f, 80.0f);
        p.cubicTo (x - 4.0f, 80.0f, x - 6.0f, 40.0f, x + 10.0f, 40.0f);
        p.lineTo (88.0f, 40.0f);
    }
    else
    {
        const auto x = 76.0f - 44.0f * a;
        pen.dashed (lineBetween (x, 40.0f, 88.0f, 40.0f), 2.0f, 3.0f, 6.0f, 0.3f);
        p.startNewSubPath (12.0f, 40.0f);
        p.lineTo (x - 10.0f, 40.0f);
        p.cubicTo (x + 6.0f, 40.0f, x + 4.0f, 80.0f, x + 14.0f, 80.0f);
    }
    pen.stroke (p, 4.5f);
}

void decay (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // The room's tail. It takes longer to fall as the value rises.
    const Pen pen (g, b, c);
    const auto tau = 6.0f + 48.0f * v;
    juce::Path p;
    for (int i = 0; i <= 40; ++i)
    {
        const auto x = 16.0f + 70.0f * (float) i / 40.0f;
        const auto y = 80.0f - 58.0f * std::exp (-(x - 16.0f) / tau);
        i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
    }
    pen.stroke (lineBetween (16.0f, 80.0f, 86.0f, 80.0f), 2.0f, 0.3f);
    pen.stroke (lineBetween (16.0f, 22.0f, 16.0f, 80.0f), 4.5f);
    pen.stroke (p, 4.5f);
}

void distance (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // A sound source and a microphone. The microphone moves away as the value rises.
    const Pen pen (g, b, c);
    const auto x = 46.0f + 34.0f * v;
    juce::Path source;
    source.startNewSubPath (12.0f, 43.0f);
    source.lineTo (25.0f, 35.0f);
    source.lineTo (25.0f, 65.0f);
    source.lineTo (12.0f, 57.0f);
    source.closeSubPath();
    pen.fill (source);
    pen.dashed (lineBetween (31.0f, 50.0f, x - 12.0f, 50.0f), 3.0f, 2.0f, 6.0f, 0.6f);
    juce::Path mic;
    mic.addEllipse (x - 8.5f, 37.5f, 17.0f, 17.0f);
    pen.stroke (mic, 4.5f);
    pen.stroke (lineBetween (x, 55.0f, x, 72.0f), 4.0f);
}

void stretch (juce::Graphics& g, Box b, float v, juce::Colour c)
{
    // A room wave between two vertical bars. The bars and wave stretch wider from 50% to 200%.
    const Pen pen (g, b, c);
    const auto half = 16.0f + 20.0f * clamp01 (v);
    const auto x0 = 50.0f - half;
    const auto x1 = 50.0f + half;
    const auto w0 = x0 + 7.0f;
    const auto w1 = x1 - 7.0f;
    pen.dashed (lineBetween (12.0f, 50.0f, 88.0f, 50.0f), 2.0f, 3.0f, 6.0f, 0.25f);
    pen.stroke (lineBetween (x0, 26.0f, x0, 74.0f), 4.5f);
    pen.stroke (lineBetween (x1, 26.0f, x1, 74.0f), 4.5f);
    juce::Path p;
    for (int i = 0; i <= 48; ++i)
    {
        const auto t = (float) i / 48.0f;
        const auto x = w0 + (w1 - w0) * t;
        const auto y = 50.0f - 18.0f * std::sin (t * pi * 4.0f);
        i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
    }
    pen.stroke (p, 4.5f);
}

void logo (juce::Graphics& g, Box b, juce::Colour colour, std::array<float, 3> strength)
{
    const Pen pen (g, b, colour);

    // The dish: an ellipse (centre 26.5, 50; 15 by 40) as one outline, with the notch cut into its
    // left side. The notch's edges meet the ellipse at 11.85, 41.42 and at 11.85, 58.58. From the
    // lower point the outline runs around the bottom, the right and the top, back to the upper one.
    // (JUCE's angles start at 12 o'clock and go clockwise, so this arc runs backwards.)
    juce::Path dish;
    dish.startNewSubPath (11.85f, 41.42f);
    dish.lineTo (28.5f, 43.5f);
    dish.lineTo (28.5f, 56.5f);
    dish.lineTo (11.85f, 58.58f);
    dish.addCentredArc (26.5f, 50.0f, 15.0f, 40.0f, 0.0f, 4.49617f, -1.35458f, false);
    dish.closeSubPath();
    pen.fill (dish);

    // The three waves, with round ends: Clean, Amp and Room from the dish outward.
    const float radius[] { 29.0f, 44.5f, 60.0f }, halfAngle[] { 33.0f, 35.0f, 36.5f };
    for (size_t k = 0; k < 3; ++k)
        pen.stroke (rightArc (24.5f, 50.0f, radius[k], juce::degreesToRadians (halfAngle[k])), 7.6f, clamp01 (strength[k]));
}

void line (juce::Graphics& g, Box b, Line which, juce::Colour c)
{
    const Pen pen (g, b, c, 24.0f);

    if (which == Line::gear)
    {
        // A gear with eight teeth, so it cannot be read as a sun.
        const int n = 8;
        const float outer = 10.0f, inner = 7.4f, w = pi / (float) n;
        juce::Path p;
        for (int i = 0; i < n; ++i)
        {
            const auto a = (float) i / (float) n * 2.0f * pi;
            const float pts[4][2] { { inner, a - w * 0.52f }, { outer, a - w * 0.3f }, { outer, a + w * 0.3f }, { inner, a + w * 0.52f } };
            for (int j = 0; j < 4; ++j)
            {
                const auto x = 12.0f + pts[j][0] * std::cos (pts[j][1]);
                const auto y = 12.0f + pts[j][0] * std::sin (pts[j][1]);
                (i == 0 && j == 0) ? p.startNewSubPath (x, y) : p.lineTo (x, y);
            }
        }
        p.closeSubPath();
        p.addEllipse (9.0f, 9.0f, 6.0f, 6.0f);
        pen.stroke (p, 1.8f);
        return;
    }

    const char* d = which == Line::left  ? "M15 5l-7 7 7 7"
                  : which == Line::right ? "M9 5l7 7-7 7"
                  : which == Line::down  ? "M6 9l6 6 6-6"
                  : which == Line::into  ? "M12 4v15M6 13l6 6 6-6"
                  : which == Line::undo  ? "M9 6L4 11l5 5M4 11h10a5 5 0 0 1 0 10h-3"
                  : which == Line::redo  ? "M15 6l5 5-5 5M20 11H10a5 5 0 0 0 0 10h3"
                                         : "M12 3v8M6.6 6.6a7.6 7.6 0 1 0 10.8 0";
    pen.stroke (juce::Drawable::parseSVGPath (d), 2.2f);
}
} // namespace splitmix::ui::icons
