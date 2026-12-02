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
    auto outer = shape.expanded (margin);
    outer.setBottom (shape.getBottom() + juce::jmax (margin, below));
    setBounds (outer.getSmallestIntegerContainer());
    repaint();
}

bool Widget::hitTest (int x, int y)
{
    return touchArea().contains ((float) x, (float) y);
}

void Widget::touchStarted()
{
    if (const auto* list = findParentComponentOfClass<juce::Viewport>())
        listPlaceAtTouch = list->getViewPosition();
}

bool Widget::listScrolled() const
{
    const auto* list = findParentComponentOfClass<juce::Viewport>();
    if (list == nullptr)
        return false;
    return list->isCurrentlyScrollingOnDrag() || list->getViewPosition().getDistanceFrom (listPlaceAtTouch) > 2;
}

void Widget::paintFocusRing (juce::Graphics& g) const
{
    if (! hasKeyboardFocus (false))
        return;
    g.setColour (ui.pal().roomLine);
    g.drawRoundedRectangle (box().expanded (4.0f), radius + 4.0f, 2.0f);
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
                onClick();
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

void Button::mouseUp (const juce::MouseEvent&)
{
    if (! down)
        return;
    down = false;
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
    if (onClick)
        onClick();
    return true;
}

namespace look
{
void raisedText (juce::Graphics& g, Ui& ui, const Button& b, const juce::String& text, const juce::Font& font, juce::Colour colour)
{
    box::raised (g, ui.shadows(), ui.pal(), b.box(), b.radius, b.isDown());
    drawText (g, font, colour, text, b.box(), juce::Justification::centred, true);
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
void drawControlIcon (juce::Graphics& g, juce::Rectangle<float> b, const Control& c, float norm, int choice, juce::Colour colour)
{
    const juce::String pid (c.paramId);
    if (pid == id::input)             icons::input (g, b, norm, colour);
    else if (pid == id::output)       icons::output (g, b, norm, colour);
    else if (pid == id::ampLowCut)    icons::lowCut (g, b, norm, colour);
    else if (pid == id::ampDrive)     icons::drive (g, b, norm, colour);
    else if (pid == id::ampCab)       icons::cab (g, b, choice, colour);
    else if (pid == id::roomSize)     icons::decay (g, b, norm, colour);
    else if (pid == id::roomDistance) icons::distance (g, b, norm, colour);
    else                              icons::tilt (g, b, norm, colour);
}

Tile::Tile (Ui& u, const juce::String& paramId, float icon, int layer)
    : Widget (u), info (control (paramId)), param (u.state(), paramId), iconSize (icon), colourLayer (layer)
{
    margin = 32.0f;
    below = 46.0f;
    helpKey = info.help;
    setTitle (info.longLabel);   // the name a screen reader says
    setWantsKeyboardFocus (true);
}

juce::String Tile::text() const { return valueText (info, param.real()); }

void Tile::refresh()
{
    const auto v = param.norm();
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

void Tile::paint (juce::Graphics& g)
{
    const auto& p = ui.pal();
    const auto b = box();
    box::tile (g, ui.shadows(), p, b, radius, pressed);

    const auto colour = quiet ? p.dim : colourLayer < 0 ? p.ink : p.layer (colourLayer);
    drawControlIcon (g, b.withSizeKeepingCentre (iconSize, iconSize), info, param.norm(), param.index(), colour);

    const juce::Rectangle<float> name (b.getX() - margin, b.getBottom() + 7.0f, b.getWidth() + 2.0f * margin, 17.5f);
    drawText (g, ui.fonts().text (14.0f, 500), quiet ? p.dim : p.ink, info.label, name);
    drawText (g, ui.fonts().text (12.0f), quiet ? p.dim : p.muted, text(), name.translated (0.0f, 18.5f).withHeight (15.0f));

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
    ui.bubble (*this, { box().getCentreX(), box().getY() - 26.0f }, text());
}

void Tile::openSheet()
{
    ui.openSheet (info.kind == Control::Kind::cab ? Sheet::cabinet : Sheet::tile, info.paramId);
}

void Tile::mouseDown (const juce::MouseEvent& e)
{
    if (quiet)
        return;

    if (e.mods.isPopupMenu())
    {
        openSheet();
        return;
    }

    pressed = true;
    moved = false;
    held = false;
    start = e.position;
    startValue = dragValue();
    startTimer (holdMs);
    showBubble();
    repaint();
}

void Tile::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressed)
        return;

    const auto dy = start.y - e.position.y;
    if (e.position.getDistanceFrom (start) > 6.0f)
        stopTimer();   // the finger moved: this is not a press and hold
    if (std::abs (dy) > 3.0f)
        moved = true;

    if (moved)
    {
        setDragValue (startValue + dy / 220.0f * (e.mods.isShiftDown() ? 0.25f : 1.0f), true);
        showBubble();
    }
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

void Tile::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (quiet || juce::approximatelyEqual (wheel.deltaY, 0.0f))
        return;

    if (info.kind == Control::Kind::cab)
    {
        // One step per notch. A smooth wheel or a trackpad sends many small moves: add them up.
        wheelSum += wheel.deltaY;
        if (std::abs (wheelSum) < 0.08f)
            return;
        setDragValue (dragValue() + (wheelSum > 0.0f ? 1.0f : -1.0f) / 3.0f, false);
        wheelSum = 0.0f;
    }
    else
    {
        setDragValue (dragValue() + wheel.deltaY * 0.3f, false);
    }
    showBubble();
}

bool Tile::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;
    if (quiet)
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
Meter::Meter (Ui& u) : Widget (u)
{
    margin = 14.0f;
    below = 28.0f;
    radius = 14.0f;
    setWantsKeyboardFocus (true);
}

void Meter::push (float left, float right, int numChannels)
{
    const float peaks[2] { left, right };
    bool changed = numChannels != channels;
    channels = juce::jlimit (1, 2, numChannels);

    float loudest = -100.0f;
    for (int ch = 0; ch < channels; ++ch)
    {
        const auto now = juce::Decibels::gainToDecibels (peaks[ch], -100.0f);
        const auto next = juce::jmax (now, db[(size_t) ch] - 0.9f, -100.0f);   // falls about 27 dB a second
        changed = changed || std::abs (next - db[(size_t) ch]) > 0.05f;
        db[(size_t) ch] = next;
        loudest = juce::jmax (loudest, now);

        if (peaks[ch] > 1.0f && ! clipped)
        {
            clipped = true;
            changed = true;
        }
    }

    // The number holds each peak for a moment, so it can be read.
    if (loudest >= held)
    {
        held = loudest;
        holdTicks = 22;
    }
    else if (--holdTicks < 0)
    {
        held = juce::jmax (loudest, held - 1.5f);
    }

    const auto text = decibelText (held);
    if (text != reading)
    {
        reading = text;
        changed = true;
    }

    if (changed)
        repaint();
}

void Meter::clearClip()
{
    if (clipped)
    {
        clipped = false;
        repaint();
    }
}

void Meter::mouseUp (const juce::MouseEvent&) { clearClip(); }

bool Meter::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;
    if (! (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey))
        return false;
    clearClip();
    return true;
}

void Meter::paint (juce::Graphics& g)
{
    const auto& p = ui.pal();
    const auto b = box();

    // The clip light.
    const juce::Rectangle<float> lamp (b.getCentreX() - 7.0f, b.getY(), 14.0f, 14.0f);
    if (clipped)
    {
        ui.shadows().drawOuter (g, lamp, 7.0f, { { 0.0f, 0.0f, 9.0f, p.lamp } });
        g.setColour (p.lamp);
        g.fillEllipse (lamp);
    }
    else
    {
        box::inset (g, ui.shadows(), p, lamp, 7.0f, 1.5f, 3.0f);
    }

    // One groove per channel.
    const auto top = b.getY() + 21.0f;
    const auto height = b.getBottom() - top;
    const auto total = (float) channels * 9.0f + (float) (channels - 1) * 5.0f;
    const auto full = p.bar[cleanLayer].bottom;

    for (int ch = 0; ch < channels; ++ch)
    {
        const juce::Rectangle<float> groove (b.getCentreX() - total * 0.5f + (float) ch * 14.0f, top, 9.0f, height);
        box::inset (g, ui.shadows(), p, groove, 5.0f, 2.0f, 4.0f);

        // The scale runs from -60 dB at the bottom to +6 dB at the top.
        const auto h = juce::jlimit (0.0f, 1.0f, (db[(size_t) ch] + 60.0f) / 66.0f);
        if (h <= 0.0f)
            continue;

        juce::Path shape;
        shape.addRoundedRectangle (groove, 5.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);

        juce::ColourGradient fill (full, groove.getX(), groove.getBottom(), p.amp, groove.getX(), groove.getY(), false);
        fill.addColour (0.74, full);
        fill.addColour (0.93, p.amp);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (groove.withTop (groove.getBottom() - h * height), 4.0f);
    }

    drawText (g, ui.fonts().text (12.0f, clipped ? 600 : 400), clipped ? p.red : p.muted, reading,
              { b.getX() - margin, b.getBottom() + 8.0f, b.getWidth() + 2.0f * margin, 15.0f });

    paintFocusRing (g);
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
    const auto& p = ui.pal();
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
} // namespace splitmix::ui
