#include "Widgets.h"

#include "../Parameters.h"

namespace splitmix::ui
{
namespace id = splitmix::params::id;

//==============================================================================
Widget::Widget (Ui& u) : ui (u)
{
    // A click never takes keyboard focus, so the DAW keeps its space bar.
    // Focus comes only from the Tab key.
    setMouseClickGrabsKeyboardFocus (false);
}

void Widget::place (juce::Rectangle<float> newShape)
{
    shape = newShape;
    const float padL = juce::jmax (margin, slopL);
    const float padT = juce::jmax (margin, slopT);
    const float padR = juce::jmax (margin, slopR);
    const float padB = juce::jmax (margin, juce::jmax (below, slopB));
    const juce::Rectangle<float> outer (shape.getX() - padL, shape.getY() - padT,
                                        shape.getWidth() + padL + padR, shape.getHeight() + padT + padB);
    setBounds (outer.getSmallestIntegerContainer());
    repaint();
}

void Widget::setSlop (float x, float y)
{
    setSlop (x, y, x, y);
}

void Widget::setSlop (float left, float top, float right, float bottom)
{
    slopL = left;
    slopT = top;
    slopR = right;
    slopB = bottom;
    if (! shape.isEmpty())
        place (shape);
}

juce::Rectangle<float> Widget::touchArea() const
{
    const auto b = box();
    return { b.getX() - slopL, b.getY() - slopT, b.getWidth() + slopL + slopR, b.getHeight() + slopT + slopB };
}

bool Widget::hitTest (int x, int y)
{
    return touchArea().contains ((float) x, (float) y);
}

const Palette& Widget::pal() const
{
    return onMixScreen && ui.pal().screen() ? mixScreenPalette (ui.pal().dark) : ui.pal();
}

void Widget::touchStarted()
{
    glidingAtTouch = false;
    if (const auto* list = findParentComponentOfClass<juce::Viewport>())
    {
        listPlaceAtTouch = list->getViewPosition();
        if (const auto* gliding = dynamic_cast<const GlidingList*> (list))
            glidingAtTouch = gliding->isGliding();
    }
}

bool Widget::listScrolled() const
{
    const auto* list = findParentComponentOfClass<juce::Viewport>();
    if (list == nullptr)
        return false;
    // A touch that stopped a gliding list counts as a scroll too.
    return glidingAtTouch || list->isCurrentlyScrollingOnDrag() || list->getViewPosition().getDistanceFrom (listPlaceAtTouch) > 2;
}

void Widget::paintFocusRing (juce::Graphics& g) const
{
    if (! hasKeyboardFocus (false))
        return;
    g.setColour (pal().roomLine);
    g.drawRoundedRectangle (focusBox().expanded (4.0f), focusRadius() + 4.0f, 2.0f);
}

//==============================================================================
Button::Button (Ui& u) : Widget (u)
{
    margin = 16.0f;
    setWantsKeyboardFocus (true);
}

std::unique_ptr<juce::AccessibilityHandler> Button::createAccessibilityHandler()
{
    // A screen reader sees a button with its name, and can press it.
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button,
        juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this]
        {
            if (! inert && onClick)
            {
                lastClick = box().getCentre();
                lastClickWasKey = true;
                onClick();
            }
        }));
}

void Button::paint (juce::Graphics& g)
{
    if (onPaint)
        onPaint (g, *this);
    paintFocusRing (g);
}

void Button::mouseDown (const juce::MouseEvent& e)
{
    if (inert || e.mods.isPopupMenu())
        return;
    touchStarted();
    down = true;
    repaint();
}

void Button::mouseDrag (const juce::MouseEvent& e)
{
    // A finger that leaves the button, or that scrolls the list under it, is not a tap.
    // Once the press is dropped it stays dropped until the next touch.
    if (down && (! touchArea().contains (e.position) || listScrolled()))
    {
        down = false;
        repaint();
    }
}

void Button::mouseUp (const juce::MouseEvent& e)
{
    if (! down)
        return;
    down = false;
    lastClick = e.position;
    lastClickWasKey = false;
    repaint();
    if (! listScrolled() && onClick)
        onClick();
}

bool Button::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;
    if (inert || ! (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey))
        return false;
    lastClick = box().getCentre();
    lastClickWasKey = true;
    if (onClick)
        onClick();
    return true;
}

namespace look
{
void raisedText (juce::Graphics& g, Ui& ui, const Button& b, const juce::String& text, const juce::Font& font, juce::Colour colour)
{
    const auto& p = b.pal();
    box::raised (g, ui.shadows(), p, b.box(), b.radius, b.isDown());
    // In the Screen style a pressed key sinks 2 points onto its lip, and its text goes with it.
    const auto face = b.isDown() && p.screen() ? b.box().translated (0.0f, 2.0f) : b.box();
    drawText (g, font, colour, text, face, juce::Justification::centred, true);
}

void filledText (juce::Graphics& g, Ui&, const Button& b, const juce::String& text, const juce::Font& font, juce::Colour fill, juce::Colour textColour)
{
    g.setColour (fill);
    g.fillRoundedRectangle (b.box(), b.radius);
    drawText (g, font, textColour, text, b.box());
}

void link (juce::Graphics& g, Ui& ui, const Button& b, const juce::String& text, juce::Colour colour)
{
    const auto font = ui.fonts().text (14.0f);
    const auto area = b.box();
    drawText (g, font, colour, text, area);
    const auto w = textWidth (font, text);
    const auto baseline = area.getCentreY() - font.getHeight() * 0.5f + font.getAscent();
    g.fillRect (juce::Rectangle<float> (area.getCentreX() - w * 0.5f, baseline + 2.5f, w, 1.0f));
}
} // namespace look

//==============================================================================
void drawControlIcon (juce::Graphics& g, juce::Rectangle<float> b, const Control& c, float norm, float real, int choice, juce::Colour colour)
{
    const juce::String pid (c.paramId);
    if (pid == id::input)             icons::input (g, b, norm, colour);
    else if (pid == id::output)       icons::output (g, b, norm, colour);
    else if (c.kind == Control::Kind::filter) icons::filter (g, b, real, colour);
    else if (pid == id::ampDrive)     icons::drive (g, b, norm, colour);
    else if (pid == id::ampCab)       icons::cab (g, b, choice, colour);
    else if (pid == id::roomSize)     icons::decay (g, b, norm, colour);
    else if (pid == id::roomDistance) icons::distance (g, b, norm, colour);
    else if (pid == id::roomStretch)  icons::stretch (g, b, norm, colour);
    else                              icons::tilt (g, b, norm, colour);
}

Tile::Tile (Ui& u, const juce::String& paramId, float icon, int layer)
    : Widget (u), info (control (paramId)), param (u.state(), paramId), iconSize (icon), colourLayer (layer)
{
    margin = 32.0f;
    below = 52.0f;      // the name and the value under the tile
    helpKey = info.help;
    setTitle (info.longLabel);   // the name a screen reader says
    setWantsKeyboardFocus (true);
}

float Tile::shownReal() const
{
    return ! pressed && displayOverride.has_value() ? *displayOverride : param.real();
}

float Tile::shownNorm() const
{
    return ! pressed && displayOverride.has_value()
         ? juce::jlimit (0.0f, 1.0f, param.toNorm (*displayOverride))
         : param.norm();
}

void Tile::setDisplayReal (std::optional<float> realValue)
{
    displayOverride = realValue;
}

juce::String Tile::text() const { return valueText (info, shownReal()); }

void Tile::refresh()
{
    const auto v = shownNorm();
    if (! juce::exactlyEqual (v, shown))
    {
        shown = v;
        repaint();
    }
}

void Tile::setQuiet (bool q)
{
    if (quiet != q)
    {
        quiet = q;
        repaint();
    }
}

void Tile::setNote (const juce::String& n)
{
    if (note != n)
    {
        note = n;
        repaint();
    }
}

void Tile::paint (juce::Graphics& g)
{
    const auto& p = pal();
    const auto b = box();
    box::tile (g, ui.shadows(), p, b, radius, pressed);

    // In the Screen style a pressed key sinks 2 points onto its lip, and its icon goes with it.
    const auto face = pressed && p.screen() ? b.translated (0.0f, 2.0f) : b;
    const auto colour = isOff() ? p.dim : colourLayer < 0 ? p.ink : p.layer (colourLayer);
    const auto r = shownReal();
    drawControlIcon (g, face.withSizeKeepingCentre (iconSize, iconSize), info, shownNorm(), r, juce::roundToInt (r), colour);

    // The name 6 points under the tile, then the value (in the Screen style, in a small dark window).
    const juce::Rectangle<float> name (b.getX() - margin, b.getBottom() + 6.0f, b.getWidth() + 2.0f * margin, 18.0f);
    drawText (g, ui.fonts().text (14.0f, 500), isOff() ? p.dim : p.ink, controlName (info, r), name);
    drawValue (g, p, ui.fonts(), note.isNotEmpty() ? note : text(), { b.getX() - margin, b.getBottom() + 30.5f, b.getWidth() + 2.0f * margin, 15.0f },
               colourLayer, quiet ? ValueTone::dim : ValueTone::normal);

    paintFocusRing (g);
}

// A drag covers the whole range. For Cab it covers the built-in cabinets: Off, 1x12, 2x12, 4x12.
float Tile::dragValue() const
{
    if (info.kind == Control::Kind::cab)
        return (float) juce::jlimit (0, 3, param.index()) / 3.0f;
    return param.norm();
}

void Tile::setDragValue (float v, bool asGesture)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if (info.kind == Control::Kind::cab)
        v = param.toNorm ((float) juce::roundToInt (v * 3.0f));

    asGesture ? param.drag (v) : param.set (v);
    refresh();
}

void Tile::showBubble()
{
    ui.bubble (*this, { box().getCentreX(), box().getY() - 26.0f }, valueText (info, param.real()));
}

void Tile::openSheet()
{
    ui.openSheet (info.kind == Control::Kind::cab ? Sheet::cabinet : Sheet::tile, info.paramId);
}

void Tile::mouseDown (const juce::MouseEvent& e)
{
    if (isOff())
        return;

    if (e.mods.isPopupMenu())
    {
        openSheet();
        return;
    }

    if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        param.set (param.defaultNorm());
        refresh();
        showBubble();
        return;
    }

    pressed = true;
    moved = false;
    held = false;
    start = e.position;
    lastY = e.position.y;
    curValue = dragValue();
    // Hold-to-open-sheet is for touch and pen only; mouse users have right click and never lose drags to a timer.
    if (e.source.isTouch() || e.source.isPen())
        startTimer (holdMs);
    showBubble();
    repaint();
}

void Tile::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressed)
        return;

    if (e.position.getDistanceFrom (start) > 6.0f)
        stopTimer();   // the finger moved: this is not a press and hold
    if (! moved)
    {
        if (std::abs (start.y - e.position.y) <= 3.0f)
            return;
        moved = true;
        lastY = start.y;
    }

    const auto step = lastY - e.position.y;
    lastY = e.position.y;
    curValue = juce::jlimit (0.0f, 1.0f, curValue + step / 220.0f * (e.mods.isShiftDown() ? 0.25f : 1.0f));
    setDragValue (curValue, true);
    showBubble();
}

void Tile::mouseUp (const juce::MouseEvent& e)
{
    stopTimer();
    if (! pressed)
        return;

    pressed = false;
    param.end();
    repaint();
    if (moved || held)
        return;

    if (info.kind == Control::Kind::cab)
    {
        // One step per tap: Off, 1x12, 2x12, 4x12, and round again.
        const auto i = param.index();
        param.setReal ((float) (i >= 3 ? 0 : i + 1));
        refresh();
        showBubble();
    }
    else if ((e.eventTime - lastTap).inMilliseconds() < doubleTapMs)
    {
        param.set (param.defaultNorm());
        refresh();
        showBubble();
        lastTap = {};
    }
    else
    {
        lastTap = e.eventTime;
    }
}

void Tile::timerCallback()
{
    stopTimer();
    if (! pressed || moved)
        return;

    // Press and hold: open the sheet, and end the touch.
    held = true;
    pressed = false;
    param.end();
    repaint();
    openSheet();
}

void Tile::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (isOff() || juce::approximatelyEqual (wheel.deltaY, 0.0f))
        return;

    const auto dy = wheel.isReversed ? -wheel.deltaY : wheel.deltaY;
    if (info.kind == Control::Kind::cab)
    {
        // One step per notch. A smooth wheel or a trackpad sends many small moves: add them up.
        wheelSum += dy;
        if (std::abs (wheelSum) < 0.08f)
            return;
        setDragValue (dragValue() + (wheelSum > 0.0f ? 1.0f : -1.0f) / 3.0f, false);
        wheelSum = 0.0f;
    }
    else
    {
        setDragValue (dragValue() + dy * 0.15f * (e.mods.isShiftDown() ? 0.25f : 1.0f), false);
    }
    showBubble();
}

bool Tile::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;
    if (isOff())
        return false;

    const bool stepped = info.kind == Control::Kind::cab;
    const auto oneStep = stepped ? 1.0f / 3.0f : 0.02f;
    const auto bigStep = stepped ? 1.0f / 3.0f : 0.1f;

    float to = 0.0f;
    if (key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey)        to = dragValue() + oneStep;
    else if (key == juce::KeyPress::downKey || key == juce::KeyPress::leftKey)  to = dragValue() - oneStep;
    else if (key == juce::KeyPress::pageUpKey)                                  to = dragValue() + bigStep;
    else if (key == juce::KeyPress::pageDownKey)                                to = dragValue() - bigStep;
    else if (key == juce::KeyPress::homeKey)                                    to = 0.0f;
    else if (key == juce::KeyPress::endKey)                                     to = 1.0f;
    else return false;

    setDragValue (to, false);
    showBubble();
    return true;
}

//==============================================================================
bool MeterLevels::push (float left, float right, int numChannels)
{
    const float peaks[2] { left, right };
    bool changed = numChannels != channels;
    channels = juce::jlimit (1, 2, numChannels);

    for (int ch = 0; ch < channels; ++ch)
    {
        const auto i = (size_t) ch;
        const auto now = juce::Decibels::gainToDecibels (peaks[ch], -100.0f);
        const auto next = juce::jmax (now, db[i] - 0.9f, -100.0f);   // the column falls about 27 dB a second
        changed = changed || std::abs (next - db[i]) > 0.05f;
        db[i] = next;

        // The peak line holds for 1.4 seconds, then falls 30 dB a second, never below the column.
        const auto before = peak[i];
        if (now >= peak[i])
        {
            peak[i] = now;
            hold[i] = holdTicks;
        }
        else if (--hold[i] < 0)
        {
            peak[i] = juce::jmax (next, peak[i] - 1.0f);
        }
        changed = changed || std::abs (before - peak[i]) > 0.05f;
    }
    return changed;
}

void drawBarMeter (juce::Graphics& g, const Palette& p, juce::Rectangle<float> t, const MeterLevels& levels, float handleY,
                   juce::Colour under, juce::Colour over, bool zones)
{
    const auto bottom = t.getBottom();
    const auto n = levels.channels;
    // Two columns are 3 apart, or 4 when that gives each a whole width (a mix bar's track is 72
    // wide: 34, 4, 34), so their edges sit on whole pixels.
    const auto gap = 3.0f + std::fmod (t.getWidth() - 3.0f, 2.0f);
    const auto width = (t.getWidth() - gap * (float) (n - 1)) / (float) n;
    const auto heightOf = [&t] (float dB) { return juce::jlimit (0.0f, 1.0f, (dB + 60.0f) / 66.0f) * t.getHeight(); };
    // Without zones the whole column is in the bar's own color.
    const auto yellowAt = zones ? bottom - heightOf (MeterLevels::yellowDb) : t.getY();
    const auto redAt = zones ? bottom - heightOf (MeterLevels::redDb) : t.getY();

    {
        juce::Graphics::ScopedSaveState lamps (g);
        if (p.screen())
        {
            // The Screen style's meter is in pieces, like a row of small lamps: 5 lit, 2 dark.
            // Between the lamps the shade or the empty track shows. (A path, not a list of
            // whole-number rects: on Windows those snap to device pixels, and at a window size
            // such as 75% some gaps would close.)
            juce::Path rows;
            for (auto y = bottom; y > t.getY(); y -= 7.0f)
                rows.addRectangle (t.getX(), y - 5.0f, t.getWidth(), 5.0f);
            g.reduceClipRegion (rows);
        }

        for (int ch = 0; ch < n; ++ch)
        {
            const auto h = heightOf (levels.db[(size_t) ch]);
            if (h <= 0.0f)
                continue;
            const juce::Rectangle<float> lit (t.getX() + (float) ch * (width + gap), bottom - h, width, h);

            // The bar's color: brighter under the handle, plainer over it. With zones, yellow
            // from -12 dB and red from -3 dB, the same on both sides of the handle.
            const auto colourTop = juce::jmax (lit.getY(), yellowAt);
            const auto split = juce::jlimit (colourTop, bottom, handleY);
            if (split > colourTop)
            {
                g.setColour (over);
                g.fillRect (lit.withTop (colourTop).withBottom (split));
            }
            if (bottom > split)
            {
                g.setColour (under);
                g.fillRect (lit.withTop (split));
            }
            if (zones && lit.getY() < yellowAt)
            {
                g.setColour (p.solo);
                g.fillRect (lit.withTop (juce::jmax (lit.getY(), redAt)).withBottom (yellowAt));
            }
            if (zones && lit.getY() < redAt)
            {
                g.setColour (p.lamp);
                g.fillRect (lit.withBottom (redAt));
            }
        }
    }

    // The line that holds the loudest moment. Red in the red zone.
    for (int ch = 0; ch < n; ++ch)
    {
        const auto pk = levels.peak[(size_t) ch];
        if (pk > -58.0f)
        {
            g.setColour (zones && pk > MeterLevels::redDb ? p.lamp : p.ink);
            g.fillRect (t.getX() + (float) ch * (width + gap), bottom - heightOf (pk) - 1.0f, width, 2.0f);
        }
    }
}

void drawBarHandle (juce::Graphics& g, const Palette& p, juce::Rectangle<float> t, float handleY)
{
    const juce::Rectangle<float> handle (t.getX(), handleY - 5.0f, t.getWidth(), 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (handle.translated (0.0f, 2.0f), 5.0f);
    g.setColour (p.ink);
    g.fillRoundedRectangle (handle, 5.0f);
    g.setColour (p.bg.withAlpha (0.8f));
    g.fillRect (handle.getX() + handle.getWidth() * 0.28f, handle.getCentreY() - 0.5f, handle.getWidth() * 0.44f, 1.0f);
}

//==============================================================================
Meter::Meter (Ui& u) : Widget (u)
{
    margin = 2.0f;
    radius = 8.0f;
    // A readout, not a control: it is only 21 points tall, so it takes no touch. A tap on the bar
    // clears the clip light.
    setInterceptsMouseClicks (false, false);
}

void Meter::push (float left, float right, int numChannels)
{
    bool changed = levels.push (left, right, numChannels);

    const float peaks[2] { left, right };
    for (int ch = 0; ch < levels.channels; ++ch)
        if (peaks[ch] > 1.0f && ! clipped)
        {
            clipped = true;
            changed = true;
            repaint();   // the number turns red
        }

    // The number is the held peak.
    const auto text = decibelText (std::round (levels.loudestPeakDb() * 2.0f) / 2.0f);
    if (text != reading)
    {
        reading = text;
        repaint();
    }

    if (changed && onLevels != nullptr)
        onLevels();   // the bar draws the columns and the clip light
}

void Meter::clearClip()
{
    if (clipped)
    {
        clipped = false;
        repaint();
        if (onLevels != nullptr)
            onLevels();
    }
}

void Meter::paint (juce::Graphics& g)
{
    const auto area = box();
    drawValue (g, pal(), ui.fonts(), reading, area.withSizeKeepingCentre (area.getWidth(), 15.0f), valueLayer,
               clipped ? ValueTone::warn : ValueTone::normal);
}

//==============================================================================
Fader::Fader (Ui& u, const juce::String& paramId, int layer)
    : Widget (u), info (control (paramId)), param (u.state(), paramId), colourLayer (layer)
{
    margin = 20.0f;
    radius = 16.0f;   // for the Help outline and the focus ring
    helpKey = info.help;
    setTitle (info.longLabel);   // the name a screen reader says
    setWantsKeyboardFocus (true);
}

void Fader::setMeter (Meter* m)
{
    meter = m;
    if (meter != nullptr)
        meter->onLevels = [this]
        {
            // Only what the levels change: the track, and the clip light with its glow.
            repaint (track().getSmallestIntegerContainer());
            repaint (juce::Rectangle<float> (box().getRight() - 19.0f, box().getY() + 9.0f, 10.0f, 10.0f).expanded (10.0f).getSmallestIntegerContainer());
        };
}

juce::Rectangle<float> Fader::track() const
{
    const auto b = box();
    return { b.getX() + 10.0f, b.getY() + 62.0f, b.getWidth() - 20.0f, b.getHeight() - 72.0f };
}

bool Fader::hitTest (int x, int y)
{
    // The track, plus 12 points above it, 4 to each side and 4 below the key.
    const auto b = box();
    return juce::Rectangle<float> (b.getX() - 4.0f, track().getY() - 12.0f, b.getWidth() + 8.0f, b.getBottom() + 4.0f - (track().getY() - 12.0f))
        .contains ((float) x, (float) y);
}

float Fader::shownReal() const
{
    return ! pressed && displayOverride.has_value() ? *displayOverride : param.real();
}

float Fader::shownNorm() const
{
    return ! pressed && displayOverride.has_value()
         ? juce::jlimit (0.0f, 1.0f, param.toNorm (*displayOverride))
         : param.norm();
}

void Fader::setDisplayReal (std::optional<float> realValue)
{
    displayOverride = realValue;
}

void Fader::refresh()
{
    const auto v = shownNorm();
    if (! juce::exactlyEqual (v, shown))
    {
        shown = v;
        repaint();
    }
}

void Fader::paint (juce::Graphics& g)
{
    const auto& p = pal();
    const auto b = box();
    const auto v = juce::jlimit (0.0f, 1.0f, shownNorm());

    // The key. In the Screen style a bar does not sink when pressed (the track stays under the finger).
    box::tile (g, ui.shadows(), p, b, p.screen() ? 16.0f : 20.0f, pressed && ! p.screen());

    // Its icon, at the top, as big as a tile's.
    const auto colour = colourLayer < 0 ? p.ink : p.layer (colourLayer);
    drawControlIcon (g, { b.getCentreX() - 22.0f, b.getY() + 9.0f, 44.0f, 44.0f }, info, v, shownReal(), 0, colour);

    // The clip light, in the top corner.
    const juce::Rectangle<float> lamp (b.getRight() - 19.0f, b.getY() + 9.0f, 10.0f, 10.0f);
    if (meter != nullptr && meter->isClipped())
    {
        box::glow (g, ui.shadows(), lamp, 5.0f, 9.0f, p.lamp);
        g.setColour (p.lamp);
        g.fillEllipse (lamp);
    }
    else
    {
        box::inset (g, ui.shadows(), p, lamp, 5.0f, 1.5f, 3.0f);
    }

    const auto t = track();
    const auto trackRadius = p.screen() ? 8.0f : 12.0f;
    box::inset (g, ui.shadows(), p, t, trackRadius, 2.0f, 5.0f);

    {
        juce::Path clip;
        clip.addRoundedRectangle (t, trackRadius);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (clip);

        // The handle is the fader's place. From it to the bottom the track has a brighter shade,
        // as every bar has under its handle.
        const auto bottom = t.getBottom();
        const auto handleY = bottom - v * t.getHeight();
        g.setColour (colourLayer < 0 ? p.outFill : p.bar[(size_t) colourLayer].set);
        g.fillRect (t.withTop (handleY));

        // The meter: green, yellow and red.
        if (meter != nullptr)
            drawBarMeter (g, p, t, meter->getLevels(), handleY, p.meterUnder, p.meterOver, true);

        // A mark at 0 dB.
        g.setColour (p.tick);
        g.fillRect (t.getX(), bottom - param.defaultNorm() * t.getHeight() - 1.0f, 6.0f, 2.0f);

        drawBarHandle (g, p, t, handleY);
    }

    paintFocusRing (g);
}

void Fader::showBubble()
{
    ui.bubble (*this, { box().getCentreX(), box().getY() + 30.0f }, valueText (info, param.real()));   // over the icon, clear of the track
}

void Fader::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        ui.openSheet (Sheet::tile, info.paramId);
        return;
    }
    if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        param.set (param.defaultNorm());
        refresh();
        showBubble();
        return;
    }
    // The fader moves from where it is. A touch alone changes nothing.
    pressed = true;
    moved = false;
    startY = e.position.y;
    lastY = e.position.y;
    curValue = param.norm();
    showBubble();
    repaint();
}

void Fader::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressed)
        return;
    // A finger that wobbles on a touch screen moves nothing (and writes no automation).
    if (! moved)
    {
        if (std::abs (startY - e.position.y) <= deadZone)
            return;
        moved = true;
        lastY = startY + (e.position.y < startY ? -deadZone : deadZone);
    }
    const auto step = lastY - e.position.y;
    lastY = e.position.y;
    curValue = juce::jlimit (0.0f, 1.0f, curValue + step / track().getHeight() * (e.mods.isShiftDown() ? 0.25f : 1.0f));
    param.drag (curValue);
    refresh();
    showBubble();
}

void Fader::mouseUp (const juce::MouseEvent& e)
{
    if (! pressed)
        return;
    pressed = false;
    param.end();
    if (! moved)
    {
        if ((e.eventTime - lastTap).inMilliseconds() < Tile::doubleTapMs)
        {
            param.set (param.defaultNorm());
            refresh();
            showBubble();
            lastTap = {};
        }
        else
        {
            lastTap = e.eventTime;
            // A tap changes no level (the handle never jumps), so a tap clears the clip light.
            if (meter != nullptr)
                meter->clearClip();
        }
    }
    repaint();
}

void Fader::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (juce::approximatelyEqual (wheel.deltaY, 0.0f))
        return;
    const auto dy = wheel.isReversed ? -wheel.deltaY : wheel.deltaY;
    param.set (juce::jlimit (0.0f, 1.0f, param.norm() + dy * 0.15f * (e.mods.isShiftDown() ? 0.25f : 1.0f)));
    refresh();
    showBubble();
}

bool Fader::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;

    // Return or the space bar clears the clip light, as a tap does.
    if ((key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey) && meter != nullptr)
    {
        meter->clearClip();
        return true;
    }

    float by = 0.0f;
    if (key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey)        by = 0.02f;
    else if (key == juce::KeyPress::downKey || key == juce::KeyPress::leftKey)  by = -0.02f;
    else if (key == juce::KeyPress::pageUpKey)                                  by = 0.1f;
    else if (key == juce::KeyPress::pageDownKey)                                by = -0.1f;
    else return false;

    param.set (juce::jlimit (0.0f, 1.0f, param.norm() + by));
    refresh();
    showBubble();
    return true;
}

//==============================================================================
MorphFader::MorphFader (Ui& u)
    : Widget (u), info (control (id::abMorph)), param (u.state(), id::abMorph)
{
    margin = 16.0f;
    radius = 13.0f;
    helpKey = "abm";
    setTitle ("A/B morph");
    setWantsKeyboardFocus (true);
}

// The A/B Morph slider and the two Room send throws are drawn the same way (Michael, 2026-12-05):
// a track 26 tall, and a handle 12 wide and as tall as the track. As in the mockup, the track's
// corners are 8 in the Screen style and 13 in the Soft style.
constexpr float sliderTrackHeight = 26.0f, sliderHandleWidth = 12.0f;
static float sliderTrackRadius (const Palette& p) { return p.screen() ? 8.0f : 13.0f; }

static void paintSliderHandle (juce::Graphics& g, const Palette& p, juce::Rectangle<float> track, float handleX, juce::Colour colour)
{
    const juce::Rectangle<float> handle (handleX - sliderHandleWidth * 0.5f, track.getY(), sliderHandleWidth, track.getHeight());
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (handle.translated (0.0f, 2.0f), 6.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (handle, 6.0f);
    g.setColour (p.bg.withAlpha (0.8f));
    g.fillRect (handle.getCentreX() - 0.5f, handle.getY() + handle.getHeight() * 0.26f, 1.0f, handle.getHeight() * 0.48f);
}

juce::Rectangle<float> MorphFader::track() const
{
    const auto b = box();
    return { b.getX(), b.getCentreY() - sliderTrackHeight * 0.5f, b.getWidth(), sliderTrackHeight };
}

float MorphFader::focusRadius() const
{
    return sliderTrackRadius (pal());
}

void MorphFader::refresh()
{
    const auto v = param.norm();
    if (! juce::exactlyEqual (v, shown))
    {
        shown = v;
        repaint();
    }
}

float MorphFader::valueAtX (float x) const
{
    const auto t = track();
    const float span = juce::jmax (1.0f, t.getWidth() - 12.0f);
    return juce::jlimit (0.0f, 1.0f, (x - (t.getX() + 6.0f)) / span);
}

void MorphFader::showBubble()
{
    const auto t = track();
    const float handleX = t.getX() + 6.0f + juce::jlimit (0.0f, 1.0f, param.norm()) * (t.getWidth() - 12.0f);
    ui.bubble (*this, { handleX, t.getY() - 28.0f }, valueText (info, param.real()));
}

void MorphFader::syncEndSide()
{
    const auto v = param.norm();
    if (v <= 0.004f)
        ui.host().session().setEditSide (0, false);
    else if (v >= 0.996f)
        ui.host().session().setEditSide (1, false);
}

void MorphFader::paint (juce::Graphics& g)
{
    const auto& p = pal();
    const auto t = track();
    const auto v = juce::jlimit (0.0f, 1.0f, param.norm());

    const float trackRadius = sliderTrackRadius (p);
    box::inset (g, ui.shadows(), p, t, trackRadius, 2.0f, 5.0f);

    const float handleX = t.getX() + 6.0f + v * (t.getWidth() - 12.0f);
    {
        juce::Path clip;
        clip.addRoundedRectangle (t, trackRadius);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (clip);

        if (v > 0.001f)
        {
            g.setColour (p.outFill);
            g.fillRect (juce::Rectangle<float> (t.getX(), t.getY(), handleX - t.getX(), t.getHeight()));
        }

        // 50% center tick.
        g.setColour (p.tick);
        g.fillRect (t.getCentreX() - 1.0f, t.getY(), 2.0f, t.getHeight());
    }

    // Vertical handle (12 x 26) with subtle shadow and center notch.
    paintSliderHandle (g, p, t, handleX, p.ink);

    paintFocusRing (g);
}

void MorphFader::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        ui.openSheet (Sheet::tile, id::abMorph);
        return;
    }

    if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        ui.host().session().setEditSide (0, true);
        refresh();
        showBubble();
        return;
    }

    pressed = true;
    dragged = false;
    held = false;
    start = e.position;
    lastX = e.position.x;
    curValue = param.norm();

    if (e.source.isTouch() || e.source.isPen())
    {
        startTimer (holdMs);
    }
    else if (! e.mods.isShiftDown() && (e.eventTime - lastTap).inMilliseconds() >= doubleTapMs)
    {
        // Single-click on the track jumps directly to the clicked position without blocking double-click reset.
        const auto clickedVal = valueAtX (e.position.x);
        if (std::abs (clickedVal - curValue) > 0.005f)
        {
            ui.host().session().ensureSideB();
            curValue = clickedVal;
            param.drag (curValue);
            refresh();
        }
    }
    showBubble();
    repaint();
}

void MorphFader::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressed)
        return;

    if (e.position.getDistanceFrom (start) > 6.0f)
        stopTimer();

    if (! dragged && std::abs (e.position.x - start.x) <= 3.0f)
        return;

    ui.host().session().ensureSideB();
    if (! dragged)
    {
        dragged = true;
        lastX = start.x;
    }
    const float span = juce::jmax (1.0f, track().getWidth() - 12.0f);
    const float dx = e.position.x - lastX;
    lastX = e.position.x;
    curValue = juce::jlimit (0.0f, 1.0f, curValue + (dx / span) * (e.mods.isShiftDown() ? 0.25f : 1.0f));
    param.drag (curValue);
    refresh();
    showBubble();
}

void MorphFader::mouseUp (const juce::MouseEvent& e)
{
    stopTimer();
    if (! pressed)
        return;

    pressed = false;
    param.end();
    repaint();

    if (held)
        return;

    if (dragged)
    {
        syncEndSide();
        return;
    }

    if ((e.eventTime - lastTap).inMilliseconds() < doubleTapMs)
    {
        ui.host().session().setEditSide (0, true);
        refresh();
        showBubble();
        lastTap = {};
    }
    else
    {
        syncEndSide();
        lastTap = e.eventTime;
    }
}

void MorphFader::timerCallback()
{
    stopTimer();
    if (! pressed || dragged)
        return;
    held = true;
    pressed = false;
    param.end();
    repaint();
    ui.openSheet (Sheet::tile, id::abMorph);
}

void MorphFader::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float rawDelta = ! juce::approximatelyEqual (wheel.deltaX, 0.0f) ? -wheel.deltaX : wheel.deltaY;
    if (juce::approximatelyEqual (rawDelta, 0.0f))
        return;
    const float d = wheel.isReversed ? -rawDelta : rawDelta;
    if (d > 0.0f)
        ui.host().session().ensureSideB();
    param.set (juce::jlimit (0.0f, 1.0f, param.norm() + d * 0.15f * (e.mods.isShiftDown() ? 0.25f : 1.0f)));
    syncEndSide();
    refresh();
    showBubble();
}

bool MorphFader::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;

    float to = param.norm();
    if (key == juce::KeyPress::rightKey || key == juce::KeyPress::upKey)         to += 0.02f;
    else if (key == juce::KeyPress::leftKey || key == juce::KeyPress::downKey)   to -= 0.02f;
    else if (key == juce::KeyPress::pageUpKey)                                   to += 0.10f;
    else if (key == juce::KeyPress::pageDownKey)                                 to -= 0.10f;
    else if (key == juce::KeyPress::homeKey)                                     to = 0.0f;
    else if (key == juce::KeyPress::endKey)                                      to = 1.0f;
    else return false;

    to = juce::jlimit (0.0f, 1.0f, to);
    if (to > 0.004f)
        ui.host().session().ensureSideB();
    param.set (to);
    syncEndSide();
    refresh();
    showBubble();
    return true;
}

//==============================================================================
ThrowFader::ThrowFader (Ui& u, const juce::String& paramId, int layer)
    : Widget (u), info (control (paramId)), param (u.state(), paramId), colourLayer (layer)
{
    margin = 16.0f;
    radius = 8.0f;
    helpKey = info.help;
    setTitle (info.longLabel);
    setWantsKeyboardFocus (true);
}

juce::Rectangle<float> ThrowFader::track() const
{
    const auto b = box();
    return { b.getX(), b.getY() + 4.0f, b.getWidth(), sliderTrackHeight };
}

float ThrowFader::focusRadius() const
{
    return sliderTrackRadius (pal());
}

void ThrowFader::setQuiet (bool shouldBeQuiet)
{
    if (quiet != shouldBeQuiet)
    {
        quiet = shouldBeQuiet;
        if (quiet && pressed)
        {
            stopTimer();
            pressed = false;
            dragged = false;
            param.end();
        }
        repaint();
    }
}

void ThrowFader::setDisplayReal (std::optional<float> realValue)
{
    displayOverride = realValue;
}

float ThrowFader::shownReal() const
{
    return ! pressed && displayOverride.has_value() ? *displayOverride : param.real();
}

float ThrowFader::shownNorm() const
{
    return ! pressed && displayOverride.has_value()
         ? juce::jlimit (0.0f, 1.0f, param.toNorm (*displayOverride))
         : param.norm();
}

void ThrowFader::refresh()
{
    const auto v = shownNorm();
    if (! juce::exactlyEqual (v, shown))
    {
        shown = v;
        repaint();
    }
}

float ThrowFader::valueAtX (float x) const
{
    const auto t = track();
    const float span = juce::jmax (1.0f, t.getWidth() - sliderHandleWidth);
    return juce::jlimit (0.0f, 1.0f, (x - (t.getX() + sliderHandleWidth * 0.5f)) / span);
}

void ThrowFader::showBubble()
{
    const auto t = track();
    const float handleX = t.getX() + sliderHandleWidth * 0.5f + juce::jlimit (0.0f, 1.0f, param.norm()) * (t.getWidth() - sliderHandleWidth);
    ui.bubble (*this, { handleX, t.getY() - 28.0f }, valueText (info, param.real()));
}

void ThrowFader::paint (juce::Graphics& g)
{
    const auto& p = pal();
    const auto t = track();
    const auto v = juce::jlimit (0.0f, 1.0f, shownNorm());
    const float trackRadius = sliderTrackRadius (p);

    box::inset (g, ui.shadows(), p, t, trackRadius, 2.0f, 5.0f);

    const float handleX = t.getX() + sliderHandleWidth * 0.5f + v * (t.getWidth() - sliderHandleWidth);
    {
        juce::Path clip;
        clip.addRoundedRectangle (t, trackRadius);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (clip);

        if (v > 0.001f)
        {
            g.setColour (quiet ? p.muteFill : p.bar[(size_t) colourLayer].set);
            g.fillRect (juce::Rectangle<float> (t.getX(), t.getY(), handleX - t.getX(), t.getHeight()));
        }
    }

    // The same handle as the A/B Morph slider (12 x 26).
    paintSliderHandle (g, p, t, handleX, quiet ? p.dim : p.ink);

    paintFocusRing (g);
}

void ThrowFader::mouseDown (const juce::MouseEvent& e)
{
    if (quiet)
        return;

    if (e.mods.isPopupMenu())
    {
        if (pressed)
        {
            stopTimer();
            pressed = false;
            dragged = false;
            param.end();
        }
        ui.openSheet (Sheet::tile, info.paramId);
        return;
    }

    if (! e.mods.isLeftButtonDown())
        return;

    if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        param.set (param.defaultNorm());
        refresh();
        showBubble();
        return;
    }

    pressed = true;
    dragged = false;
    held = false;
    start = e.position;
    lastX = e.position.x;
    curValue = param.norm();

    if (e.source.isTouch() || e.source.isPen())
    {
        startTimer (holdMs);
    }
    else if (! e.mods.isShiftDown() && (e.eventTime - lastTap).inMilliseconds() >= doubleTapMs)
    {
        const auto clickedVal = valueAtX (e.position.x);
        if (std::abs (clickedVal - curValue) > 0.005f)
        {
            curValue = clickedVal;
            param.drag (curValue);
            refresh();
        }
    }
    showBubble();
    repaint();
}

void ThrowFader::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressed || quiet)
        return;

    if (e.position.getDistanceFrom (start) > 6.0f)
        stopTimer();

    if (! dragged && std::abs (e.position.x - start.x) <= 3.0f)
        return;

    if (! dragged)
    {
        dragged = true;
        lastX = start.x;
    }
    const float span = juce::jmax (1.0f, track().getWidth() - sliderHandleWidth);
    const float dx = e.position.x - lastX;
    lastX = e.position.x;
    curValue = juce::jlimit (0.0f, 1.0f, curValue + (dx / span) * (e.mods.isShiftDown() ? 0.25f : 1.0f));
    param.drag (curValue);
    refresh();
    showBubble();
}

void ThrowFader::mouseUp (const juce::MouseEvent& e)
{
    stopTimer();
    if (! pressed)
        return;

    pressed = false;
    param.end();
    repaint();

    if (held || dragged)
        return;

    if ((e.eventTime - lastTap).inMilliseconds() < doubleTapMs)
    {
        param.set (param.defaultNorm());
        refresh();
        showBubble();
        lastTap = {};
    }
    else
    {
        lastTap = e.eventTime;
    }
}

void ThrowFader::timerCallback()
{
    stopTimer();
    if (! pressed || dragged)
        return;
    held = true;
    pressed = false;
    param.end();
    repaint();
    ui.openSheet (Sheet::tile, info.paramId);
}

void ThrowFader::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (quiet)
        return;
    const float rawDelta = ! juce::approximatelyEqual (wheel.deltaX, 0.0f) ? -wheel.deltaX : wheel.deltaY;
    if (juce::approximatelyEqual (rawDelta, 0.0f))
        return;
    const float d = wheel.isReversed ? -rawDelta : rawDelta;
    param.set (juce::jlimit (0.0f, 1.0f, param.norm() + d * 0.15f * (e.mods.isShiftDown() ? 0.25f : 1.0f)));
    refresh();
    showBubble();
}

bool ThrowFader::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;
    if (quiet)
        return false;

    float to = param.norm();
    if (key == juce::KeyPress::rightKey || key == juce::KeyPress::upKey)         to += 0.02f;
    else if (key == juce::KeyPress::leftKey || key == juce::KeyPress::downKey)   to -= 0.02f;
    else if (key == juce::KeyPress::pageUpKey)                                   to += 0.10f;
    else if (key == juce::KeyPress::pageDownKey)                                 to -= 0.10f;
    else if (key == juce::KeyPress::homeKey)                                     to = 0.0f;
    else if (key == juce::KeyPress::endKey)                                      to = 1.0f;
    else return false;

    param.set (juce::jlimit (0.0f, 1.0f, to));
    refresh();
    showBubble();
    return true;
}

//==============================================================================
Display::Display (Ui& u) : Widget (u)
{
    margin = 6.0f;
    radius = 18.0f;
    helpKey = "band";
    setTitle ("The display. Tap to switch between the scope and the blend.");
    setWantsKeyboardFocus (true);
    for (auto& l : lines)
        l.assign ((size_t) feedSamples, 0.0f);
    history.assign ((size_t) historySize, { 0.0f, 0.0f, 0.0f });
}

void Display::setView (View v)
{
    if (view != v)
    {
        view = v;
        repaint();
    }
}

void Display::update()
{
    std::array<float*, 4> dest { lines[0].data(), lines[1].data(), lines[2].data(), lines[3].data() };
    const auto written = ui.host().readScope (dest, feedSamples);

    // The samples that arrived since the last update. None while the DAW sends no sound, and
    // often none on an extra update (a tap on the screen runs one, and a big DAW block arrives
    // only every second or third update).
    // The blend gets one column for each 1/30 second of sound that arrives, whatever the DAW's
    // block size and however often the screen updates. With no sound arriving, it waits.
    const auto perColumn = juce::jmax (64, juce::roundToInt (ui.host().sampleRate() / 30.0));
    const auto arrived = haveRead ? (int) juce::jmin<juce::uint32> (written - lastWritten, (juce::uint32) (perColumn * historySize)) : 0;
    const auto fresh = juce::jmin (arrived, feedSamples);
    lastWritten = written;
    haveRead = true;

    bool newColumn = false;
    const auto addToColumn = [&] (std::array<double, 3> power, int samples)
    {
        while (samples > 0)
        {
            const auto take = juce::jmin (samples, perColumn - columnSamples);
            for (size_t k = 0; k < 3; ++k)
                columnPower[k] += power[k] * take;
            columnSamples += take;
            samples -= take;
            if (columnSamples >= perColumn)
            {
                pushColumn ({ (float) std::sqrt (columnPower[0] / columnSamples), (float) std::sqrt (columnPower[1] / columnSamples),
                              (float) std::sqrt (columnPower[2] / columnSamples) });
                columnPower = {};
                columnSamples = 0;
                newColumn = true;
            }
        }
    };

    // More arrived than the feed holds (a big DAW block, or a slow update): the part that is
    // gone is counted at the average power of the part that is here, so the blend keeps time.
    std::array<float, 3> peaks {};
    std::array<double, 3> mean {};
    for (int i = feedSamples - fresh; i < feedSamples; ++i)
        for (size_t k = 0; k < 3; ++k)
        {
            const auto s = lines[k][(size_t) i];
            mean[k] += (double) s * s;
            peaks[k] = juce::jmax (peaks[k], std::abs (s));
        }
    if (fresh > 0)
        for (auto& m : mean)
            m /= fresh;
    addToColumn (mean, arrived - fresh);

    for (int i = feedSamples - fresh; i < feedSamples; ++i)
    {
        const auto at = (size_t) i;
        addToColumn ({ (double) lines[0][at] * lines[0][at], (double) lines[1][at] * lines[1][at], (double) lines[2][at] * lines[2][at] }, 1);
    }

    // The logo's waves follow the newest sound. An update with none keeps the last peaks for
    // about 0.2 s, so a tap on the screen does not make the waves dip.
    if (fresh > 0)
    {
        newestPeaks = peaks;
        emptyUpdates = 0;
    }
    else if (++emptyUpdates > 6)
    {
        newestPeaks = {};
    }

    // Redraw while there is sound, once more when it stops, and while old sound scrolls out of the blend.
    const bool sound = peaks[0] + peaks[1] + peaks[2] > 1.0e-5f;
    if (sound || showingSound || (view == View::blend && newColumn && loudColumns > 0))
        repaint();
    showingSound = sound;
}

void Display::pushColumn (std::array<float, 3> rms)
{
    const auto loud = [] (const std::array<float, 3>& c) { return c[0] + c[1] + c[2] > 1.0e-6f; };
    if (loud (history.front()))
        --loudColumns;
    history.erase (history.begin());
    history.push_back (rms);
    if (loud (rms))
        ++loudColumns;
}

namespace
{
// A quiet sound still shows: the display squeezes loud and soft together.
float squeeze (float v) { return (v < 0.0f ? -1.0f : 1.0f) * juce::jmin (1.0f, 1.9f * std::pow (std::abs (v), 0.6f)); }
} // namespace

void Display::paint (juce::Graphics& g)
{
    const auto& p = pal();
    const auto b = box();
    box::darkScreen (g, ui.shadows(), p, p.display.bg, p.display.edge, b, radius);

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (b.reduced (1.0f), radius - 1.0f);
        g.reduceClipRegion (clip);
        view == View::scope ? paintScope (g, b) : paintBlend (g, b);
    }

    drawText (g, ui.fonts().text (12.0f), p.display.label, view == View::scope ? "Scope" : "Blend, last 8 seconds",
              { b.getX() + 14.0f, b.getY() + 8.0f, 200.0f, 15.0f }, juce::Justification::centredLeft);
    paintFocusRing (g);
}

void Display::paintScope (juce::Graphics& g, juce::Rectangle<float> b)
{
    const auto& p = pal();
    const auto mid = b.getCentreY(), amplitude = b.getHeight() * 0.5f - 6.0f;

    g.setColour (p.display.grid);
    for (int i = 1; i < 24; ++i)
        g.fillRect (b.getX() + std::round (b.getWidth() * (float) i / 24.0f), b.getY(), 1.0f, b.getHeight());

    // About 25 ms of sound, starting where the sound going out rises through zero, so a steady
    // note stands still.
    const auto rate = juce::jmax (8000.0, ui.host().sampleRate());
    const auto window = juce::jlimit (64, feedSamples - 256, (int) (rate * 0.025));
    const auto& out = lines[3];
    auto start = feedSamples - window;
    for (int i = feedSamples - window; i > 1; --i)
        if (out[(size_t) i - 1] < 0.0f && out[(size_t) i] >= 0.0f)
        {
            start = i;
            break;
        }

    const auto trace = [&] (const std::vector<float>& line)
    {
        juce::Path path;
        for (float x = 0.0f; x <= b.getWidth(); x += 3.0f)
        {
            const auto at = juce::jlimit (0, feedSamples - 1, start + (int) (x / b.getWidth() * (float) window));
            const auto y = mid - amplitude * squeeze (line[(size_t) at]);
            x <= 0.0f ? path.startNewSubPath (b.getX() + x, y) : path.lineTo (b.getX() + x, y);
        }
        return path;
    };

    const juce::PathStrokeType thick (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const juce::PathStrokeType thin (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    for (int k : { roomLayer, ampLayer, cleanLayer })
    {
        const auto& line = lines[(size_t) k];
        float loudest = 0.0f;
        for (int i = start; i < start + window; ++i)
            loudest = juce::jmax (loudest, std::abs (line[(size_t) i]));
        if (loudest < 0.002f)
            continue;
        const auto path = trace (line);
        const auto colour = p.display.layer[(size_t) k];
        if (p.display.glow)
        {
            g.setColour (colour.withAlpha (0.25f));   // the glow around each wave
            g.strokePath (path, thick);
        }
        g.setColour (colour);
        g.strokePath (path, thin);
    }

    g.setColour (p.display.out);
    g.strokePath (trace (out), juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void Display::paintBlend (juce::Graphics& g, juce::Rectangle<float> b)
{
    const auto& p = pal();
    const auto mid = b.getCentreY(), amplitude = b.getHeight() * 0.5f - 7.0f;

    // The clip level, as two red dashed lines.
    g.setColour (p.lamp);
    for (float x = b.getX(); x < b.getRight(); x += 10.0f)
    {
        g.fillRect (x, mid - amplitude, 5.0f, 1.0f);
        g.fillRect (x, mid + amplitude, 5.0f, 1.0f);
    }

    // Each column is one update, newest on the right. The three layers stack outwards from
    // the middle: Clean, then Clean and Amp, then all three.
    const auto column = b.getWidth() / (float) historySize;
    const auto heightOf = [&] (int i, int upTo)
    {
        const auto& h = history[(size_t) i];
        const auto total = h[0] + h[1] + h[2];
        if (total <= 1.0e-6f)
            return 0.0f;
        float part = 0.0f;
        for (int k = 0; k <= upTo; ++k)
            part += h[(size_t) k];
        return amplitude * squeeze (total * 1.5f) * part / total;
    };

    for (int upTo : { 2, 1, 0 })
    {
        juce::Path area;
        for (int i = 0; i < historySize; ++i)
        {
            const auto x = b.getX() + (float) i * column;
            const auto y = mid - heightOf (i, upTo);
            i == 0 ? area.startNewSubPath (x, y) : area.lineTo (x, y);
            area.lineTo (x + column, y);
        }
        for (int i = historySize - 1; i >= 0; --i)
        {
            const auto x = b.getX() + (float) i * column;
            const auto y = mid + heightOf (i, upTo);
            area.lineTo (x + column, y);
            area.lineTo (x, y);
        }
        area.closeSubPath();
        g.setColour (p.display.layer[(size_t) upTo]);
        g.fillPath (area);
    }
}

void Display::mouseUp (const juce::MouseEvent& e)
{
    // A tap switches the view. A drag across it does nothing.
    if (e.getDistanceFromDragStart() < 10)
        setView (view == View::scope ? View::blend : View::scope);
}

bool Display::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;
    if (! (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey))
        return false;
    setView (view == View::scope ? View::blend : View::scope);
    return true;
}

//==============================================================================
Segmented::Segmented (Ui& u, juce::StringArray names) : Widget (u), items (std::move (names))
{
    margin = 12.0f;
    radius = 24.0f;
    enabled.assign ((size_t) items.size(), true);
    setWantsKeyboardFocus (true);
}

void Segmented::setSelected (int index)
{
    if (selected != index)
    {
        selected = index;
        repaint();
    }
}

void Segmented::setItemEnabled (int index, bool on)
{
    enabled[(size_t) index] = on;
    repaint();
}

juce::Rectangle<float> Segmented::itemBox (int index) const
{
    const auto inner = box().reduced (4.0f);
    const auto n = (float) items.size();
    const auto w = (inner.getWidth() - 4.0f * (n - 1.0f)) / n;
    return { inner.getX() + (float) index * (w + 4.0f), inner.getY(), w, inner.getHeight() };
}

void Segmented::paint (juce::Graphics& g)
{
    const auto& p = pal();
    box::inset (g, ui.shadows(), p, box(), radius);

    for (int i = 0; i < items.size(); ++i)
    {
        const auto b = itemBox (i);
        if (i == selected)
            box::chip (g, ui.shadows(), p, b, b.getHeight() * 0.5f);
        drawText (g, ui.fonts().text (14.0f, 500), ! enabled[(size_t) i] ? p.dim : i == selected ? p.ink : p.muted,
                  items[i], b.reduced (10.0f, 0.0f), juce::Justification::centred, true);
    }
    paintFocusRing (g);
}

int Segmented::itemAt (juce::Point<float> p) const
{
    // A choice takes a touch over the whole height of the row, 48 points.
    for (int i = 0; i < items.size(); ++i)
        if (itemBox (i).expanded (2.0f, 4.0f).contains (p))
            return i;
    return -1;
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    touchStarted();
    pressedItem = e.mods.isPopupMenu() ? -1 : itemAt (e.position);
}

void Segmented::mouseDrag (const juce::MouseEvent& e)
{
    // A finger that slides to another choice, or that scrolls the sheet, is not a tap.
    if (pressedItem >= 0 && (itemAt (e.position) != pressedItem || listScrolled()))
        pressedItem = -1;
}

void Segmented::mouseUp (const juce::MouseEvent& e)
{
    const auto i = pressedItem;
    pressedItem = -1;
    if (i < 0 || listScrolled() || itemAt (e.position) != i || ! enabled[(size_t) i] || i == selected)
        return;

    selected = i;
    repaint();
    if (onChange)
        onChange (i);
}

bool Segmented::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;
    const auto step = key == juce::KeyPress::rightKey ? 1 : key == juce::KeyPress::leftKey ? -1 : 0;
    if (step == 0)
        return false;

    for (auto i = selected + step; i >= 0 && i < items.size(); i += step)
    {
        if (enabled[(size_t) i])
        {
            selected = i;
            repaint();
            if (onChange)
                onChange (i);
            break;
        }
    }
    return true;
}
//==============================================================================
SearchBox::SearchBox (Ui& u, juce::String hint) : Widget (u), placeholder (std::move (hint))
{
    setTitle (placeholder);
    radius = 22.0f;
}

SearchBox::~SearchBox()
{
    stopTyping();
}

void SearchBox::setText (const juce::String& t)
{
    if (text == t)
        return;
    text = t;
    repaint();
    if (onChange)
        onChange();
}

void SearchBox::startTyping()
{
    if (typing)
        return;
    typing = true;
    caretOn = true;
    startTimer (530);
    // Where the window takes keys (AU, the standalone app, Windows, Linux), the box takes focus.
    // Elsewhere the host's key monitor brings the keys here.
    setWantsKeyboardFocus (true);
    grabKeyboardFocus();
    juce::Desktop::getInstance().addGlobalMouseListener (&outside);
    ui.host().keysForTyping (this);
    repaint();
}

void SearchBox::stopTyping()
{
    if (! typing)
        return;
    typing = false;
    stopTimer();
    juce::Desktop::getInstance().removeGlobalMouseListener (&outside);
    ui.host().keysForTyping (nullptr);
    if (hasKeyboardFocus (false))
        giveAwayKeyboardFocus();
    setWantsKeyboardFocus (false);
    repaint();
}

void SearchBox::timerCallback()
{
    caretOn = ! caretOn;
    repaint();
}

void SearchBox::globalMouseDown (const juce::MouseEvent& e)
{
    // A tap anywhere but on the box stops the typing, so the keys go back to the DAW.
    const auto local = e.getEventRelativeTo (this).position;
    if (! touchArea().contains (local))
        stopTyping();
}

void SearchBox::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        startTyping();
}

void SearchBox::focusLost (FocusChangeType)
{
    // Focus that leaves the box, not to the window itself, stops the typing.
    if (typing && juce::Component::getCurrentlyFocusedComponent() != nullptr)
        stopTyping();
}

bool SearchBox::keyPressed (const juce::KeyPress& key)
{
    return typing && type (key);
}

bool SearchBox::type (const juce::KeyPress& key)
{
    if (! typing)
        return false;

    if (key == juce::KeyPress::returnKey)
    {
        auto cb = onReturn;
        stopTyping();
        if (cb)
            cb();
        return true;
    }
    if (key == juce::KeyPress::escapeKey)
    {
        auto cb = onEscape;
        stopTyping();
        if (cb)
            cb();
        return true;
    }
    if (key.isKeyCode (juce::KeyPress::tabKey))
    {
        stopTyping();
        return true;
    }
    if (key == juce::KeyPress::backspaceKey)
    {
        setText (text.dropLastCharacters (1));
        return true;
    }
    if (key.getModifiers().isCommandDown() && (key.getKeyCode() == 'V' || key.getKeyCode() == 'v'))
    {
        setText (text + juce::SystemClipboard::getTextFromClipboard().upToFirstOccurrenceOf ("\n", false, false).substring (0, 64));
        return true;
    }
    if (key.getModifiers().isCommandDown() && (key.getKeyCode() == 'A' || key.getKeyCode() == 'a'))
    {
        setText ({});   // a fresh search
        return true;
    }
    const auto c = key.getTextCharacter();
    if (c >= ' ' && ! key.getModifiers().isCommandDown() && ! key.getModifiers().isCtrlDown() && text.length() < 64)
    {
        setText (text + juce::String::charToString (c));
        return true;
    }
    return false;
}

void SearchBox::paint (juce::Graphics& g)
{
    const auto& p = pal();
    const auto b = box();
    box::inset (g, ui.shadows(), p, b, radius);

    const auto font = ui.fonts().text (14.0f);
    const auto area = b.reduced (18.0f, 0.0f);
    const bool empty = text.isEmpty();
    drawText (g, font, empty ? p.muted : p.ink, empty ? placeholder : text, area, juce::Justification::centredLeft, true);

    if (typing && caretOn)
    {
        const auto x = area.getX() + (empty ? 0.0f : juce::jmin (area.getWidth(), textWidth (font, text) + 1.0f));
        g.setColour (p.ink);
        g.fillRect (juce::Rectangle<float> (x, b.getCentreY() - 9.0f, 1.5f, 18.0f));
    }
    // No focus ring: the caret shows the box is in use, as in the mockup (outline: none). A ring
    // also fell outside the list it sits in and was cut off on the left (Michael, in Bitwig).
}
} // namespace splitmix::ui
