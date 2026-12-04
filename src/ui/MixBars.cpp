#include "MixBars.h"

#include "../Parameters.h"

namespace splitmix::ui
{
namespace id = splitmix::params::id;

namespace
{
const char* const layerNames[] { "Clean", "Amp", "Room" };
const char* const barHelp[] { "bar_clean", "bar_amp", "bar_room" };
}

//==============================================================================
MixBar::MixBar (Ui& u, MixBars& g, int k) : Widget (u), group (g), layer (k)
{
    margin = 32.0f;
    radius = 24.0f;
    onMixScreen = true;
    helpKey = barHelp[k];
    setTitle (juce::String (layerNames[k]) + " level");   // the name a screen reader says
    setWantsKeyboardFocus (true);
}

juce::Rectangle<float> MixBar::track() const
{
    const auto b = box();
    return { b.getX() + 10.0f, b.getY() + 74.0f, b.getWidth() - 20.0f, b.getHeight() - 84.0f };
}

bool MixBar::hitTest (int x, int y)
{
    // The track, plus 12 points above it and the tile's edge below it.
    const auto b = box();
    return b.withTop (b.getY() + 62.0f).contains ((float) x, (float) y);
}

void MixBar::paint (juce::Graphics& g)
{
    const auto& p = pal();
    const auto b = box();
    const auto& colours = p.bar[(size_t) layer];
    const auto v = juce::jlimit (0.0f, 1.0f, level);
    const auto t = track();

    if (p.screen())
    {
        // On the Mix panel's screen: a dark key and a darker track, each with the screen's edge color.
        g.setColour (p.edge);
        g.fillRoundedRectangle (b, radius);
        g.setColour (p.barKey);
        g.fillRoundedRectangle (b.reduced (1.0f), radius - 1.0f);
        g.setColour (p.edge);
        g.fillRoundedRectangle (t, 16.0f);
        g.setColour (p.barTrack);
        g.fillRoundedRectangle (t.reduced (1.0f), 15.0f);
    }
    else
    {
        box::tile (g, ui.shadows(), p, b, radius, pressed);
        box::inset (g, ui.shadows(), p, t, 16.0f, 3.0f, 7.0f);
    }

    {
        juce::Path clip;
        clip.addRoundedRectangle (t, 16.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (clip);

        // A tick at each quarter, on the right edge.
        g.setColour (p.tick);
        for (int q = 1; q <= 4; ++q)
            g.fillRect (juce::Rectangle<float> (t.getRight() - 10.0f, t.getBottom() - (float) q * 0.25f * t.getHeight(), 10.0f, 2.0f));

        const auto h = (look == Look::off ? juce::jmax (v, 0.04f) : v) * t.getHeight();
        const auto fill = t.withTop (t.getBottom() - h);

        if (look == Look::off)
        {
            // Switched off: no fill, only a dashed outline at the level.
            juce::Path outline, dashes;
            outline.addRoundedRectangle (fill.reduced (1.0f), 13.0f);
            const float lengths[] { 4.0f, 4.0f };
            juce::PathStrokeType (2.0f).createDashedStroke (dashes, outline, lengths, 2);
            g.setColour (p.offline);
            g.fillPath (dashes);
        }
        else if (h > 0.0f)
        {
            // The pale part: the level you set. Gray while the layer is silent in the mix.
            g.setColour (look == Look::muted ? p.muteFill : colours.set);
            g.fillRoundedRectangle (fill, 14.0f);

            juce::Path fillShape;
            fillShape.addRoundedRectangle (fill, 14.0f);
            juce::Graphics::ScopedSaveState inFill (g);
            g.reduceClipRegion (fillShape);

            // The bright part: the layer's sound right now, as a share of the level.
            const auto lit = fill.withTop (fill.getBottom() - juce::jlimit (0.0f, 1.0f, live) * fill.getHeight());
            if (look == Look::playing && lit.getHeight() > 0.5f)
            {
                if (p.screen())
                {
                    // It glows into the pale part above it, 14 points: a plain fade. (A blurred
                    // picture would be a new one for every height, 30 times a second.)
                    const juce::Rectangle<float> halo (lit.getX(), lit.getY() - 14.0f, lit.getWidth(), 14.0f);
                    g.setGradientFill ({ colours.bottom.withAlpha (0.55f), halo.getX(), halo.getBottom(),
                                         colours.bottom.withAlpha (0.0f), halo.getX(), halo.getY(), false });
                    g.fillRect (halo);
                }
                g.setGradientFill ({ colours.bottom, lit.getX(), lit.getBottom(), colours.top, lit.getX(), lit.getY(), false });
                g.fillRect (lit);
            }

            // The Screen style's bar is in pieces, like a row of lamps: 6 lit, 2 dark.
            if (p.screen())
            {
                g.setColour (p.segmentGap);
                for (auto y = fill.getBottom() - 8.0f; y > fill.getY() - 2.0f; y -= 8.0f)
                    g.fillRect (fill.getX(), y, fill.getWidth(), 2.0f);
            }

            g.setColour (colours.line);
            g.fillRoundedRectangle ({ fill.getX() + 10.0f, fill.getY() + 6.0f, fill.getWidth() - 20.0f, 3.0f }, 1.5f);
        }
    }

    // A muted, soloed-out or bypassed bar's icon is the gray of the value under it. (Until 2026-12-04
    // it was the bar's dark tint, which could hardly be seen on the Mix screen.)
    const auto iconColour = look == Look::off ? p.dim : look == Look::muted ? p.muted : p.layer (layer);
    const juce::Rectangle<float> iconBox (b.getCentreX() - 26.0f, b.getY() + 10.0f, 52.0f, 52.0f);
    if (layer == cleanLayer)      icons::clean (g, iconBox, v, iconColour);
    else if (layer == ampLayer)   icons::amp (g, iconBox, v, iconColour);
    else                          icons::room (g, iconBox, v, iconColour);

    paintFocusRing (g);
}

void MixBar::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        ui.openSheet (Sheet::layer, juce::String (layer));
        return;
    }
    group.down (e.source.getIndex(), layer, e.getEventRelativeTo (getParentComponent()).position);
}

void MixBar::mouseDrag (const juce::MouseEvent& e) { group.move (e.source.getIndex(), e.getEventRelativeTo (getParentComponent()).position); }
void MixBar::mouseUp (const juce::MouseEvent& e)   { group.up (e.source.getIndex()); }

void MixBar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (! juce::approximatelyEqual (wheel.deltaY, 0.0f))
        group.step (layer, wheel.deltaY * 0.3f);
}

bool MixBar::keyPressed (const juce::KeyPress& key)
{
    if (ui.keyGoesToHelp (*this, key))
        return true;

    auto& params = ui.params();
    const auto k = (size_t) layer;

    if (key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey)        group.step (layer, 0.02f);
    else if (key == juce::KeyPress::downKey || key == juce::KeyPress::leftKey)  group.step (layer, -0.02f);
    else if (key == juce::KeyPress::pageUpKey)                                  group.step (layer, 0.1f);
    else if (key == juce::KeyPress::pageDownKey)                                group.step (layer, -0.1f);
    else if (key == juce::KeyPress::homeKey)                                    group.step (layer, -1.0f);
    else if (key == juce::KeyPress::endKey)                                     group.step (layer, 1.0f);
    else if (key.getTextCharacter() == 'm' || key.getTextCharacter() == 'M')    params.mute[k].toggle();
    else if (key.getTextCharacter() == 's' || key.getTextCharacter() == 'S')    params.solo[k].toggle();
    else return false;

    group.refresh();
    return true;
}

//==============================================================================
MixBars::MixBars (Ui& u)
    : ui (u),
      level { Param (u.state(), id::cleanLevel), Param (u.state(), id::ampLevel), Param (u.state(), id::roomLevel) }
{
    for (int k = 0; k < 3; ++k)
    {
        const auto i = (size_t) k;
        bars[i] = std::make_unique<MixBar> (ui, *this, k);

        // The name under the bar is a button: it opens the sheet for that layer.
        names[i] = std::make_unique<Button> (ui);
        names[i]->onMixScreen = true;
        names[i]->radius = 12.0f;
        names[i]->helpKey = "lab";
        names[i]->setSlop (0.0f, 3.0f);
        names[i]->setTitle (juce::String (layerNames[k]) + ": steps, pan, width and reset");
        names[i]->onClick = [this, k] { ui.openSheet (Sheet::layer, juce::String (k)); };
        names[i]->onPaint = [this, k] (juce::Graphics& g, const Button& b)
        {
            const auto& p = b.pal();
            auto& params = ui.params();
            const auto area = b.box();
            const auto font = ui.fonts().text (14.0f, 500);

            // With the user's own plugin in its slot, the name is the plugin's, cut short with dots
            // (phase 4, Michael's choice). The panel title stays Amp or Room, as the DAW's names do.
            juce::String name (layerNames[k]);
            if (k != cleanLayer && params.slots != nullptr)
                if (const auto info = params.slots->getSlotInfo (k);
                    info.source == Source::plugin && info.status == host::Slots::Status::playing && info.name.isNotEmpty())
                    name = info.name;

            // The name with a small arrow, then the value under it (in a value window in the Screen style).
            const auto w = juce::jmin (80.0f, textWidth (font, name));
            const auto left = area.getCentreX() - (w + 4.0f + 10.0f) * 0.5f;
            const auto top = area.getY() + 1.75f;
            drawText (g, font, p.ink, name, { left, top, w + 1.0f, 17.5f }, juce::Justification::centredLeft, true);
            icons::line (g, { left + w + 4.0f, top + 3.75f, 10.0f, 10.0f }, icons::Line::down, p.muted);

            const bool off = ! params.panelOn (k);
            const bool silent = params.bypass.on() || ! params.audible (k);
            auto value = percentText (params.level[(size_t) k].norm());
            const auto pan = params.pan[(size_t) k].real();
            if (juce::roundToInt (pan) != 0)
                value << ", " << valueText (control (id::cleanPan), pan);
            drawValue (g, p, ui.fonts(), off ? juce::String ("Off") : value, { area.getX() - 10.0f, area.getY() + 25.3f, area.getWidth() + 20.0f, 15.0f },
                       k, off ? ValueTone::strong : silent ? ValueTone::quiet : ValueTone::normal);
        };

        const auto toggleButton = [this, k] (bool isSolo)
        {
            auto b = std::make_unique<Button> (ui);
            b->onMixScreen = true;
            b->radius = 22.0f;
            b->helpKey = isSolo ? "solo" : "mute";
            b->setTitle (juce::String (isSolo ? "Solo " : "Mute ") + layerNames[k]);
            b->onClick = [this, k, isSolo]
            {
                auto& params = ui.params();
                (isSolo ? params.solo : params.mute)[(size_t) k].toggle();
                refresh();
            };
            b->onPaint = [this, k, isSolo] (juce::Graphics& g, const Button& self)
            {
                const auto& p = self.pal();
                auto& params = ui.params();
                const auto font = ui.fonts().text (14.0f, 600);
                const juce::String text (isSolo ? "S" : "M");
                const bool on = (isSolo ? params.solo : params.mute)[(size_t) k].on();
                if (! on)
                    look::raisedText (g, ui, self, text, font, p.muted);
                else if (isSolo)
                    look::filledText (g, ui, self, text, font, p.solo, juce::Colour (0xff2A2C34));
                else
                    look::filledText (g, ui, self, text, font, p.ink, p.bg);
            };
            return b;
        };
        mutes[i] = toggleButton (false);
        solos[i] = toggleButton (true);
    }
}

void MixBars::addTo (juce::Component& parent)
{
    for (size_t k = 0; k < 3; ++k)
    {
        parent.addAndMakeVisible (*bars[k]);
        parent.addAndMakeVisible (*names[k]);
        parent.addAndMakeVisible (*mutes[k]);
        parent.addAndMakeVisible (*solos[k]);
    }
}

void MixBars::layout()
{
    for (int k = 0; k < 3; ++k)
    {
        const auto i = (size_t) k;
        const auto x = 506.0f + 100.0f * (float) k;
        bars[i]->place ({ x + 3.0f, 229.0f, 92.0f, 386.0f });
        names[i]->place ({ x, 619.0f, 98.0f, 44.0f });
        // M and S sit 4 points apart, so a pair reads as one; the pairs are 8 apart.
        mutes[i]->place ({ x + 3.0f, 667.0f, 44.0f, 44.0f });
        solos[i]->place ({ x + 51.0f, 667.0f, 44.0f, 44.0f });
    }
}

void MixBars::refresh()
{
    auto& params = ui.params();
    const bool bypassed = params.bypass.on();

    for (int k = 0; k < 3; ++k)
    {
        const auto i = (size_t) k;
        const auto v = level[i].norm();
        const auto look = ! params.panelOn (k)                       ? MixBar::Look::off
                        : (bypassed || ! params.audible (k))         ? MixBar::Look::muted
                                                                     : MixBar::Look::playing;
        auto& bar = *bars[i];
        if (! juce::exactlyEqual (bar.level, v) || bar.look != look)
        {
            bar.level = v;
            bar.look = look;
            bar.repaint();
        }
    }

    // The names and the buttons are small. Redraw them when anything they show has changed.
    juce::String now;
    for (size_t k = 0; k < 3; ++k)
        now << level[k].norm() << "|" << params.pan[k].real() << "|" << (int) params.mute[k].on() << (int) params.solo[k].on() << (int) params.panelOn ((int) k)
            << (int) params.audible ((int) k);
    now << (int) bypassed << "|" << (params.slots != nullptr ? params.slots->getSlotChangeCount() : 0);
    static const juce::Identifier shownKey ("shown");
    for (size_t k = 0; k < 3; ++k)
    {
        if (names[k]->getProperties()[shownKey].toString() != now)
        {
            names[k]->getProperties().set (shownKey, now);
            names[k]->repaint();
            mutes[k]->repaint();
            solos[k]->repaint();
        }
    }
}

void MixBars::setLive (std::array<float, 3> peaks)
{
    auto& params = ui.params();
    for (int k = 0; k < 3; ++k)
    {
        const auto i = (size_t) k;
        // Like a meter: up at once, down about 27 dB a second.
        const auto now = juce::Decibels::gainToDecibels (peaks[i], -100.0f);
        liveDb[i] = juce::jmax (now, liveDb[i] - 0.9f, -100.0f);

        // Nothing while the layer is silent in the mix: muted, soloed out, off or bypassed.
        const bool heard = params.panelOn (k) && params.audible (k) && ! params.bypass.on();
        const auto v = heard ? juce::jlimit (0.0f, 1.0f, (liveDb[i] + 60.0f) / 60.0f) : 0.0f;

        auto& bar = *bars[i];
        if (std::abs (v - bar.live) > 0.004f)
        {
            bar.live = v;
            bar.repaint (bar.track().expanded (16.0f).getSmallestIntegerContainer());   // the track, and the glow
        }
    }
}

//==============================================================================
float MixBars::valueAt (int bar, float y) const
{
    const auto& b = *bars[(size_t) bar];
    const auto t = b.track() + b.getPosition().toFloat();
    return juce::jlimit (0.0f, 1.0f, 1.0f - (y - t.getY()) / t.getHeight());
}

int MixBars::barAt (float x) const
{
    int best = 0;
    float bestDistance = 1.0e9f;
    for (int k = 0; k < 3; ++k)
    {
        const auto d = std::abs (x - bars[(size_t) k]->getShape().getCentreX());
        if (d < bestDistance)
        {
            bestDistance = d;
            best = k;
        }
    }
    return best;
}

void MixBars::setLevel (int bar, float v, bool asGesture)
{
    auto& p = level[(size_t) bar];
    asGesture ? p.drag (v) : p.set (v);
}

MixBars::Touch* MixBars::touchOf (int finger)
{
    for (auto& t : touches)
        if (t.finger == finger)
            return &t;
    return nullptr;
}

// A bar looks pressed while a finger is on it.
void MixBars::showPressed()
{
    for (int k = 0; k < 3; ++k)
    {
        bool held = false;
        for (const auto& t : touches)
            held = held || (t.finger >= 0 && t.last == k);

        auto& b = *bars[(size_t) k];
        if (b.pressed != held)
        {
            b.pressed = held;
            b.repaint();
        }
    }
}

void MixBars::showBubble (int bar)
{
    auto& b = *bars[(size_t) bar];
    ui.bubble (b, { b.box().getCentreX(), b.box().getY() - 20.0f }, percentText (level[(size_t) bar].norm()));
}

void MixBars::step (int bar, float by)
{
    setLevel (bar, level[(size_t) bar].norm() + by, false);
    refresh();
    showBubble (bar);
}

void MixBars::down (int finger, int bar, juce::Point<float> pos)
{
    // The same finger number again with no lift in between (JUCE gives the mouse and the first
    // finger the same number): finish the old touch first, so its DAW gestures end.
    if (touchOf (finger) != nullptr)
        up (finger);

    auto* t = touchOf (-1);   // a free slot
    if (t == nullptr)
        return;               // more fingers than slots: this one does nothing

    *t = {};
    t->finger = finger;
    t->first = t->last = bar;
    t->barsSet = 1u << bar;
    t->start = pos;
    t->lastValue = valueAt (bar, pos.y);

    setLevel (bar, t->lastValue, true);
    showPressed();
    refresh();
    showBubble (bar);
}

void MixBars::move (int finger, juce::Point<float> pos)
{
    auto* t = touchOf (finger);
    if (t == nullptr || finger < 0)
        return;

    const auto d = pos - t->start;
    if (t->mode == Mode::undecided && pos.getDistanceFrom (t->start) >= decideDistance)
        t->mode = std::abs (d.x) > std::abs (d.y) ? Mode::sweep : Mode::oneBar;

    const auto bar = t->mode == Mode::sweep ? barAt (pos.x) : t->first;
    const auto v = valueAt (bar, pos.y);

    // A fast sweep can jump over the middle bar. Give it the value in between.
    if (t->mode == Mode::sweep && std::abs (bar - t->last) == 2)
    {
        const auto middle = (bar + t->last) / 2;
        setLevel (middle, (v + t->lastValue) * 0.5f, true);
        t->barsSet |= 1u << middle;
        showBubble (middle);
    }

    setLevel (bar, v, true);
    t->barsSet |= 1u << bar;
    showBubble (bar);
    t->last = bar;
    t->lastValue = v;
    showPressed();
    refresh();
}

void MixBars::up (int finger)
{
    auto* t = touchOf (finger);
    if (t == nullptr || finger < 0)
        return;

    const auto released = t->barsSet;
    *t = {};

    // End the DAW gesture of each bar this finger set, unless another finger still holds it.
    unsigned stillHeld = 0;
    for (const auto& other : touches)
        if (other.finger >= 0)
            stillHeld |= other.barsSet;

    for (int k = 0; k < 3; ++k)
        if ((released & (1u << k)) != 0 && (stillHeld & (1u << k)) == 0)
            level[(size_t) k].end();

    showPressed();
}
} // namespace splitmix::ui
