#include "Sheets.h"

#include "Devices.h"
#include "LocalSettings.h"
#include "../Parameters.h"
#include "../host/PluginList.h"

namespace splitmix::ui
{
namespace id = splitmix::params::id;

namespace
{
const char* const layerNames[] { "Clean", "Amp", "Room" };
const char* const levelIds[] { id::cleanLevel, id::ampLevel, id::roomLevel };
const char* const panIds[]   { id::cleanPan,   id::ampPan,   id::roomPan };
const char* const widthIds[] { id::cleanWidth, id::ampWidth, id::roomWidth };

struct Sound { const char* name; const char* note; };

// Working names, as in the mockup. The final sounds come later.
const Sound ampSounds[] {
    { "Tweed combo", "Warm, breaks up early" }, { "Black panel clean", "Bright, with lots of headroom" },
    { "British crunch", "Mid-heavy rock crunch" }, { "Chime top boost", "Jangly, with a sharp edge" },
    { "High gain stack", "Thick and heavy" }, { "Bass tube head", "Round low end for bass synths" } };
const Sound roomSounds[] {
    { "Small studio", "Tight and close" }, { "Wood room", "Warm, medium size" }, { "Tiled room", "Bright and hard" },
    { "Garage", "Boxy and raw" }, { "Large hall", "Long and wide" }, { "Stairwell", "Tall, ringing echo" } };
const char* const cabNotes[] {
    "No cabinet. For an amp sound that already has one.", "One speaker. Tight and focused.",
    "Two speakers. Balanced.", "Four speakers. Big and deep." };

const juce::String minusSign = juce::String::fromUTF8 ("\xe2\x88\x92");

// The mockup's places are measured on the whole screen. A page starts at the sheet's corner,
// and a body at its own corner.
juce::Rectangle<float> inPage (float x, float y, float w, float h) { return { x - 180.0f, y - 62.0f, w, h }; }
juce::Rectangle<float> inBody (float x, float y, float w, float h) { return { x - 198.0f, y - 130.0f, w, h }; }

void drawCheck (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour c)
{
    juce::Path p;
    p.startNewSubPath (area.getCentreX() - 6.0f, area.getCentreY() + 0.5f);
    p.lineTo (area.getCentreX() - 2.0f, area.getCentreY() + 4.5f);
    p.lineTo (area.getCentreX() + 6.0f, area.getCentreY() - 4.5f);
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// A row's text: a name, and a small gray line under it. The row is at least 46 tall and the
// text sits in its middle. Returns the row's height.
float drawRowText (juce::Graphics* g, Ui& ui, float x, float y, const juce::String& name, const juce::String& sub,
                   float subWidth, juce::Colour subColour, int subWeight = 400)
{
    const auto subFont = ui.fonts().text (12.0f, subWeight);
    const auto subHeight = sub.isEmpty() ? 0.0f : drawParagraph (nullptr, subFont, subColour, sub, { 0.0f, 0.0f, subWidth, 100.0f }, 15.0f);
    const auto content = 17.5f + subHeight;
    const auto row = juce::jmax (46.0f, content);
    if (g != nullptr)
    {
        const auto top = y + (row - content) * 0.5f;
        drawText (*g, ui.fonts().text (14.0f, 500), ui.pal().ink, name, { x, top, subWidth, 17.5f }, juce::Justification::centredLeft, true);
        if (sub.isNotEmpty())
            drawParagraph (g, subFont, subColour, sub, { x, top + 17.5f, subWidth, subHeight }, 15.0f);
    }
    return row;
}
} // namespace

//==============================================================================
// The part of a sheet that scrolls when its content is taller than the sheet.
class Body final : public juce::Component
{
public:
    explicit Body (Ui& u) : ui (u), inner (*this), view (*this)
    {
        view.setViewedComponent (&inner, false);
        view.setScrollBarsShown (true, false);
        view.setScrollBarThickness (8);
        addAndMakeVisible (view);
    }

    juce::Component& content() noexcept { return inner; }
    std::function<void (juce::Graphics&)> onPaint;

    void setContentHeight (float h)
    {
        contentHeight = h;
        resized();
    }

    int getScrollY() const { return view.getViewPositionY(); }
    void setScrollY (int y) { view.setViewPosition (0, y); }

    void resized() override
    {
        view.setBounds (getLocalBounds());
        inner.setSize (getWidth(), juce::jmax (getHeight(), juce::roundToInt (std::ceil (contentHeight))));
    }

    void refresh()
    {
        const auto thumb = ui.pal().muted.withAlpha (0.45f);
        auto& bar = view.getVerticalScrollBar();
        if (bar.findColour (juce::ScrollBar::thumbColourId) != thumb)
            bar.setColour (juce::ScrollBar::thumbColourId, thumb);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        // When more is below, the bottom edge fades out.
        if (view.getViewPositionY() + view.getHeight() < inner.getHeight() - 2)
        {
            const auto b = getLocalBounds().toFloat();
            const auto sheet = ui.pal().sheet;
            g.setGradientFill ({ sheet.withAlpha (0.0f), 0.0f, b.getBottom() - 34.0f, sheet, 0.0f, b.getBottom(), false });
            g.fillRect (b.withTop (b.getBottom() - 34.0f).withTrimmedRight (10.0f));
        }
    }

private:
    struct Inner final : juce::Component
    {
        explicit Inner (Body& o) : owner (o) {}
        void paint (juce::Graphics& g) override { if (owner.onPaint) owner.onPaint (g); }
        Body& owner;
    };

    // Remembers when the list last moved, so a touch that lands while it still glides after a
    // flick only stops it (Widget::touchStarted).
    struct View final : juce::Viewport, GlidingList
    {
        explicit View (Body& o) : owner (o) {}
        void visibleAreaChanged (const juce::Rectangle<int>& area) override
        {
            if (area.getPosition() != lastPlace)
            {
                if (seen)
                    lastMove = juce::Time::getMillisecondCounter();
                lastPlace = area.getPosition();
                seen = true;
            }
            owner.repaint();
        }
        bool isGliding() const override { return seen && juce::Time::getMillisecondCounter() - lastMove < glideMs; }

        static constexpr juce::uint32 glideMs = 90;
        Body& owner;
        juce::Point<int> lastPlace;
        juce::uint32 lastMove = 0;
        bool seen = false;
    };

    Ui& ui;
    Inner inner;
    View view;
    float contentHeight = 0.0f;
};

//==============================================================================
// One sheet's content. Each kind of sheet is built by a function below.
class SheetPage final : public juce::Component,
                        private juce::ChangeListener
{
public:
    SheetPage (Ui& u, juce::String t) : title (std::move (t)), ui (u) {}

    ~SheetPage() override
    {
        if (watched != nullptr)
            watched->removeChangeListener (this);
    }

    Button& button (juce::Component& parent, const juce::String& name, juce::Rectangle<float> shape, float radius)
    {
        auto* b = buttons.add (new Button (ui));
        b->setName (name);
        b->setTitle (name);
        b->radius = radius;
        parent.addAndMakeVisible (b);
        b->place (shape);
        return *b;
    }

    Segmented& segmented (juce::Component& parent, juce::Rectangle<float> shape, juce::StringArray items)
    {
        auto* s = segments.add (new Segmented (ui, std::move (items)));
        parent.addAndMakeVisible (s);
        s->place (shape);
        return *s;
    }

    Body& makeBody (juce::Rectangle<float> shape)
    {
        body = std::make_unique<Body> (ui);
        addAndMakeVisible (*body);
        body->setBounds (shape.getSmallestIntegerContainer());
        return *body;
    }

    // Rebuilds the page when a broadcaster (the sound devices) says that something changed.
    void watch (juce::ChangeBroadcaster& b)
    {
        watched = &b;
        b.addChangeListener (this);
    }

    void refresh()
    {
        if (onSync)
            onSync();
        if (body != nullptr)
            body->refresh();

        auto now = signature ? signature() : juce::String();
        now << (ui.pal().dark ? "d" : "l") << (ui.pal().screen() ? "s" : "o");
        if (now != shown)
        {
            shown = now;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }

    juce::String title;
    std::function<void (juce::Graphics&)> onPaint;
    std::function<juce::String()> signature;   // everything the page shows; a change redraws it
    std::function<void()> onSync;              // puts the parameters' values into the page's controls
    bool wantsRebuild = false;
    juce::String rebuildWith;                  // set: the sheet is built again, with this as its `what`

    // Another sheet, opened on the next tick: a page must not be replaced from inside the click
    // of one of its own buttons (the button would be deleted while it runs).
    void openNext (Sheet kind, const juce::String& what) { nextKind = kind; nextWhat = what; }
    Sheet nextKind = Sheet::none;
    juce::String nextWhat;

    juce::OwnedArray<Button> buttons;
    juce::OwnedArray<Segmented> segments;
    std::unique_ptr<Body> body;
    std::unique_ptr<SearchBox> search;

    // The rows of a list that is filled again as the user types: tagged, so they can go.
    void removeTagged (const juce::Identifier& tag)
    {
        for (int i = buttons.size(); --i >= 0;)
            if (buttons[i]->getProperties().contains (tag))
                buttons.remove (i);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { wantsRebuild = true; }

    Ui& ui;
    juce::String shown;
    juce::ChangeBroadcaster* watched = nullptr;
};

namespace
{
// The minus and plus buttons of a row, and its MIDI Learn link. MIDI learn comes later,
// so the link is drawn dim and does nothing yet.
void addSteps (SheetPage& page, juce::Component& parent, Ui& ui, const juce::String& paramId, float y)
{
    for (const int direction : { -1, 1 })
    {
        const juce::String sign (direction < 0 ? minusSign : juce::String ("+"));
        auto& b = page.button (parent, juce::String (direction < 0 ? "A little less: " : "A little more: ") + control (paramId).longLabel,
                               { direction < 0 ? 375.6f : 435.6f, y, 52.0f, 44.0f }, 22.0f);
        b.onPaint = [&ui, sign] (juce::Graphics& g, const Button& self) { look::raisedText (g, ui, self, sign, ui.fonts().text (20.0f), ui.pal().ink); };
        b.onClick = [&ui, paramId, direction]
        {
            Param p (ui.state(), paramId);
            nudge (p, control (paramId), direction);
        };
    }

    auto& learn = page.button (parent, "Learn", { 495.6f, y, 56.4f, 44.0f }, 12.0f);
    learn.inert = true;
    learn.onPaint = [&ui] (juce::Graphics& g, const Button& self) { look::link (g, ui, self, "Learn", ui.pal().dim); };
}

juce::String valueOf (Ui& ui, const juce::String& paramId)
{
    return valueText (control (paramId), Param (ui.state(), paramId).real());
}

//==============================================================================
// One layer: exact steps for its level, its pan and its width, and a reset.
std::unique_ptr<SheetPage> layerPage (Ui& ui, int layer)
{
    auto page = std::make_unique<SheetPage> (ui, juce::String (layerNames[layer]) + " layer");
    auto& body = page->makeBody (inPage (198.0f, 130.0f, 564.0f, 384.0f));
    auto& inner = body.content();

    const juce::StringArray ids { levelIds[layer], panIds[layer], widthIds[layer] };
    const auto monoAmp = [&ui, layer] { return layer == ampLayer && ! ui.params().ampStereo.on(); };
    const auto subOf = [monoAmp] (int row)
    {
        return row == 2 && monoAmp() ? juce::String ("The amp runs in mono, so Width does nothing. Choose Stereo in the amp list.")
                                     : juce::String ("Not linked to MIDI");
    };

    float y = 2.0f;
    for (int row = 0; row < 3; ++row)
    {
        const auto h = drawRowText (nullptr, ui, 14.0f, y, {}, subOf (row), 349.6f, ui.pal().muted);
        addSteps (*page, inner, ui, ids[row], y + (h - 44.0f) * 0.5f);
        y += h;
    }

    body.onPaint = [&ui, ids, subOf] (juce::Graphics& g)
    {
        const char* const names[] { "Level", "Pan", "Width" };
        float top = 2.0f;
        for (int row = 0; row < 3; ++row)
            top += drawRowText (&g, ui, 14.0f, top, juce::String (names[row]) + ": " + valueOf (ui, ids[row]), subOf (row), 349.6f, ui.pal().muted);

        drawParagraph (&g, ui.fonts().text (12.0f), ui.pal().muted,
                       "Pan moves the layer left or right. Width makes it narrower or wider. On a mono track, Pan and Width do nothing.",
                       { 8.0f, top + 16.0f, 546.0f, 40.0f }, 17.4f);
    };

    const juce::String resetText ("Reset this layer");
    auto& reset = page->button (*page, resetText, { 18.0f, 460.0f, textWidth (ui.fonts().text (14.0f), resetText) + 20.0f, 44.0f }, 12.0f);
    reset.onPaint = [&ui, resetText] (juce::Graphics& g, const Button& self) { look::link (g, ui, self, resetText, ui.pal().muted); };
    reset.onClick = [&ui, ids]
    {
        for (const auto& pid : ids)
        {
            Param p (ui.state(), pid);
            p.set (p.defaultNorm());
        }
    };

    page->signature = [&ui, ids, monoAmp]
    {
        juce::String s;
        for (const auto& pid : ids)
            s << valueOf (ui, pid) << "|";
        return s << (int) monoAmp();
    };
    return page;
}

//==============================================================================
// One tile: its value in big figures, exact minus and plus steps, and a reset.
std::unique_ptr<SheetPage> tilePage (Ui& ui, const juce::String& paramId)
{
    const auto& info = control (paramId);
    auto page = std::make_unique<SheetPage> (ui, info.longLabel);
    auto& body = page->makeBody (inPage (198.0f, 130.0f, 564.0f, 436.0f));
    auto& inner = body.content();

    for (const int direction : { -1, 1 })
    {
        const juce::String sign (direction < 0 ? minusSign : juce::String ("+"));
        auto& b = page->button (inner, direction < 0 ? "A little less" : "A little more", inBody (direction < 0 ? 388.0f : 486.0f, 202.0f, 84.0f, 60.0f), 22.0f);
        b.onPaint = [&ui, sign] (juce::Graphics& g, const Button& self) { look::raisedText (g, ui, self, sign, ui.fonts().text (26.0f), ui.pal().ink); };
        b.onClick = [&ui, paramId, direction]
        {
            Param p (ui.state(), paramId);
            nudge (p, control (paramId), direction);
        };
    }

    const auto resetText = [&ui, paramId]
    {
        const Param p (ui.state(), paramId);
        return "Reset to " + valueText (control (paramId), p.toReal (p.defaultNorm()));
    };
    const auto resetWidth = textWidth (ui.fonts().text (14.0f), resetText()) + 20.0f;
    auto& reset = page->button (inner, "Reset", { 281.0f - resetWidth * 0.5f, 146.0f, resetWidth, 44.0f }, 12.0f);
    reset.onPaint = [&ui, resetText] (juce::Graphics& g, const Button& self) { look::link (g, ui, self, resetText(), ui.pal().muted); };
    reset.onClick = [&ui, paramId]
    {
        Param p (ui.state(), paramId);
        p.set (p.defaultNorm());
    };

    // MIDI learn comes later. The button is drawn dim and does nothing yet.
    auto& learn = page->button (inner, "Learn", inBody (654.0f, 356.0f, 96.0f, 44.0f), 22.0f);
    learn.inert = true;
    learn.onPaint = [&ui] (juce::Graphics& g, const Button& self) { look::raisedText (g, ui, self, "Learn", ui.fonts().text (14.0f), ui.pal().dim); };

    body.onPaint = [&ui, paramId] (juce::Graphics& g)
    {
        const auto& p = ui.pal();
        drawText (g, ui.fonts().text (38.0f, 300), p.ink, valueOf (ui, paramId), { 2.0f, 16.0f, 558.0f, 46.0f });
        drawText (g, ui.fonts().text (12.0f, 500), p.muted, "MIDI", { 6.0f, 204.0f, 200.0f, 15.0f }, juce::Justification::centredLeft);
        drawRowText (&g, ui, 14.0f, 225.0f, "Not linked", "Link this control to a knob on your controller.", 380.0f, p.muted);
    };

    page->signature = [&ui, paramId] { return valueOf (ui, paramId); };
    return page;
}

//==============================================================================
// A row of a list: a name, a small note, and a check mark when it is the one in use.
Button& listRow (SheetPage& page, juce::Component& parent, Ui& ui, juce::Rectangle<float> shape, const juce::String& name,
                 const juce::String& note, std::function<bool()> isChosen, std::function<juce::Colour()> checkColour,
                 std::function<juce::String()> right = {})
{
    auto& b = page.button (parent, name, shape, 16.0f);
    b.onPaint = [&ui, name, note, isChosen, checkColour, right] (juce::Graphics& g, const Button& self)
    {
        const auto& p = ui.pal();
        const auto r = self.box();
        const bool chosen = isChosen();
        if (chosen || self.isDown())
            box::raised (g, ui.shadows(), p, r, self.radius, self.isDown());
        const auto side = right ? right() : juce::String();
        const auto textRight = side.isNotEmpty() ? 150.0f : 70.0f;
        drawText (g, ui.fonts().text (14.0f, 500), p.ink, name, { r.getX() + 14.0f, r.getY() + 6.5f, r.getWidth() - textRight, 17.5f }, juce::Justification::centredLeft, true);
        drawText (g, ui.fonts().text (12.0f), p.muted, note, { r.getX() + 14.0f, r.getY() + 26.0f, r.getWidth() - textRight, 15.0f }, juce::Justification::centredLeft, true);
        if (side.isNotEmpty())
            drawText (g, ui.fonts().text (12.0f), p.muted, side, { r.getRight() - 136.0f, r.getY(), 90.0f, r.getHeight() }, juce::Justification::centredRight, true);
        if (chosen)
            drawCheck (g, { r.getRight() - 36.0f, r.getY(), 22.0f, r.getHeight() }, checkColour());
    };
    return b;
}

// A text link at the foot of a sheet (y 522 on the screen). Returns it, so its click can be set.
Button& footLink (SheetPage& page, Ui& ui, const juce::String& text, float x)
{
    const auto w = textWidth (ui.fonts().text (14.0f), text) + 20.0f;
    auto& link = page.button (page, text, { x, 460.0f, w, 44.0f }, 12.0f);
    link.onPaint = [&ui, text] (juce::Graphics& g, const Button& self) { look::link (g, ui, self, text, ui.pal().muted); };
    return link;
}

// The same, flush with the sheet's right edge, `fromRight` points in.
Button& footLinkRight (SheetPage& page, Ui& ui, const juce::String& text, float fromRight = 0.0f)
{
    const auto w = textWidth (ui.fonts().text (14.0f), text) + 20.0f;
    return footLink (page, ui, text, 582.0f - fromRight - w);
}

// The cabinet: the built-in ones, and the user's own cab file.
std::unique_ptr<SheetPage> cabinetPage (Ui& ui)
{
    auto page = std::make_unique<SheetPage> (ui, "Choose the cabinet");
    auto& body = page->makeBody (inPage (198.0f, 130.0f, 564.0f, 436.0f));
    auto& inner = body.content();
    auto& slots = ui.host().slots();

    float y = 6.0f;
    for (int n = 0; n < 4; ++n)
    {
        auto& row = listRow (*page, inner, ui, { 2.0f, y, 558.0f, 48.0f }, cabName (n), cabNotes[n],
                             [&ui, n] { return ui.params().cab.index() == n; }, [&ui] { return ui.pal().amp; });
        row.onClick = [&ui, n] { ui.params().cab.setReal ((float) n); };
        y += 52.0f;
    }

    // The user's cab file: chosen like a built-in one, or a new file from the disk.
    const auto file = slots.getCabFileName();
    if (file.isNotEmpty())
    {
        auto& row = listRow (*page, inner, ui, { 2.0f, y, 558.0f, 48.0f }, file, "Your cab file",
                             [&ui] { return ui.params().cab.index() == 4; }, [&ui] { return ui.pal().amp; });
        row.onClick = [&ui] { ui.params().cab.setReal (4.0f); };
        y += 52.0f;
    }
    auto& pick = listRow (*page, inner, ui, { 2.0f, y, 558.0f, 48.0f }, file.isNotEmpty() ? "Choose another cab file" : "Choose a cab file",
                          "An impulse response of a speaker cabinet, as a .wav file.", [] { return false; }, [&ui] { return ui.pal().amp; });
    pick.onClick = [&ui]
    {
        ui.host().chooseFile ("Choose a cab file", "*.wav;*.aif;*.aiff",
                              [&ui] (const juce::File& f) { ui.host().slots().loadCabFile (f); });
    };
    y += 52.0f;

    const auto midiTop = y + 12.0f;
    addSteps (*page, inner, ui, id::ampCab, midiTop + 22.0f);
    body.setContentHeight (midiTop + 22.0f + 46.0f + 8.0f);

    body.onPaint = [&ui, midiTop] (juce::Graphics& g)
    {
        const auto& p = ui.pal();
        drawText (g, ui.fonts().text (12.0f, 500), p.muted, "MIDI", { 6.0f, midiTop, 200.0f, 15.0f }, juce::Justification::centredLeft);
        drawRowText (&g, ui, 14.0f, midiTop + 21.0f, "Cabinet: " + cabName (ui.params().cab.index()), "Steps through the built-in cabinets", 349.6f, p.muted);
    };

    page->signature = [&ui, &slots] { return juce::String (ui.params().cab.index()) + slots.getCabFileName(); };
    page->onSync = [raw = page.get(), &slots, file]
    {
        if (slots.getCabFileName() != file)
            raw->rebuildWith = "x";   // a cab file arrived: show it in the list
    };
    return page;
}

//==============================================================================
// Choose the amp or the room: built in, the user's plugins, or a file (phase 4).
// `what`: the tab ("0", "1" or "2"; empty: the tab of what plays now). A trailing "r" means
// the page is built again for a change, not opened by the user: it starts no scan.
std::unique_ptr<SheetPage> choosePage (Ui& ui, int layer, const juce::String& what)
{
    const bool amp = layer == ampLayer;
    const juce::String noun (amp ? "amp" : "room");
    auto page = std::make_unique<SheetPage> (ui, "Choose the " + noun);
    auto& slots = ui.host().slots();
    auto& list = slots.getPluginList();
    auto* raw = page.get();
    const auto info = slots.getSlotInfo (layer);
    const auto kind = amp ? Sheet::chooseAmp : Sheet::chooseRoom;
    juce::ignoreUnused (kind);

    const int tab = what.isNotEmpty() ? juce::jlimit (0, 2, what.substring (0, 1).getIntValue())
                  : info.source == Source::plugin ? 1 : info.source == Source::file ? 2 : 0;
    const bool userOpened = ! what.endsWithChar ('r');

    auto& tabs = page->segmented (*page, inPage (198.0f, 130.0f, 564.0f, 48.0f), { "Built in", "Your plugins", "From a file" });
    tabs.setTitle ("Where the " + noun + " comes from");
    tabs.setSelected (tab);
    tabs.onChange = [raw] (int i) { raw->rebuildWith = juce::String (i); };

    auto& body = page->makeBody (inPage (198.0f, 178.0f, 564.0f, amp ? 280.0f : 336.0f));
    auto& inner = body.content();
    const auto checkColour = [&ui, layer] { return ui.pal().layer (layer); };
    const auto rebuild = [raw, tab] { raw->rebuildWith = juce::String (tab) + "r"; };

    bool showingProgress = false;

    // What the body draws besides its buttons: labels and notes, at their places.
    struct Text { float y; juce::String text; bool label; };
    auto texts = std::make_shared<std::vector<Text>>();

    if (tab == 0)
    {
        const auto* sounds = amp ? ampSounds : roomSounds;
        const auto model = [&ui, amp] () -> Param& { return amp ? ui.params().ampModel : ui.params().roomModel; };
        for (int n = 0; n < 6; ++n)
        {
            auto& row = listRow (*page, inner, ui, { 2.0f, 12.0f + 52.0f * (float) n, 543.0f, 48.0f }, sounds[n].name, sounds[n].note,
                                 [&slots, layer, model, n] { return slots.getSlotInfo (layer).source == Source::builtIn && model().index() == n; },
                                 checkColour);
            row.onClick = [&ui, &slots, layer, model, amp, n, rebuild]
            {
                if (slots.getSlotInfo (layer).source != Source::builtIn)
                    slots.useBuiltIn (layer);
                model().setReal ((float) n);
                (amp ? ui.params().ampOn : ui.params().roomOn).setOn (true);   // a chosen sound plays
                rebuild();
            };
        }
        body.setContentHeight (12.0f + 6.0f * 52.0f - 4.0f + 8.0f);
    }
    else if (tab == 1)
    {
        // A scan of what is new or changed each time the user opens the tab; the first one
        // checks everything. Never on its own: pluginval opens the window many times.
        if (userOpened && ! list.isScanning())
            list.startScan (false);

        // The progress shows for the first scan and for "Look for plugins again" (an "a" in
        // `what`). A quick check of what changed keeps the list in view; it is filled again when
        // the check is done.
        const bool lookingAgain = what.containsChar ('a');
        showingProgress = list.isScanning() && (! list.hasScanned() || lookingAgain);
        if (showingProgress)
        {
            body.onPaint = [&ui, &list] (juce::Graphics& g)
            {
                const auto& p = ui.pal();
                const auto done = list.getNumChecked(), total = list.getNumToCheck();
                const auto note = list.getScanNote();
                drawText (g, ui.fonts().text (12.0f), p.muted,
                          note.isNotEmpty() ? note
                                            : "Looking for the plugins on this computer." + (total > 0 ? " " + juce::String (done) + " of " + juce::String (total) + " checked." : juce::String()),
                          { 16.0f, 16.0f, 530.0f, 15.0f }, juce::Justification::centredLeft, true);
                const juce::Rectangle<float> bar (16.0f, 39.0f, 530.0f, 8.0f);
                box::inset (g, ui.shadows(), p, bar, 4.0f, 1.0f, 2.0f);
                const auto part = total > 0 ? (float) done / (float) total : 0.0f;
                g.setColour (p.roomLine);
                g.fillRoundedRectangle (bar.withWidth (juce::jmax (8.0f, bar.getWidth() * part)), 4.0f);
                drawParagraph (&g, ui.fonts().text (12.0f), p.muted, "A plugin that crashes while it is checked is skipped, and your DAW stays up.",
                               { 16.0f, 59.0f, 530.0f, 40.0f }, 15.0f);
            };
            page->signature = [&list] { return juce::String (list.getNumChecked()) + "/" + juce::String (list.getNumToCheck()) + list.getScanNote(); };
            page->onSync = [raw, &list] { if (! list.isScanning()) raw->rebuildWith = "1r"; };
        }
        else
        {
            page->search = std::make_unique<SearchBox> (ui, "Search your plugins");
            inner.addAndMakeVisible (*page->search);
            page->search->place ({ 2.0f, 12.0f, 543.0f, 44.0f });

            // The rows, filled again as the user types.
            static const juce::Identifier rowTag ("pluginRow");
            const auto fill = [raw, &ui, &slots, &list, &body, &inner, layer, texts, checkColour, rebuild]
            {
                raw->removeTagged (rowTag);
                texts->clear();
                const auto query = raw->search->getText().trim().toLowerCase();
                const auto matches = [&query] (const juce::PluginDescription& d)
                {
                    return query.isEmpty() || (d.name + " " + d.manufacturerName).toLowerCase().contains (query);
                };

                float y = 68.0f;
                const auto addRows = [&] (const juce::String& label, const std::vector<juce::PluginDescription>& items)
                {
                    if (items.empty())
                        return;
                    texts->push_back ({ y, label, true });
                    y += 19.0f;
                    for (const auto& d : items)
                    {
                        const auto idString = d.createIdentifierString();
                        auto& row = listRow (*raw, inner, ui, { 2.0f, y, 543.0f, 48.0f }, d.name, d.manufacturerName,
                                             [&slots, layer, idString]
                                             {
                                                 const auto i = slots.getSlotInfo (layer);
                                                 return i.source == Source::plugin && i.status == host::Slots::Status::playing
                                                     && slots.getPluginDescription (layer).createIdentifierString() == idString;
                                             },
                                             checkColour,
                                             [&slots, layer, idString]
                                             {
                                                 const auto i = slots.getSlotInfo (layer);
                                                 const bool here = i.source == Source::plugin && slots.getPluginDescription (layer).createIdentifierString() == idString;
                                                 return here && i.latencyMs >= 0.05 ? "adds " + juce::String (i.latencyMs, 1) + " ms" : juce::String();
                                             });
                        row.getProperties().set (rowTag, true);
                        row.onClick = [&slots, layer, d, rebuild] { slots.loadPlugin (layer, d); rebuild(); };
                        y += 52.0f;
                    }
                    y += 8.0f;
                };

                std::vector<juce::PluginDescription> recent, all;
                if (query.isEmpty())
                    for (const auto& d : list.getRecent (layer == ampLayer ? 0 : 1))
                        recent.push_back (d);
                for (const auto& d : list.getEffects())
                    if (matches (d))
                        all.push_back (d);

                addRows ("Used lately", recent);
                addRows ("All plugins", all);

                if (all.empty())
                {
                    texts->push_back ({ y + 4.0f, query.isNotEmpty() ? juce::String ("No plugin has that name.")
                                                                      : juce::String ("No effect plugins were found on this computer. "
                                                                                      "Split Mix loads VST3 plugins, and Audio Units on the Mac."), false });
                    y += 40.0f;
                }

                const auto skipped = list.getSkipped();
                if (query.isEmpty() && ! skipped.isEmpty())
                {
                    const auto one = skipped.size() == 1;
                    texts->push_back ({ y + 4.0f, juce::String (one ? "1 plugin was" : juce::String (skipped.size()) + " plugins were")
                                                  + " skipped, because " + (one ? "it" : "they") + " crashed while " + (one ? "it was" : "they were")
                                                  + " checked: " + skipped.joinIntoString (", ") + ". Look for plugins again tries "
                                                  + (one ? "it" : "them") + " once more.", false });
                    y += 4.0f + drawParagraph (nullptr, ui.fonts().text (12.0f), ui.pal().muted, texts->back().text, { 0.0f, 0.0f, 515.0f, 400.0f }, 17.4f) + 8.0f;
                }
                if (const auto note = list.getScanNote(); note.isNotEmpty())
                {
                    texts->push_back ({ y + 4.0f, note, false });
                    y += 44.0f;
                }

                body.setContentHeight (y + 8.0f);
                inner.repaint();
            };
            page->search->onChange = fill;
            fill();

            body.onPaint = [&ui, texts] (juce::Graphics& g)
            {
                const auto& p = ui.pal();
                for (const auto& t : *texts)
                {
                    if (t.label)
                        drawText (g, ui.fonts().text (12.0f), p.muted, t.text, { 16.0f, t.y, 515.0f, 15.0f }, juce::Justification::centredLeft);
                    else
                        drawParagraph (&g, ui.fonts().text (12.0f), p.muted, t.text, { 16.0f, t.y, 515.0f, 400.0f }, 17.4f);
                }
            };
            page->signature = [&slots, layer]
            {
                const auto i = slots.getSlotInfo (layer);
                return juce::String ((int) i.source) + juce::String ((int) i.status) + i.name + juce::String (i.latencyMs);
            };
            // When a quick check ends, the rows are filled again in place. The search box stays,
            // with its text, and keeps the keys if the user is typing in it.
            if (list.isScanning())
                page->onSync = [&list, fill, waiting = std::make_shared<bool> (true)]
                {
                    if (*waiting && ! list.isScanning())
                    {
                        *waiting = false;
                        fill();
                    }
                };
        }
    }
    else
    {
        // From a file: the file in use, and a row that opens the system's file chooser.
        float y = 12.0f;
        if (info.source == Source::file && info.name.isNotEmpty())
        {
            listRow (*page, inner, ui, { 2.0f, y, 558.0f, 48.0f }, info.name,
                     info.status == host::Slots::Status::playing ? "Loaded from a file" : info.problem,
                     [&slots, layer] { return slots.getSlotInfo (layer).status == host::Slots::Status::playing; }, checkColour);
            y += 52.0f;
        }
        auto& pick = listRow (*page, inner, ui, { 2.0f, y, 558.0f, 48.0f },
                              amp ? "Choose an amp capture file" : "Choose a room recording file",
                              amp ? "A .nam file. Many free ones are shared online." : "An impulse response, as a .wav file.",
                              [] { return false; }, checkColour);
        pick.onClick = [&ui, layer, amp]
        {
            ui.host().chooseFile (amp ? "Choose an amp capture file" : "Choose a room recording file",
                                  amp ? "*.nam" : "*.wav;*.aif;*.aiff",
                                  [&ui, layer] (const juce::File& f) { ui.host().slots().loadFile (layer, f); });
        };
        y += 52.0f;
        body.setContentHeight (y + 8.0f);
        body.onPaint = [&ui, &slots, layer, y] (juce::Graphics& g)
        {
            if (slots.getSlotInfo (layer).loadingFile)
                drawText (g, ui.fonts().text (12.0f), ui.pal().muted, "Reading the file...", { 16.0f, y + 4.0f, 515.0f, 15.0f }, juce::Justification::centredLeft);
        };
        page->signature = [&slots, layer]
        {
            const auto i = slots.getSlotInfo (layer);
            return juce::String ((int) i.source) + juce::String ((int) i.status) + i.name + juce::String ((int) i.loadingFile);
        };
        page->onSync = [raw, &slots, layer, shown = info.name + juce::String ((int) info.source)]
        {
            const auto i = slots.getSlotInfo (layer);
            if (i.name + juce::String ((int) i.source) != shown)
                raw->rebuildWith = "2r";   // a file arrived: show it as the one in use
        };
    }

    // The amp only: mono or stereo, at the bottom of every tab.
    if (amp)
    {
        auto& runs = page->segmented (*page, inPage (542.0f, 466.0f, 218.0f, 48.0f), { "Mono", "Stereo" });
        runs.setTitle ("The amp runs in");
        runs.onChange = [&ui] (int i) { ui.params().ampStereo.setOn (i == 1); };
        auto previousSync = page->onSync;
        page->onSync = [&ui, &runs, previousSync]
        {
            runs.setSelected (ui.params().ampStereo.on() ? 1 : 0);
            if (previousSync)
                previousSync();
        };
        page->onPaint = [&ui] (juce::Graphics& g)
        {
            const auto at = inPage (206.0f, 466.3f, 324.0f, 17.5f);
            drawText (g, ui.fonts().text (14.0f, 500), ui.pal().ink, "The amp runs in", at, juce::Justification::centredLeft);
            drawParagraph (&g, ui.fonts().text (12.0f), ui.pal().muted,
                           "Stereo keeps a stereo synth wide. It uses two amps, so twice the computer power.",
                           at.translated (0.0f, 17.5f).withHeight (32.0f), 15.0f);
        };
    }

    // The foot: Remove, and on the plugins tab, Look for plugins again and Knobs for the DAW.
    footLink (*page, ui, "Remove the " + noun, 18.0f).onClick = [&slots, layer, rebuild] { slots.removeFromSlot (layer); rebuild(); };
    const bool hasPlugin = info.source == Source::plugin && info.status == host::Slots::Status::playing;
    float fromRight = 0.0f;
    if (hasPlugin)
    {
        auto& knobs = footLinkRight (*page, ui, "Knobs for the DAW");
        knobs.onClick = [raw, layer] { raw->openNext (Sheet::knobs, juce::String (layer)); };
        fromRight = knobs.getShape().getWidth() + 52.0f;
    }
    if (tab == 1 && ! showingProgress)
        footLinkRight (*page, ui, "Look for plugins again", fromRight).onClick = [&list, raw]
        {
            list.startScan (true);
            raw->rebuildWith = "1ar";
        };

    return page;
}

//==============================================================================
// Eight knobs that let the DAW reach inside the user's own plugin (phase 4).
std::unique_ptr<SheetPage> knobsPage (Ui& ui, int layer)
{
    const bool amp = layer == ampLayer;
    const juce::String title (amp ? "Amp" : "Room");
    auto page = std::make_unique<SheetPage> (ui, juce::String ("Knobs for the ") + (amp ? "amp" : "room") + " plugin");
    auto& body = page->makeBody (inPage (198.0f, 130.0f, 564.0f, 384.0f));
    auto& inner = body.content();
    auto& slots = ui.host().slots();
    const auto info = slots.getSlotInfo (layer);
    const bool has = info.source == Source::plugin && info.status == host::Slots::Status::playing;
    const auto pluginName = info.name;

    const auto intro = has ? "A DAW cannot see inside " + pluginName + ". Link a knob to a control in the plugin, and the DAW can then automate it as \"" + title + " knob 1\" to \"" + title + " knob 8\"."
                           : "Load your own plugin in the " + title + " panel first. The built-in sounds need no linking, because their controls are already in the DAW.";
    const auto introHeight = drawParagraph (nullptr, ui.fonts().text (12.0f), ui.pal().muted, intro, { 0.0f, 0.0f, 527.0f, 100.0f }, 17.4f);
    const auto rowsTop = has ? 2.0f + introHeight + 16.0f : 0.0f;

    if (has)
    {
        for (int k = 0; k < 8; ++k)
        {
            const auto y = rowsTop + 46.0f * (float) k;
            auto& link = page->button (inner, "Link knob " + juce::String (k + 1), { 441.0f, y + 1.0f, 96.0f, 44.0f }, 22.0f);
            link.onPaint = [&ui, &slots, layer, k] (juce::Graphics& g, const Button& self)
            {
                look::raisedText (g, ui, self, slots.getKnobInfo (layer, k).linking ? "Cancel" : "Link", ui.fonts().text (14.0f, 500), ui.pal().ink);
            };
            link.onClick = [&slots, layer, k]
            {
                if (slots.getKnobInfo (layer, k).linking)
                {
                    slots.cancelLinking (layer);
                    return;
                }
                slots.startLinking (layer, k);   // then the user moves a control in the plugin's window
            };

            auto& clear = page->button (inner, "Clear knob " + juce::String (k + 1), { 378.7f, y + 1.0f, 54.3f, 44.0f }, 12.0f);
            clear.onPaint = [&ui, &slots, layer, k] (juce::Graphics& g, const Button& self)
            {
                const auto i = slots.getKnobInfo (layer, k);
                if (i.linked && ! i.linking)
                    look::link (g, ui, self, "Clear", ui.pal().muted);
            };
            clear.onClick = [&slots, layer, k]
            {
                const auto i = slots.getKnobInfo (layer, k);
                if (i.linked && ! i.linking)
                    slots.clearLink (layer, k);
            };
        }
        body.setContentHeight (rowsTop + 46.0f * 8.0f + 8.0f);
        footLink (*page, ui, "Open plugin", 18.0f).onClick = [&slots, layer] { slots.openPluginWindow (layer); };
    }

    body.onPaint = [&ui, &slots, layer, has, intro, rowsTop, title, pluginName] (juce::Graphics& g)
    {
        const auto& p = ui.pal();
        drawParagraph (&g, ui.fonts().text (12.0f), p.muted, intro, { 8.0f, has ? 2.0f : 14.0f, 527.0f, 100.0f }, 17.4f);
        if (! has)
            return;
        for (int k = 0; k < 8; ++k)
        {
            const auto i = slots.getKnobInfo (layer, k);
            const auto sub = i.linking ? juce::String ("Now move a control in the plugin's window.")
                           : i.linked  ? "Turns \"" + i.control + "\" in " + pluginName
                                       : juce::String ("Not linked");
            drawRowText (&g, ui, 14.0f, rowsTop + 46.0f * (float) k, title + " knob " + juce::String (k + 1), sub, 350.0f,
                         i.linking ? p.ink : p.muted, i.linking ? 600 : 400);
        }
    };

    page->signature = [&slots, layer]
    {
        juce::String s;
        for (int k = 0; k < 8; ++k)
        {
            const auto i = slots.getKnobInfo (layer, k);
            s << (int) i.linked << (int) i.linking << i.control << "|";
        }
        return s;
    };
    page->onSync = [raw = page.get(), &slots, layer, has]
    {
        const auto i = slots.getSlotInfo (layer);
        if ((i.source == Source::plugin && i.status == host::Slots::Status::playing) != has)
            raw->rebuildWith = juce::String (layer);
        for (auto* b : raw->buttons)
            b->repaint();
    };
    return page;
}

//==============================================================================
// The settings that already work: window size, theme, what the room hears and the extra
// outputs. In the standalone app, the sound and MIDI devices come first.
std::unique_ptr<SheetPage> settingsPage (Ui& ui)
{
    auto page = std::make_unique<SheetPage> (ui, "Settings");
    auto& body = page->makeBody (inPage (198.0f, 130.0f, 564.0f, 436.0f));
    auto& inner = body.content();
    auto& host = ui.host();
    auto* raw = page.get();

    struct Line { float y; juce::String text; bool isLabel; };
    struct RowLabel { float y; juce::String text; };
    auto lines = std::make_shared<std::vector<Line>>();
    auto rowLabels = std::make_shared<std::vector<RowLabel>>();

    const auto noteFont = ui.fonts().text (12.0f);
    float y = 2.0f;
    const auto label = [&] (const juce::String& text)
    {
        lines->push_back ({ y, text, true });
        y += 21.0f;
    };
    const auto note = [&] (const juce::String& text, float gapAbove)
    {
        y += gapAbove;
        lines->push_back ({ y, text, false });
        y += drawParagraph (nullptr, noteFont, ui.pal().muted, text, { 0.0f, 0.0f, 531.0f, 100.0f }, 17.4f);
    };
    const auto endGroup = [&] { y += 16.0f; };

    // The standalone app only: where the sound comes from and goes to.
    if (auto* devices = host.audioDevices())
    {
        label ("Sound and MIDI devices");
        for (auto& row : deviceRows (*devices))
        {
            rowLabels->push_back ({ y, row.label });
            const auto font = ui.fonts().text (14.0f);
            const auto w = juce::jlimit (96.0f, 300.0f, textWidth (font, row.value) + 34.0f);
            auto& b = page->button (inner, row.label, { 537.0f - w, y + 1.0f, w, 44.0f }, 22.0f);
            b.onPaint = [&ui, value = row.value, font] (juce::Graphics& g, const Button& self)
            {
                box::raised (g, ui.shadows(), ui.pal(), self.box(), self.radius, self.isDown());
                drawText (g, font, ui.pal().ink, value, self.box().reduced (14.0f, 0.0f), juce::Justification::centred, true);
            };
            b.onClick = [raw, &b, choices = row.choices]
            {
                juce::PopupMenu menu;
                choices (menu);
                auto* screen = raw->findParentComponentOfClass<SheetLayer>();
                menu.showMenuAsync (juce::PopupMenu::Options()
                                        .withStandardItemHeight (44)   // the touch rule: 44 points
                                        .withParentComponent (screen != nullptr ? screen->getParentComponent() : nullptr)
                                        .withTargetScreenArea (b.localAreaToGlobal (b.box().getSmallestIntegerContainer())));
            };
            y += 46.0f;
        }
        note ("These show only in the standalone app. In a DAW, the DAW sets them.", 0.0f);
        endGroup();
        page->watch (*devices);
    }

    label ("Window size");
    {
        const auto scales = host.windowScalesThatFit();
        juce::StringArray names;
        for (const auto s : scales)
            names.add (juce::String (juce::roundToInt (s * 100.0f)) + "%");
        auto& seg = page->segmented (inner, { 2.0f, y, 543.0f, 48.0f }, names);
        const auto indexOf = [scales] (float s)
        {
            for (size_t i = 0; i < scales.size(); ++i)
                if (std::abs (scales[i] - s) < 0.01f)
                    return (int) i;
            return -1;
        };
        seg.setTitle ("Window size");
        seg.setSelected (indexOf (host.windowScale()));
        seg.onChange = [&host, scales] (int i) { host.setWindowScale (scales[(size_t) i]); };
        y += 48.0f;
        note ("Only the sizes that fit on your screen are offered. On a touch screen, 125% or more is easier to hit.", 6.0f);
    }
    endGroup();

    label ("Theme");
    auto& theme = page->segmented (inner, { 2.0f, y, 543.0f, 48.0f }, { "Light", "Dark", "Follow the computer" });
    theme.setTitle ("Theme");
    theme.onChange = [&host] (int i)
    {
        host.localSettings().setTheme (i == 0 ? LocalSettings::Theme::light : i == 1 ? LocalSettings::Theme::dark : LocalSettings::Theme::system);
    };
    y += 48.0f;
    note ("A tap on the Noise Meld logo also switches light and dark.", 6.0f);
    endGroup();

    label ("Style");
    auto& style = page->segmented (inner, { 2.0f, y, 543.0f, 48.0f }, { "Screen", "Soft" });
    style.setTitle ("Style");
    style.onChange = [&host] (int i) { host.localSettings().setStyle (i == 1 ? Style::soft : Style::screen); };
    y += 48.0f;
    note ("Screen has hard edges and dark screens where the layers glow. Soft has raised tiles with soft shadows. The layout stays the same.", 6.0f);
    endGroup();

    label ("The room hears");
    auto& hears = page->segmented (inner, { 2.0f, y, 543.0f, 48.0f }, { "The amp", "The amp and the clean sound" });
    hears.setTitle ("The room hears");
    hears.onChange = [&ui] (int i) { ui.params().roomHears.setReal ((float) i); };
    y += 48.0f;
    note ("The room is fed before the Amp bar (pre-fader), so the Amp bar and Amp Mute do not change it.", 6.0f);
    endGroup();

    label ("Extra outputs");
    {
        const char* const texts[] { "Clean on outputs 3 and 4", "Amp on outputs 5 and 6", "Room on outputs 7 and 8" };
        for (int k = 0; k < 3; ++k)
        {
            rowLabels->push_back ({ y, texts[k] });
            auto& sw = page->button (inner, texts[k], { 483.0f, y + 8.0f, 54.0f, 30.0f }, 15.0f);
            sw.setSlop (6.0f, 7.0f);
            sw.onPaint = [&ui, &host, k] (juce::Graphics& g, const Button& self)
            {
                box::toggle (g, ui.shadows(), ui.pal(), self.box(), host.extraOutputOn (k), ui.pal().ink);
            };
            sw.onClick = [&host, k] { host.setExtraOutputOn (k, ! host.extraOutputOn (k)); };
            y += 46.0f;
        }
        note ("The main mix is always on outputs 1 and 2. Your DAW must show the extra outputs too. "
              "Some DAWs, such as Logic and Live, only show the main mix.", 0.0f);
    }
    endGroup();

    label ("Knobs for your own plugins");
    for (const int layer : { ampLayer, roomLayer })
    {
        const juce::String text (layer == ampLayer ? "Amp plugin" : "Room plugin");
        rowLabels->push_back ({ y, text });
        auto& b = page->button (inner, text + " knobs", { 441.0f, y + 1.0f, 96.0f, 44.0f }, 22.0f);
        b.onPaint = [&ui] (juce::Graphics& g, const Button& self) { look::raisedText (g, ui, self, "8 knobs", ui.fonts().text (14.0f), ui.pal().ink); };
        b.onClick = [raw, layer] { raw->openNext (Sheet::knobs, juce::String (layer)); };
        y += 46.0f;
    }
    endGroup();

    const auto delay = host.latencyMs();
    note (delay > 0.005 ? "The clean sound waits " + juce::String (delay, 1) + " ms so it lines up with the amp and the room. The DAW is told about the delay."
                        : juce::String ("The amp and the room add no delay, so the clean sound plays as is."), 0.0f);

    body.setContentHeight (y + 10.0f);

    body.onPaint = [&ui, lines, rowLabels, noteFont] (juce::Graphics& g)
    {
        const auto& p = ui.pal();
        for (const auto& line : *lines)
        {
            if (line.isLabel)
                drawText (g, ui.fonts().text (12.0f, 500), p.muted, line.text, { 6.0f, line.y, 500.0f, 15.0f }, juce::Justification::centredLeft);
            else
                drawParagraph (&g, noteFont, p.muted, line.text, { 8.0f, line.y, 531.0f, 60.0f }, 17.4f);
        }
        for (const auto& row : *rowLabels)
            drawText (g, ui.fonts().text (14.0f), p.ink, row.text, { 14.0f, row.y, 300.0f, 46.0f }, juce::Justification::centredLeft, true);
    };

    page->onSync = [&ui, &host, &theme, &style, &hears]
    {
        const auto t = host.localSettings().getTheme();
        theme.setSelected (t == LocalSettings::Theme::light ? 0 : t == LocalSettings::Theme::dark ? 1 : 2);
        style.setSelected (host.localSettings().getStyle() == Style::soft ? 1 : 0);
        hears.setSelected (ui.params().roomHears.index());
    };

    page->signature = [&host]
    {
        juce::String s;
        for (int k = 0; k < 3; ++k)
            s << (int) host.extraOutputOn (k);
        return s;
    };
    return page;
}
} // namespace

//==============================================================================
SheetLayer::SheetLayer (Ui& u) : ui (u), done (u)
{
    // While a sheet is open, the Tab key stays inside it. The layer itself can hold the keyboard
    // (it shows nothing and uses only Escape), so Tab starts at the sheet's first control and
    // never walks through the main screen under the veil.
    setWantsKeyboardFocus (true);
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);

    done.radius = 22.0f;
    done.setName ("Done");
    done.setTitle ("Done");
    done.onPaint = [this] (juce::Graphics& g, const Button& self) { look::raisedText (g, ui, self, "Done", ui.fonts().text (14.0f, 500), ui.pal().ink); };
    done.onClick = [this] { close(); };
    addAndMakeVisible (done);
    done.place ({ 684.6f, 76.0f, 77.4f, 44.0f });
}

SheetLayer::~SheetLayer() = default;

void SheetLayer::open (Sheet newKind, const juce::String& newWhat)
{
    // Who has the keyboard now? A control (the user works with the keys), the screen or the
    // sheet (the window has the keyboard, the user works with the mouse), or nobody.
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    auto* screen = getParentComponent();
    const bool controlHadFocus = dynamic_cast<Widget*> (focused) != nullptr;
    const bool windowHadKeyboard = screen != nullptr && focused != nullptr && (screen == focused || screen->isParentOf (focused));

    page.reset();
    kind = newKind;
    what = newWhat;

    switch (kind)
    {
        case Sheet::layer:      page = layerPage (ui, juce::jlimit (0, 2, what.getIntValue())); break;
        case Sheet::tile:       page = tilePage (ui, what); break;
        case Sheet::cabinet:    page = cabinetPage (ui); break;
        case Sheet::chooseAmp:  page = choosePage (ui, ampLayer, what); break;
        case Sheet::chooseRoom: page = choosePage (ui, roomLayer, what); break;
        case Sheet::settings:   page = settingsPage (ui); break;
        case Sheet::knobs:      page = knobsPage (ui, what.getIntValue() == roomLayer ? roomLayer : ampLayer); break;
        case Sheet::none:       break;
    }

    if (page == nullptr)
    {
        close();
        return;
    }

    addAndMakeVisible (*page);
    page->setBounds (sheetBox().getSmallestIntegerContainer());
    done.toFront (false);
    page->refresh();
    setVisible (true);
    repaint();

    // Focus moves into the sheet: onto Done for a keyboard user, onto the layer otherwise.
    if (controlHadFocus)
        done.grabKeyboardFocus();
    else if (windowHadKeyboard)
        grabKeyboardFocus();
}

void SheetLayer::close()
{
    // Focus that was inside the sheet goes back to the screen, not to a control.
    const bool hadFocus = hasKeyboardFocus (true);
    page.reset();
    kind = Sheet::none;
    setVisible (false);
    if (hadFocus)
        if (auto* screen = getParentComponent())
            screen->grabKeyboardFocus();
}

bool SheetLayer::keyPressed (const juce::KeyPress& key)
{
    if (! isOpen())
        return false;

    if (key == juce::KeyPress::escapeKey)
    {
        close();
        return true;
    }

    // The layer itself holds the keyboard after a sheet was opened with the mouse. JUCE's own
    // Tab step would leave the sheet from here, so step to the sheet's first control by hand.
    if (key.isKeyCode (juce::KeyPress::tabKey) && hasKeyboardFocus (false))
    {
        focusFirstControl();
        return true;
    }
    return false;
}

void SheetLayer::focusFirstControl()
{
    done.grabKeyboardFocus();
}

void SheetLayer::refresh()
{
    if (page == nullptr)
        return;

    if (page->nextKind != Sheet::none)
    {
        const auto nextKind = page->nextKind;
        const auto nextWhat = page->nextWhat;
        open (nextKind, nextWhat);
        return;
    }

    if (page->wantsRebuild || page->rebuildWith.isNotEmpty())
    {
        // The sound devices changed, or the page asked to be built again (a new tab, a scan that
        // finished, a plugin that loaded): build it again, at the same scroll place.
        const auto scroll = page->body != nullptr ? page->body->getScrollY() : 0;
        const auto next = page->rebuildWith.isNotEmpty() ? page->rebuildWith : what;
        open (kind, next);
        if (page != nullptr && page->body != nullptr)
            page->body->setScrollY (scroll);
        return;
    }
    page->refresh();
}

void SheetLayer::paint (juce::Graphics& g)
{
    const auto& p = ui.pal();
    g.fillAll (p.veil);

    const auto b = sheetBox();
    ui.shadows().drawOuter (g, b, 24.0f, { { 0.0f, 18.0f, 44.0f, juce::Colours::black.withAlpha (0.34f) } });
    g.setColour (p.sheet);
    g.fillRoundedRectangle (b, 24.0f);

    if (page != nullptr)
        drawText (g, ui.fonts().text (17.0f, 500), p.ink, page->title, { 198.0f, 76.0f, 470.0f, 44.0f }, juce::Justification::centredLeft, true);
}

void SheetLayer::mouseDown (const juce::MouseEvent& e)
{
    // A touch on the dark veil around the sheet closes it.
    if (! sheetBox().contains (e.position))
        close();
}

Button* SheetLayer::findButton (const juce::String& text) const
{
    if (text == "Done")
        return const_cast<Button*> (&done);
    if (page != nullptr)
        for (auto* b : page->buttons)
            if (b->getName() == text)
                return b;
    return nullptr;
}

SearchBox* SheetLayer::findSearch() const
{
    return page != nullptr ? page->search.get() : nullptr;
}

Segmented* SheetLayer::findSegmented (int index) const
{
    return page != nullptr && juce::isPositiveAndBelow (index, page->segments.size()) ? page->segments[index] : nullptr;
}
} // namespace splitmix::ui
