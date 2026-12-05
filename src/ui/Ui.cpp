#include "Ui.h"

#include "../Parameters.h"
#include "../engine/FilterMap.h"

namespace splitmix::ui
{
namespace id = splitmix::params::id;

//==============================================================================
Param::Param (juce::AudioProcessorValueTreeState& s, const juce::String& paramId)
    : p (s.getParameter (paramId))
{
    jassert (p != nullptr);
}

void Param::drag (float n)
{
    n = juce::jlimit (0.0f, 1.0f, n);
    n = p->convertTo0to1 (p->convertFrom0to1 (n));   // lands on a value the parameter can hold
    if (juce::approximatelyEqual (n, p->getValue()))
        return;

    if (! inGesture)
    {
        p->beginChangeGesture();
        inGesture = true;
    }
    p->setValueNotifyingHost (n);
}

void Param::end()
{
    if (inGesture)
        p->endChangeGesture();
    inGesture = false;
}

void Param::set (float n)
{
    const bool wasInGesture = inGesture;
    drag (n);
    if (! wasInGesture)
        end();
}

//==============================================================================
Params::Params (juce::AudioProcessorValueTreeState& s)
    : level { Param (s, id::cleanLevel), Param (s, id::ampLevel), Param (s, id::roomLevel) },
      mute  { Param (s, id::cleanMute),  Param (s, id::ampMute),  Param (s, id::roomMute) },
      solo  { Param (s, id::cleanSolo),  Param (s, id::ampSolo),  Param (s, id::roomSolo) },
      pan   { Param (s, id::cleanPan),   Param (s, id::ampPan),   Param (s, id::roomPan) },
      width { Param (s, id::cleanWidth), Param (s, id::ampWidth), Param (s, id::roomWidth) },
      input (s, id::input), output (s, id::output), levelMatch (s, id::levelMatch), bypass (s, id::bypass),
      ampOn (s, id::ampOn), roomOn (s, id::roomOn),
      ampFilter (s, id::ampFilter), drive (s, id::ampDrive), ampTone (s, id::ampTone), cab (s, id::ampCab),
      ampFlip (s, id::ampFlip), ampStereo (s, id::ampStereo), ampModel (s, id::ampModel),
      roomFilter (s, id::roomFilter), roomSize (s, id::roomSize), roomDistance (s, id::roomDistance),
      roomTone (s, id::roomTone), roomStretch (s, id::roomStretch),
      roomFlip (s, id::roomFlip), roomModel (s, id::roomModel),
      roomSendClean (s, id::roomSendClean), roomSendAmp (s, id::roomSendAmp),
      abMorph (s, id::abMorph)
{
}

//==============================================================================
namespace
{
using K = Control::Kind;

const Control table[] {
    { id::cleanLevel,   "Clean",    "Clean level",   "bar_clean", K::percent,  1.0f },
    { id::ampLevel,     "Amp",      "Amp level",     "bar_amp",   K::percent,  1.0f },
    { id::roomLevel,    "Room",     "Room level",    "bar_room",  K::percent,  1.0f },
    { id::cleanPan,     "Pan",      "Clean pan",     "lab",       K::pan,      5.0f },
    { id::ampPan,       "Pan",      "Amp pan",       "lab",       K::pan,      5.0f },
    { id::roomPan,      "Pan",      "Room pan",      "lab",       K::pan,      5.0f },
    { id::cleanWidth,   "Width",    "Clean width",   "lab",       K::width,    5.0f },
    { id::ampWidth,     "Width",    "Amp width",     "lab",       K::width,    5.0f },
    { id::roomWidth,    "Width",    "Room width",    "lab",       K::width,    5.0f },
    { id::input,        "Input",    "Input",         "input",     K::decibels, 0.5f },
    { id::output,       "Output",   "Output",        "output",    K::decibels, 0.5f },
    { id::ampFilter,    "Filter",   "Amp filter",    "afilt",     K::filter,   2.0f },
    { id::ampDrive,     "Drive",    "Amp drive",     "drive",     K::decibels, 0.5f },
    { id::ampTone,      "Tone",     "Amp tone",      "atone",     K::tone,     2.0f },
    { id::ampCab,       "Cab",      "Cabinet",       "cab",       K::cab,      1.0f },
    { id::roomSize,     "Size",     "Room size",     "size",      K::percent,  1.0f },
    { id::roomDistance, "Distance", "Room distance", "dist",      K::distance, 1.0f },
    { id::roomTone,     "Tone",     "Room tone",     "rtone",     K::tone,     2.0f },
    { id::roomStretch,  "Stretch",  "Room stretch",  "stretch",   K::percent,  1.0f },
    { id::roomFilter,    "Filter",   "Room filter",     "rfilt",      K::filter,   2.0f },
    { id::roomSendClean, "Clean",    "Room send clean", "send_clean", K::percent,  1.0f },
    { id::roomSendAmp,   "Amp",      "Room send amp",   "send_amp",   K::percent,  1.0f },
    { id::abMorph,       "A/B morph","A/B morph",       "abm",        K::morph,    1.0f },
};

const juce::String trueMinus = juce::String::fromUTF8 ("\xe2\x88\x92");   // the real minus sign
const juce::String times = juce::String::fromUTF8 ("\xc3\x97");           // the multiplication sign
} // namespace

const Control& control (const juce::String& paramId)
{
    for (const auto& c : table)
        if (paramId == c.paramId)
            return c;
    jassertfalse;
    return table[0];
}

juce::String percentText (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }

juce::String decibelText (float db)
{
    if (db < -80.0f)
        return "Silent";
    if (std::abs (db) < 0.05f)
        return "0.0 dB";
    return (db > 0.0f ? juce::String ("+") : trueMinus) + juce::String (std::abs (db), 1) + " dB";
}

juce::String cabName (int choice)
{
    switch (choice)
    {
        case 0:  return "Off";
        case 1:  return "1" + times + "12";
        case 2:  return "2" + times + "12";
        case 3:  return "4" + times + "12";
        default: return "File";
    }
}

juce::String valueText (const Control& c, float v)
{
    switch (c.kind)
    {
        case K::percent:  return juce::String (juce::roundToInt (v)) + "%";
        case K::decibels: return decibelText (v);
        case K::tone:
        {
            const auto n = juce::roundToInt (v);
            return n == 0 ? juce::String ("Flat") : n > 0 ? "Bright " + juce::String (n) : "Dark " + juce::String (-n);
        }
        case K::distance:
        {
            const auto ms = juce::roundToInt (v);
            const auto m = (float) ms * 0.343f;
            return (m < 10.0f ? juce::String (m, 1) : juce::String (juce::roundToInt (m))) + " m, " + juce::String (ms) + " ms";
        }
        case K::filter:
            return splitmix::filter::side (v) == 0 ? juce::String ("Off") : splitmix::params::filterHzText (v);
        case K::pan:
        {
            const auto n = juce::roundToInt (std::abs (v));
            return n == 0 ? juce::String ("Center") : (v < 0.0f ? "Left " : "Right ") + juce::String (n);
        }
        case K::width:
        {
            const auto n = juce::roundToInt (v);
            return n == 0 ? juce::String ("Mono") : juce::String (n) + "%";
        }
        case K::cab: return cabName (juce::roundToInt (v));
        case K::morph:
        {
            if (v <= 0.4f) return "A";
            if (v >= 99.6f) return "B";
            return juce::String (juce::roundToInt (v)) + "%";
        }
    }
    return {};
}

juce::String controlName (const Control& c, float v)
{
    if (c.kind != K::filter)
        return c.label;
    const auto side = splitmix::filter::side (v);
    return side == 0 ? juce::String (c.label) : side > 0 ? juce::String ("Low cut") : juce::String ("High cut");
}

void nudge (Param& p, const Control& c, int direction)
{
    const auto d = (float) direction;
    if (c.kind == K::cab)
        p.setReal ((float) juce::jlimit (0, 3, p.index() + direction));   // the built-in cabinets; a cab file comes later
    else
        p.setReal (p.real() + d * c.fine);
}

//==============================================================================
void drawValue (juce::Graphics& g, const Palette& p, const Fonts& fonts, const juce::String& text, juce::Rectangle<float> line,
                int layer, ValueTone tone)
{
    if (! p.valueWindows)
    {
        const bool bold = tone == ValueTone::warn || tone == ValueTone::strong;
        const auto colour = tone == ValueTone::warn ? p.red : tone == ValueTone::dim ? p.dim : tone == ValueTone::strong ? p.ink : p.muted;
        drawText (g, fonts.text (12.0f, bold ? 600 : 400), colour, text, line);
        return;
    }

    // A small dark window, 19 points tall, as wide as the text plus 9 points each side.
    const auto font = fonts.text (12.0f, 600);
    const auto w = textWidth (font, text) + 18.0f;
    const juce::Rectangle<float> window (line.getCentreX() - w * 0.5f, line.getY() - 2.0f, w, 19.0f);
    g.setColour (p.windowEdge);   // a 1 point darker line along the top inside
    g.fillRoundedRectangle (window, 9.5f);
    g.setColour (p.windowBg);
    g.fillRoundedRectangle (window.withTrimmedTop (1.0f), 9.0f);
    const auto colour = tone == ValueTone::warn ? p.windowRed
                      : tone == ValueTone::dim ? p.windowDim
                      : (tone == ValueTone::quiet || tone == ValueTone::strong) ? p.muted
                      : layer < 0 ? p.windowInk : p.windowLayer[(size_t) layer];
    drawText (g, font, colour, text, window);
}

float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

void drawText (juce::Graphics& g, const juce::Font& f, juce::Colour c, const juce::String& s, juce::Rectangle<float> area,
               juce::Justification j, bool ellipsis)
{
    g.setColour (c);
    g.setFont (f);
    g.drawText (s, area, j, ellipsis);
}

float drawParagraph (juce::Graphics* g, const juce::Font& f, juce::Colour c, const juce::String& s, juce::Rectangle<float> area,
                     float lineHeight, juce::Justification j)
{
    juce::AttributedString text;
    text.setJustification (j);
    text.setWordWrap (juce::AttributedString::byWord);
    text.setLineSpacing (juce::jmax (0.0f, lineHeight - f.getHeight()));
    text.append (s, f, c);

    juce::TextLayout layout;
    layout.createLayout (text, area.getWidth());
    const auto height = (float) layout.getNumLines() * lineHeight;
    if (g != nullptr)
        layout.draw (*g, area.withHeight (juce::jmax (area.getHeight(), layout.getHeight() + 2.0f)));
    return height;
}
} // namespace splitmix::ui
