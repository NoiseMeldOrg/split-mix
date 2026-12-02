#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <SplitMixAssets.h>

#include <cmath>

namespace
{
// Light theme colors from `design/README.md`.
namespace colour
{
    const juce::Colour background { 0xffE3E5EA };
    const juce::Colour ink        { 0xff2A2C34 };
    const juce::Colour muted      { 0xff5F636F };
    const juce::Colour clean      { 0xff343741 };
    const juce::Colour amp        { 0xffDF5F2F };
    const juce::Colour room       { 0xff2F5FDF };
}

juce::Typeface::Ptr loadTypeface (const char* data, int size)
{
    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
}

juce::Font fontAt (const juce::Typeface::Ptr& face, float points)
{
    return juce::Font (juce::FontOptions (face).withPointHeight (points));
}

constexpr int windowWidth  = 960;
constexpr int windowHeight = 628;
} // namespace

SplitMixEditor::SplitMixEditor (SplitMixProcessor& p)
    : AudioProcessorEditor (p),
      noiseMeldLogo (juce::ImageCache::getFromMemory (SplitMixAssets::noisemeldlogo_png, SplitMixAssets::noisemeldlogo_pngSize)),
      unboundedLight (loadTypeface (SplitMixAssets::UnboundedLight_ttf, SplitMixAssets::UnboundedLight_ttfSize)),
      outfitRegular (loadTypeface (SplitMixAssets::OutfitRegular_ttf, SplitMixAssets::OutfitRegular_ttfSize))
{
    // Take keyboard focus only when the user tabs in, so the DAW keeps its space bar.
    setWantsKeyboardFocus (false);
    setSize (windowWidth, windowHeight);
}

void SplitMixEditor::drawHorn (juce::Graphics& g, juce::Rectangle<float> square)
{
    // The mockup draws on a 100 by 100 grid. Scale that grid into the square.
    const auto scale = square.getWidth() / 100.0f;
    const auto t = juce::AffineTransform::scale (scale).translated (square.getX(), square.getY());

    juce::Path body;
    body.addRoundedRectangle (6.0f, 40.0f, 12.0f, 20.0f, 3.0f);
    body.startNewSubPath (18.0f, 43.0f);
    body.lineTo (46.0f, 26.0f);
    body.lineTo (46.0f, 74.0f);
    body.lineTo (18.0f, 57.0f);
    body.closeSubPath();
    body.addEllipse (41.0f, 26.0f, 10.0f, 48.0f);

    g.setColour (colour::amp);
    g.fillPath (body, t);

    juce::Path stand;
    stand.startNewSubPath (27.0f, 60.0f);
    stand.lineTo (23.0f, 76.0f);
    g.strokePath (stand, juce::PathStrokeType (5.0f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);

    // One sound wave per layer: Clean, Amp, Room.
    const auto halfAngle = juce::MathConstants<float>::pi / 4.2f;
    const auto wave = [&] (float radius, juce::Colour c)
    {
        juce::Path arc;
        // JUCE measures arc angles clockwise from 12 o'clock.
        arc.addCentredArc (50.0f, 50.0f, radius, radius, 0.0f,
                           juce::MathConstants<float>::halfPi - halfAngle,
                           juce::MathConstants<float>::halfPi + halfAngle, true);
        g.setColour (c);
        g.strokePath (arc, juce::PathStrokeType (5.5f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
    };

    wave (16.0f, colour::clean);
    wave (27.0f, colour::amp);
    wave (38.0f, colour::room);
}

void SplitMixEditor::paint (juce::Graphics& g)
{
    g.fillAll (colour::background);

    // Header: the Noise Meld logo at the top left.
    if (noiseMeldLogo.isValid())
        g.drawImage (noiseMeldLogo, juce::Rectangle<float> (16.0f, 12.0f, 44.0f, 44.0f), juce::RectanglePlacement::centred);

    // The middle: the horn, the name and the version.
    auto area = getLocalBounds().toFloat();
    const auto hornSize = 140.0f;
    const auto hornTop = area.getCentreY() - 150.0f;
    drawHorn (g, { area.getCentreX() - hornSize / 2.0f, hornTop, hornSize, hornSize });

    g.setColour (colour::ink);
    g.setFont (fontAt (unboundedLight, 40.0f));
    g.drawText ("split mix", juce::Rectangle<float> (0.0f, hornTop + hornSize + 12.0f, area.getWidth(), 56.0f),
                juce::Justification::centred, false);

    g.setColour (colour::muted);
    g.setFont (fontAt (outfitRegular, 14.0f));
    g.drawText ("Version " + juce::String (SPLIT_MIX_VERSION_STRING),
                juce::Rectangle<float> (0.0f, hornTop + hornSize + 76.0f, area.getWidth(), 22.0f),
                juce::Justification::centred, false);

    g.drawText ("The sound passes through unchanged for now. The full screen comes later.",
                juce::Rectangle<float> (0.0f, area.getBottom() - 44.0f, area.getWidth(), 22.0f),
                juce::Justification::centred, false);
}
