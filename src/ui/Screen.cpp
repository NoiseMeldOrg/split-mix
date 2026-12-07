#include "Screen.h"

#include "Help.h"
#include "../Parameters.h"

#include <SplitMixAssets.h>

namespace splitmix::ui
{
namespace id = splitmix::params::id;

namespace
{
// The message strip is never wider than 480 points, as in the mockup. A longer text wraps.
constexpr float messageWidth = 480.0f;

const char* const unitTitles[] { "Amp", "Room" };
// The Amp column, top to bottom: A/B Morph 90, Amp 214, Room send 102, Room 214, each 12 apart.
// The Mix column: the display 90, then Mix 554.
const float unitTop[] { 170.0f, 510.0f };   // the top of the Amp panel and of the Room panel
constexpr float topBandY = 68.0f, topBandHeight = 90.0f;
constexpr float ioPanelHeight = 656.0f;
constexpr float panelTop = 170.0f, panelHeight = 554.0f, unitHeight = 214.0f;
constexpr float sendPanelY = 396.0f, sendPanelHeight = 102.0f;

// One head for every panel (2026-12-05, design/README.md "The head of a panel"): In, A/B Morph,
// Amp, Room send, Room, Mix and Out. The head is a row 24 tall that starts 9 under the panel's
// top edge, so the middle of the name is 21 under the edge. The name, or the mark before it,
// starts 17 from the panel's left edge. A mark takes 8, then 7 to the name. A note follows the
// name after 8. Keys and values sit at the right, with their middle on the name's middle.
// The body starts 44 under the top edge in all seven panels: 8 under the tallest key in a head,
// the switch. What starts there is the thing you see: a bar, the A and B keys, the name row, the
// Clean and Amp labels. A row in the body goes from 13 inside the panel's left edge to 13 inside
// its right edge: the In and Out bars, the name row, the four tiles, the three mix bars.
constexpr float headTop = 9.0f, headHeight = 24.0f, headLeft = 17.0f, headMark = 15.0f, bodyTop = 44.0f;
// The name row of Amp and of Room: keys 36 tall, like A and B, with 4 of touch above and below.
constexpr float nameRowHeight = 36.0f, nameRowRadius = 18.0f, nameRowSlop = 4.0f;
// The four tiles of a panel, edge to edge: 13, 14 and 13 apart, 88.5 under the panel's top edge
// (8.5 under the name row).
constexpr float tileLeft[] { 153.0f, 234.0f, 316.0f, 397.0f };
constexpr float tileTop = 88.5f;
juce::Rectangle<float> headRow (float panelX, float panelY, float width, bool marked = false)
{
    return { panelX + headLeft + (marked ? headMark : 0.0f), panelY + headTop, width, headHeight };
}

int layerOfUnit (int unit) { return unit == 0 ? ampLayer : roomLayer; }
}

//==============================================================================
// The small value bubble above a control while it moves.
class Screen::Bubble final : public juce::Component,
                             private juce::Timer
{
public:
    explicit Bubble (Ui& u) : ui (u) { setInterceptsMouseClicks (false, false); }

    void show (juce::Point<float> topCentre, const juce::String& newText)
    {
        text = newText;
        const auto w = textWidth (ui.fonts().text (12.0f, 600), text) + 18.0f;
        setBounds (juce::Rectangle<float> (topCentre.x - w * 0.5f, topCentre.y, w, 23.0f).getSmallestIntegerContainer());
        setVisible (true);
        repaint();
        startTimer (900);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (ui.pal().ink);
        g.fillRoundedRectangle (b, 11.0f);
        drawText (g, ui.fonts().text (12.0f, 600), ui.pal().bg, text, b);
    }

private:
    void timerCallback() override
    {
        stopTimer();
        setVisible (false);
    }

    Ui& ui;
    juce::String text;
};

//==============================================================================
// A message at the top, centred over the preset name (at 342.7 since the header changed on
// 2026-12-04), so a short one hides no control. A touch goes through it.
class Screen::Toast final : public juce::Component,
                            private juce::Timer
{
public:
    explicit Toast (Ui& u) : ui (u) { setInterceptsMouseClicks (false, false); }

    static constexpr float presetCentre = 397.7f;   // the middle of the expanded preset bar (phase 5b)

    void show (const juce::String& newText, bool stay, float maxWidth, std::function<void()> tapAction = {})
    {
        text = newText;
        onTap = std::move (tapAction);
        setInterceptsMouseClicks (onTap != nullptr, false);
        const auto font = ui.fonts().text (12.0f, 500);
        const auto oneLine = textWidth (font, text) + 2.0f;
        const auto inner = juce::jmin (oneLine, maxWidth - 36.0f);
        const auto h = drawParagraph (nullptr, font, ui.pal().bg, text, { 0.0f, 0.0f, inner, 100.0f }, lineHeight);
        setBounds (juce::Rectangle<float> (presetCentre - (inner + 36.0f) * 0.5f, 12.0f, inner + 36.0f, h + 26.0f)
                       .getSmallestIntegerContainer());
        setVisible (true);
        repaint();
        stay ? stopTimer() : startTimer (5000);
    }

    void hide()
    {
        stopTimer();
        setVisible (false);
        setInterceptsMouseClicks (false, false);
        onTap = nullptr;
        text.clear();
    }

    const juce::String& getText() const noexcept { return text; }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onTap != nullptr && getLocalBounds().contains (e.getPosition()))
        {
            auto cb = std::move (onTap);
            hide();
            cb();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (ui.pal().ink);
        g.fillRoundedRectangle (b, juce::jmin (22.0f, b.getHeight() * 0.5f));
        drawParagraph (&g, ui.fonts().text (12.0f, 500), ui.pal().bg, text, b.reduced (18.0f, 13.0f), lineHeight, juce::Justification::centredTop);
    }

private:
    static constexpr float lineHeight = 15.6f;

    void timerCallback() override { hide(); }

    Ui& ui;
    juce::String text;
    std::function<void()> onTap;
};

//==============================================================================
// Help mode: this sheet of glass lies over everything and takes every touch, so nothing
// changes. It finds what is under the finger or the pointer, and the screen shows its text.
class Screen::HelpOverlay final : public juce::Component
{
public:
    explicit HelpOverlay (Screen& s) : screen (s) {}

    bool hitTest (int x, int y) override
    {
        // The Help button itself still works, to leave Help mode.
        return ! screen.helpButton.getShape().contains ((float) x, (float) y);
    }

    void mouseDown (const juce::MouseEvent& e) override { screen.showHelpFor (screen.helpTargetAt (e.position)); }
    void mouseDrag (const juce::MouseEvent& e) override { screen.showHelpFor (screen.helpTargetAt (e.position)); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        if (e.source.isMouse())
            screen.showHelpFor (screen.helpTargetAt (e.position));
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}

    void paint (juce::Graphics& g) override
    {
        if (auto* t = screen.helpTarget)
        {
            g.setColour (screen.pal().roomLine);
            g.drawRoundedRectangle (t->getFocusShape().expanded (4.0f), t->focusRadius() + 4.0f, 2.0f);
        }
    }

private:
    Screen& screen;
};

//==============================================================================
Screen::Unit::Unit (Ui& u) : flip (u), power (u), previous (u), name (u), next (u), open (u) {}

Screen::Screen (juce::AudioProcessorValueTreeState& s, Host& h)
    : apvts (s), hostRef (h), paramSet (s),
      noiseMeldLogo (juce::ImageCache::getFromMemory (SplitMixAssets::noisemeldlogo_png, SplitMixAssets::noisemeldlogo_pngSize)),
      logoButton (*this), nameButton (*this), presetPrev (*this), presetName (*this), presetNext (*this),
      undoButton (*this), redoButton (*this),
      helpButton (*this), settingsButton (*this), bypassButton (*this),
      morphA (*this), morphB (*this), morphValue (*this), morphFader (*this),
      display (*this),
      inputFader (*this, id::input, cleanLayer), outputFader (*this, id::output, -1),
      inputName (*this), outputName (*this),
      inMeter (*this), outMeter (*this),
      units { Unit (*this), Unit (*this) },
      ampFilterTile (*this, id::ampFilter, 44.0f, ampLayer), driveTile (*this, id::ampDrive, 44.0f, ampLayer),
      ampToneTile (*this, id::ampTone, 44.0f, ampLayer), cabTile (*this, id::ampCab, 44.0f, ampLayer),
      roomFilterTile (*this, id::roomFilter, 44.0f, roomLayer),
      sizeTile (*this, id::roomSize, 44.0f, roomLayer), distanceTile (*this, id::roomDistance, 44.0f, roomLayer),
      stretchTile (*this, id::roomStretch, 44.0f, roomLayer),
      cleanSendFader (*this, id::roomSendClean, cleanLayer),
      ampSendFader (*this, id::roomSendAmp, ampLayer),
      cleanSendValue (*this), ampSendValue (*this),
      matchButton (*this), bars (*this), sheets (*this)
{
    paramSet.slots = &hostRef.slots();
    setSize (width, height);
    setOpaque (true);

    // Keyboard focus. When the window gets the keyboard, JUCE gives focus to the first part
    // that wants it. That is the screen itself: it takes focus, shows nothing and uses no key,
    // so every key goes on to the DAW (the space bar still starts and stops the song).
    // The Tab key then steps from the screen to the controls. A click never moves focus to a
    // control (see Widget), so the plugin only uses the keyboard after the user tabs in.
    setWantsKeyboardFocus (true);

    helpOverlay = std::make_unique<HelpOverlay> (*this);
    toastBox = std::make_unique<Toast> (*this);
    menuLook.font = fontSet.text (14.0f);
    setLookAndFeel (&menuLook);

    build();
    layout();

    hostRef.localSettings().addChangeListener (this);
    juce::Desktop::getInstance().addDarkModeSettingListener (this);
    applyTheme();

    tick();
    startTimerHz (30);
}

Screen::~Screen()
{
    stopTimer();
    setLookAndFeel (nullptr);
    juce::Desktop::getInstance().removeDarkModeSettingListener (this);
    hostRef.localSettings().removeChangeListener (this);
}

void Screen::applyTheme()
{
    const auto theme = hostRef.localSettings().getTheme();
    const bool dark = theme == LocalSettings::Theme::dark
                      || (theme == LocalSettings::Theme::system && juce::Desktop::getInstance().isDarkModeActive());
    // A theme is a set of colors (light or dark) plus a surface style (Screen or Soft).
    palette = &splitmix::ui::palette (hostRef.localSettings().getStyle(), dark);
    shadowCache.clear();

    menuLook.setColour (juce::PopupMenu::backgroundColourId, pal().tile);
    menuLook.setColour (juce::PopupMenu::textColourId, pal().ink);
    menuLook.setColour (juce::PopupMenu::headerTextColourId, pal().muted);
    menuLook.setColour (juce::PopupMenu::highlightedBackgroundColourId, pal().ink);
    menuLook.setColour (juce::PopupMenu::highlightedTextColourId, pal().bg);
    repaint();
}

//==============================================================================
void Screen::build()
{
    const auto iconButton = [this] (Button& b, const char* help, const char* title, icons::Line icon, bool isInert)
    {
        b.radius = 22.0f;
        b.helpKey = help;
        b.inert = isInert;
        b.setTitle (title);
        b.onPaint = [this, icon, isInert] (juce::Graphics& g, const Button& self)
        {
            box::raised (g, shadowCache, pal(), self.box(), self.radius, self.isDown());
            icons::line (g, self.box().withSizeKeepingCentre (20.0f, 20.0f), icon, isInert ? pal().dim : pal().muted);
        };
        addAndMakeVisible (b);
    };

    // Header ---------------------------------------------------------------------
    nameButton.radius = 12.0f;
    nameButton.helpKey = "wm";
    nameButton.setTitle ("Split Mix");
    nameButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto b = self.box();
        // The logo's three waves move with the three layers. Bypassed, the name and the whole logo go gray.
        const bool bypassed = paramSet.bypass.on();
        icons::logo (g, { b.getX(), b.getY() + 2.0f, 40.0f, 40.0f }, bypassed ? pal().muted : pal().amp, logoWaves);
        drawText (g, fontSet.name (22.0f), bypassed ? pal().muted : pal().ink, "split mix",
                  b.withTrimmedLeft (50.0f).withWidth (140.0f), juce::Justification::centredLeft);
    };
    nameButton.onClick = [this] { openSheet (Sheet::about); };
    addAndMakeVisible (nameButton);

    presetPrev.radius = 22.0f;
    presetPrev.helpKey = "preset";
    presetPrev.setTitle ("Previous preset");
    presetPrev.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        icons::line (g, self.box().withSizeKeepingCentre (16.0f, 16.0f), icons::Line::left, self.isDown() ? pal().ink : pal().muted);
    };
    presetPrev.onClick = [this] { hostRef.session().stepPreset (-1); tick(); };
    addAndMakeVisible (presetPrev);

    presetName.radius = 18.0f;
    presetName.helpKey = "preset";
    presetName.setTitle ("Preset");
    presetName.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto b = self.box();
        const auto name = hostRef.session().getCurrentPresetName();
        const bool edited = hostRef.session().isCurrentPresetEdited();
        const auto font = fontSet.text (14.0f, 500);
        const auto dotGap = edited ? 14.0f : 0.0f;
        const auto maxTextW = b.getWidth() - 19.0f - dotGap - 8.0f;
        const auto w = juce::jmin (textWidth (font, name) + 1.0f, maxTextW);
        const auto total = w + dotGap + 7.0f + 12.0f;
        const auto left = b.getCentreX() - total * 0.5f;
        drawText (g, font, pal().ink, name, { left, b.getY(), w, b.getHeight() }, juce::Justification::centredLeft, true);
        float x = left + w;
        if (edited)
        {
            g.setColour (pal().amp);
            g.fillEllipse (x + 7.0f, b.getCentreY() - 3.5f, 7.0f, 7.0f);
            x += 14.0f;
        }
        icons::line (g, { x + 7.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f }, icons::Line::down, pal().muted);
    };
    presetName.onClick = [this] { openSheet (Sheet::presets); };
    // The quick save: Option or Cmd with a click (Alt or Ctrl on Windows and Linux) saves at once,
    // as Save in the Presets sheet does. A touch has no held key, so it opens the sheet.
    presetName.onAltClick = [this]
    {
        const auto msg = hostRef.session().savePreset();
        if (msg.isNotEmpty())
            toast (msg);
        tick();
    };
    addAndMakeVisible (presetName);

    presetNext.radius = 22.0f;
    presetNext.helpKey = "preset";
    presetNext.setTitle ("Next preset");
    presetNext.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        icons::line (g, self.box().withSizeKeepingCentre (16.0f, 16.0f), icons::Line::right, self.isDown() ? pal().ink : pal().muted);
    };
    presetNext.onClick = [this] { hostRef.session().stepPreset (1); tick(); };
    addAndMakeVisible (presetNext);

    undoButton.radius = 22.0f;
    undoButton.helpKey = "undo";
    undoButton.setTitle ("Undo");
    undoButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const bool ok = hostRef.session().canUndo();
        box::raised (g, shadowCache, pal(), self.box(), self.radius, ok && self.isDown());
        icons::line (g, self.box().withSizeKeepingCentre (20.0f, 20.0f), icons::Line::undo, ok ? pal().muted : pal().dim);
    };
    undoButton.onClick = [this]
    {
        if (hostRef.session().canUndo())
        {
            hostRef.session().undo();
            tick();
        }
    };
    addAndMakeVisible (undoButton);

    redoButton.radius = 22.0f;
    redoButton.helpKey = "redo";
    redoButton.setTitle ("Redo");
    redoButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const bool ok = hostRef.session().canRedo();
        box::raised (g, shadowCache, pal(), self.box(), self.radius, ok && self.isDown());
        icons::line (g, self.box().withSizeKeepingCentre (20.0f, 20.0f), icons::Line::redo, ok ? pal().muted : pal().dim);
    };
    redoButton.onClick = [this]
    {
        if (hostRef.session().canRedo())
        {
            hostRef.session().redo();
            tick();
        }
    };
    addAndMakeVisible (redoButton);

    helpButton.radius = 22.0f;
    helpButton.helpKey = "help";
    helpButton.setTitle ("Help");
    helpButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto font = fontSet.text (19.0f, 500);
        if (helpOn)
            look::filledText (g, *this, self, "?", font, pal().ink, pal().bg);
        else
            look::raisedText (g, *this, self, "?", font, pal().muted);
    };
    helpButton.onClick = [this] { setHelp (! helpOn); };
    addAndMakeVisible (helpButton);

    iconButton (settingsButton, "gear", "Settings", icons::Line::gear, false);
    settingsButton.onClick = [this] { openSheet (Sheet::settings); };

    bypassButton.radius = 22.0f;
    bypassButton.helpKey = "byp";
    bypassButton.setTitle ("Bypass");
    bypassButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        box::raised (g, shadowCache, pal(), self.box(), self.radius, self.isDown());
        // The button glows while the plugin is on.
        icons::line (g, self.box().withSizeKeepingCentre (20.0f, 20.0f), icons::Line::power, paramSet.bypass.on() ? pal().muted : pal().amp);
    };
    bypassButton.onClick = [this]
    {
        paramSet.bypass.toggle();
        tick();
    };
    addAndMakeVisible (bypassButton);

    // The Noise Meld logo, at the far right. Built last in the header, so the Tab key reaches it last.
    logoButton.radius = 13.0f;
    logoButton.helpKey = "nm";
    logoButton.setTitle ("Switch between light and dark");
    logoButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        box::raised (g, shadowCache, pal(), self.box(), self.radius, self.isDown());
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (noiseMeldLogo, self.box().withSizeKeepingCentre (26.0f, 26.0f), juce::RectanglePlacement::centred);
    };
    logoButton.onClick = [this]
    {
        // A tap switches between light and dark, whatever the setting was.
        hostRef.localSettings().setTheme (pal().dark ? LocalSettings::Theme::light : LocalSettings::Theme::dark);
        applyTheme();
    };
    addAndMakeVisible (logoButton);

    // In and Out: full-height bars (phase 5b), with the meter in them and the name under them ----
    const auto faderName = [this] (Button& b, Fader& f, const char* paramId, int layer)
    {
        const auto& info = control (paramId);
        b.radius = 12.0f;
        b.helpKey = "lab_io";
        b.setTitle (juce::String (info.label) + ": steps, reset and MIDI learn");
        b.onClick = [this, paramId] { openSheet (Sheet::tile, paramId); };
        b.onPaint = [this, &f, paramId, layer] (juce::Graphics& g, const Button& self)
        {
            const auto& p = self.pal();
            const auto& c = control (paramId);
            const auto area = self.box();
            const auto font = fontSet.text (14.0f, 500);
            const juce::String name (c.label);
            const auto w = textWidth (font, name);
            const auto left = area.getCentreX() - (w + 4.0f + 10.0f) * 0.5f;
            drawText (g, font, p.ink, name, { left, area.getY() + 1.5f, w + 1.0f, 18.0f }, juce::Justification::centredLeft);
            icons::line (g, { left + w + 4.0f, area.getY() + 5.5f, 10.0f, 10.0f }, icons::Line::down, p.muted);
            const auto value = valueText (c, f.shownReal());
            drawValue (g, p, fontSet, value, { area.getX() - 10.0f, area.getY() + 25.5f, area.getWidth() + 20.0f, 15.0f }, layer);
        };
        addAndMakeVisible (f);
        addAndMakeVisible (b);
    };

    faderName (inputName, inputFader, id::input, cleanLayer);
    inMeter.helpKey = "input";   // the number under the bar belongs to the bar
    inMeter.valueLayer = cleanLayer;
    inMeter.setTitle ("Input level: the loudest moment.");
    inputFader.setMeter (&inMeter);
    addAndMakeVisible (inMeter);

    // A/B Morph panel (above Amp, phase 5b) ------------------------------------------
    const auto sideButton = [this] (Button& b, int side, const char* label)
    {
        b.radius = 18.0f;
        b.helpKey = "ab";
        b.setSlop (0.0f, 4.0f);
        b.setTitle (juce::String ("Select ") + label);
        b.onPaint = [this, side, label] (juce::Graphics& g, const Button& self)
        {
            const auto font = fontSet.text (14.0f, 600);
            if (hostRef.session().getHeardSide() == side)
                look::filledText (g, *this, self, label, font, pal().ink, pal().bg);
            else
                look::raisedText (g, *this, self, label, font, pal().muted);
        };
        b.onClick = [this, side]
        {
            const int cur = hostRef.session().getHeardSide();
            const float targetM = side == 1 ? 1.0f : 0.0f;
            if (side == cur)
            {
                if (std::abs (paramSet.abMorph.norm() - targetM) > 0.004f)
                    hostRef.session().setEditSide (side, true);
                else
                    hostRef.session().setEditSide (1 - side, true);
            }
            else
            {
                hostRef.session().setEditSide (side, true);
            }
            tick();
        };
        addAndMakeVisible (b);
    };

    morphValue.radius = 10.0f;
    morphValue.helpKey = "abm";
    morphValue.setSlop (8.0f, 13.0f, 8.0f, 7.0f);
    morphValue.setTitle ("A/B morph: exact steps and MIDI learn");
    morphValue.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto& p = self.pal();
        const auto b = self.box();
        const auto text = valueText (control (id::abMorph), paramSet.abMorph.real());
        if (p.valueWindows)
        {
            const auto font = fontSet.text (12.0f, 600);
            const auto w = textWidth (font, text) + 18.0f;
            const juce::Rectangle<float> line (b.getRight() - w, b.getCentreY() - 7.5f, w, 15.0f);
            drawValue (g, p, fontSet, text, line, -1);
        }
        else
        {
            drawText (g, fontSet.text (12.0f, 500), p.muted, text, b.withTrimmedRight (9.0f), juce::Justification::centredRight);
        }
    };
    morphValue.onClick = [this] { openSheet (Sheet::tile, id::abMorph); };
    addAndMakeVisible (morphValue);

    sideButton (morphA, 0, "A");
    addAndMakeVisible (morphFader);
    sideButton (morphB, 1, "B");

    // The display above Mix (phase 5b) -----------------------------------------------
    addAndMakeVisible (display);

    // The Amp and Room panels -------------------------------------------------------
    for (int u = 0; u < 2; ++u)
    {
        auto& unit = units[(size_t) u];
        const auto layer = layerOfUnit (u);
        const juce::String what (u == 0 ? "amp" : "room");
        const auto on = [this, u] () -> Param& { return u == 0 ? paramSet.ampOn : paramSet.roomOn; };
        const auto flipped = [this, u] () -> Param& { return u == 0 ? paramSet.ampFlip : paramSet.roomFlip; };
        const auto model = [this, u] () -> Param& { return u == 0 ? paramSet.ampModel : paramSet.roomModel; };

        unit.flip.radius = 14.0f;
        unit.flip.helpKey = "flip_" + what;
        unit.flip.setSlop (3.0f, 11.0f, 3.0f, 5.0f);
        unit.flip.setTitle ("Flip the " + what + " sound upside down");
        unit.flip.onPaint = [this, flipped] (juce::Graphics& g, const Button& self)
        {
            const auto font = fontSet.text (12.0f, 500);
            if (flipped().on())
                look::filledText (g, *this, self, "Flip", font, pal().ink, pal().bg);
            else
                look::raisedText (g, *this, self, "Flip", font, pal().muted);
        };
        unit.flip.onClick = [this, flipped] { flipped().toggle(); tick(); };
        addAndMakeVisible (unit.flip);

        unit.power.radius = 15.0f;
        unit.power.helpKey = "pwr_" + what;
        unit.power.setSlop (6.0f, 10.0f, 6.0f, 4.0f);
        unit.power.setTitle ("Turn the " + what + " on or off");
        unit.power.onPaint = [this, layer] (juce::Graphics& g, const Button& self)
        {
            box::toggle (g, shadowCache, pal(), self.box(), paramSet.panelOn (layer), pal().layer (layer));
        };
        unit.power.onClick = [this, on, u, layer]
        {
            // Nothing plays in the slot: the switch opens the list instead.
            if (! paramSet.slotPlays (layer))
            {
                openSheet (u == 0 ? Sheet::chooseAmp : Sheet::chooseRoom);
                return;
            }
            on().toggle();
            const bool nowOn = on().on();
            toast (u == 0 ? (nowOn ? "The amp is on." : "The amp is off.")
                          : (nowOn ? "The room is on." : "The room is off, so that layer is silent."));
            tick();
        };
        addAndMakeVisible (unit.power);

        const auto count = u == 0 ? splitmix::params::numBuiltInAmps : splitmix::params::numBuiltInRooms;
        const auto stepButton = [this, model, what, count] (Button& b, int direction)
        {
            b.radius = nameRowRadius;
            b.setSlop (0.0f, nameRowSlop);
            b.helpKey = "step";
            b.setTitle (juce::String (direction < 0 ? "Previous" : "Next") + " built-in " + what);
            b.onPaint = [this, direction] (juce::Graphics& g, const Button& self)
            {
                box::raised (g, shadowCache, pal(), self.box(), self.radius, self.isDown());
                icons::line (g, self.box().withSizeKeepingCentre (14.0f, 14.0f), direction < 0 ? icons::Line::left : icons::Line::right, pal().muted);
            };
            b.onClick = [this, model, direction, count]
            {
                model().setReal ((float) ((model().index() + direction + count) % count));
                tick();
            };
            addAndMakeVisible (b);
        };

        stepButton (unit.previous, -1);

        unit.name.radius = nameRowRadius;
        unit.name.setSlop (0.0f, nameRowSlop);
        unit.name.helpKey = "name_" + what;
        unit.name.setTitle ("Choose the " + what);
        unit.name.onPaint = [this, layer, on] (juce::Graphics& g, const Button& self)
        {
            const auto b = self.box();
            box::raised (g, shadowCache, pal(), b, self.radius, self.isDown());
            using Status = host::Slots::Status;
            const auto status = hostRef.slots().getSlotInfo (layer).status;
            const bool empty = status == Status::empty, warn = status == Status::missing || status == Status::failed;
            // Empty: what to do, in plain gray. Missing or not loaded: the name in the warning red.
            const auto font = fontSet.text (14.0f, empty ? 400 : 500);
            const auto name = unitName (layer);
            const auto w = juce::jmin (textWidth (font, name) + 1.0f, b.getWidth() - 28.0f - 19.0f);
            const auto left = b.getCentreX() - (w + 7.0f + 12.0f) * 0.5f;
            const auto colour = warn ? pal().red : empty || ! on().on() ? pal().muted : pal().ink;
            drawText (g, font, colour, name, { left, b.getY(), w, b.getHeight() }, juce::Justification::centredLeft, true);
            icons::line (g, { left + w + 7.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f }, icons::Line::down, pal().muted);
        };
        unit.name.onClick = [this, u] { openSheet (u == 0 ? Sheet::chooseAmp : Sheet::chooseRoom); };
        addAndMakeVisible (unit.name);

        stepButton (unit.next, 1);

        // The user's own plugin: its own window.
        unit.open.radius = nameRowRadius;
        unit.open.setSlop (0.0f, nameRowSlop);
        unit.open.helpKey = "open";
        unit.open.setTitle ("Open the " + what + " plugin's own window");
        unit.open.onPaint = [this] (juce::Graphics& g, const Button& self)
        {
            look::raisedText (g, *this, self, "Open plugin", fontSet.text (14.0f, 500), pal().ink);
        };
        unit.open.onClick = [this, layer] { hostRef.slots().openPluginWindow (layer); };
        addChildComponent (unit.open);

        if (u == 0)
        {
            for (auto* t : { &ampFilterTile, &driveTile, &ampToneTile, &cabTile })
            {
                t->radius = 17.0f;
                addAndMakeVisible (*t);
            }

            // Room send panel (phase 5c): two pre-fader throw faders (Clean and Amp) with value pills.
            addAndMakeVisible (cleanSendFader);
            addAndMakeVisible (ampSendFader);
            const auto sendPill = [this] (Button& b, ThrowFader& f, const char* paramId, int sendLayer)
            {
                const auto& info = control (paramId);
                b.radius = 10.0f;
                b.helpKey = info.help;
                b.helpUsesFocusBox = true;
                b.setSlop (8.0f, 25.0f, 8.0f, 0.0f);
                b.setTitle (juce::String (info.longLabel) + ": exact steps and MIDI learn");
                b.onPaint = [this, &f, paramId, sendLayer] (juce::Graphics& g, const Button& self)
                {
                    const auto& p = self.pal();
                    const auto pillBox = self.box();
                    const auto text = valueText (control (paramId), f.shownReal());
                    const bool dim = f.isQuiet();
                    if (p.valueWindows)
                    {
                        const auto font = fontSet.text (12.0f, 600);
                        const auto w = textWidth (font, text) + 18.0f;
                        const juce::Rectangle<float> line (pillBox.getRight() - w, pillBox.getCentreY() - 7.5f, w, 15.0f);
                        drawValue (g, p, fontSet, text, line, sendLayer, dim ? ValueTone::dim : ValueTone::normal);
                    }
                    else
                    {
                        drawText (g, fontSet.text (12.0f, 500), dim ? p.dim : p.muted, text, pillBox.withTrimmedRight (8.0f), juce::Justification::centredRight);
                    }
                };
                b.onClick = [this, paramId]
                {
                    openSheet (Sheet::tile, paramId);
                };
                addAndMakeVisible (b);
            };
            sendPill (cleanSendValue, cleanSendFader, id::roomSendClean, cleanLayer);
            sendPill (ampSendValue, ampSendFader, id::roomSendAmp, ampLayer);
        }
        else
        {
            for (auto* t : { &roomFilterTile, &sizeTile, &distanceTile, &stretchTile })
            {
                t->radius = 17.0f;
                addAndMakeVisible (*t);
            }
        }
    }

    // Mix --------------------------------------------------------------------------
    matchButton.radius = 16.0f;
    matchButton.onMixScreen = true;
    matchButton.helpKey = "match";
    matchButton.setSlop (0.0f, 6.0f);
    matchButton.setTitle ("Level match");
    matchButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto& p = self.pal();
        const auto b = self.box();
        const juce::Rectangle<float> sw (b.getRight() - 54.0f, b.getY() + 1.0f, 54.0f, 30.0f);
        box::toggle (g, shadowCache, p, sw, paramSet.levelMatch.on(), p.ink);

        const auto font = fontSet.text (14.0f, 500);
        const juce::String label ("Level match");
        const auto w = textWidth (font, label) + 1.0f;
        const auto labelLeft = sw.getX() - 9.0f - w;
        drawText (g, font, p.ink, label, { labelLeft, b.getY(), w, b.getHeight() }, juce::Justification::centredLeft);
        // The small number shows the gain that Level match adds.
        drawText (g, fontSet.text (12.0f), p.muted, shownMatch, { b.getX(), b.getY(), labelLeft - 9.0f - b.getX(), b.getHeight() }, juce::Justification::centredRight);
    };
    matchButton.onClick = [this]
    {
        // A tap hands Level match's gain to Output (off) or takes it back (on), so the level does
        // not jump (Michael, 2026-12-02). Only a tap does this: a DAW that automates the switch
        // just switches. Output's own range can leave a small jump, and the message says so.
        const bool turningOff = paramSet.levelMatch.on();
        const auto gain = hostRef.levelMatchDb();
        const auto wanted = paramSet.output.real() + (turningOff ? gain : -gain);
        const auto got = juce::jlimit (paramSet.output.toReal (0.0f), paramSet.output.toReal (1.0f), wanted);
        hostRef.session().beginUndoGroup();
        paramSet.output.setReal (got);
        paramSet.levelMatch.toggle();
        hostRef.session().endUndoGroup();

        auto text = turningOff ? "Level match is off. Output took over its " + decibelText (gain) + ", so the level stays the same."
                               : "Level match is on. Output gave back " + decibelText (gain) + ", so the level stays the same.";
        if (std::abs (wanted - got) > 0.05f)
            text = text.upToLastOccurrenceOf (", so", false, false)
                 + ". Output reached its limit, so the level changes by " + juce::String (std::abs (wanted - got), 1) + " dB.";
        toast (text);
        tick();
    };
    addAndMakeVisible (matchButton);

    bars.addTo (*this);

    // Out --------------------------------------------------------------------------
    faderName (outputName, outputFader, id::output, -1);
    outMeter.helpKey = "output";
    outMeter.setTitle ("Output level: the loudest moment.");
    outputFader.setMeter (&outMeter);
    addAndMakeVisible (outMeter);

    // The Tab key steps through the controls in the order of the sound, as built above.
    int order = 1;
    for (auto* child : getChildren())
        child->setExplicitFocusOrder (order++);

    // On top of everything: the sheets, Help mode, and the message strip.
    addChildComponent (sheets);
    addChildComponent (*helpOverlay);
    addChildComponent (*toastBox);
}

void Screen::layout()
{
    // The header (phase 5b Candidate D, measured in design/mockup/built/1-plugin.html):
    // Split Mix logo and name lead, then the expanded preset bar (344 wide), then Undo/Redo,
    // Help/Settings, Bypass, and the Noise Meld logo at the far right.
    nameButton.place ({ 24.0f, 12.0f, 153.4f, 44.0f });
    presetPrev.place ({ 227.7f, 12.0f, 44.0f, 44.0f });
    presetName.place ({ 271.7f, 12.0f, 252.0f, 44.0f });
    presetNext.place ({ 523.7f, 12.0f, 44.0f, 44.0f });
    undoButton.place ({ 618.0f, 12.0f, 44.0f, 44.0f });
    redoButton.place ({ 668.0f, 12.0f, 44.0f, 44.0f });
    helpButton.place ({ 726.0f, 12.0f, 44.0f, 44.0f });
    settingsButton.place ({ 776.0f, 12.0f, 44.0f, 44.0f });
    bypassButton.place ({ 834.0f, 12.0f, 44.0f, 44.0f });
    logoButton.place ({ 892.0f, 12.0f, 44.0f, 44.0f });

    // A/B Morph panel (above Amp) and Scope/Blend display (above Mix).
    morphValue.place ({ 409.0f, 77.0f, 56.0f, 24.0f });
    // A and B are 36 tall and start at the body's top. The slider's track (26) has its middle on
    // theirs; its touch box is 44 tall, so it starts 4 above them.
    morphA.place ({ 153.0f, topBandY + bodyTop, 44.0f, 36.0f });
    morphFader.place ({ 205.0f, topBandY + bodyTop - 4.0f, 208.0f, 44.0f });
    morphB.place ({ 421.0f, topBandY + bodyTop, 44.0f, 36.0f });
    display.place ({ 490.0f, topBandY, 330.0f, topBandHeight });

    // Full-height In and Out rails (y = 68..724), measured in design/mockup/built/1-plugin.html.
    inputFader.place ({ 37.0f, topBandY + bodyTop, 78.0f, 524.0f });
    inMeter.place ({ 36.0f, 691.0f, 80.0f, 21.0f });
    inputName.place ({ 37.0f, 642.0f, 78.0f, 44.0f });
    outputFader.place ({ 845.0f, topBandY + bodyTop, 78.0f, 524.0f });
    outMeter.place ({ 844.0f, 691.0f, 80.0f, 21.0f });
    outputName.place ({ 845.0f, 642.0f, 78.0f, 44.0f });

    for (int u = 0; u < 2; ++u)
    {
        auto& unit = units[(size_t) u];
        const auto y = unitTop[u];
        // Both keys have their middle on the middle of the panel's name (21 under the top edge).
        unit.flip.place ({ 355.6f, y + 7.0f, 45.4f, 28.0f });
        unit.power.place ({ 411.0f, y + 6.0f, 54.0f, 30.0f });
    }
    placeUnits();

    int i = 0;
    for (auto* t : { &ampFilterTile, &driveTile, &ampToneTile, &cabTile })
        t->place ({ tileLeft[i++], unitTop[0] + tileTop, 68.0f, 68.0f });
    i = 0;
    for (auto* t : { &roomFilterTile, &sizeTile, &distanceTile, &stretchTile })
        t->place ({ tileLeft[i++], unitTop[1] + tileTop, 68.0f, 68.0f });

    // Room send panel (phase 5c): non-overlapping 44 pt touch zones (value pills y=415..459 via top slop, throws y=459..503).
    // A throw's track is 26 tall, as the A/B Morph slider's, at y=463..489.
    cleanSendFader.place ({ 153.0f, 459.0f, 150.0f, 44.0f });
    ampSendFader.place ({ 315.0f, 459.0f, 150.0f, 44.0f });
    cleanSendValue.place ({ 247.0f, 440.0f, 56.0f, 19.0f });
    ampSendValue.place ({ 409.0f, 440.0f, 56.0f, 19.0f });
    // Level match: a 32 tall key with its middle on the middle of "Mix" (the mockup's is 24 tall
    // with 10 of touch above and below; this one is 32 with 6, the same 44).
    matchButton.place ({ 600.0f, panelTop + headTop + headHeight * 0.5f - 16.0f, 207.0f, 32.0f });
    bars.layout();

    sheets.setBounds (getLocalBounds());
    helpOverlay->setBounds (getLocalBounds());
}

//==============================================================================
// The name row of a panel, as in the mockup's seven states: the arrows only for the built-in
// sounds, "Open plugin" only for the user's plugin, and the name wide for the rest.
void Screen::placeUnits()
{
    using Status = host::Slots::Status;
    for (int u = 0; u < 2; ++u)
    {
        auto& unit = units[(size_t) u];
        const auto y = unitTop[u];
        const auto info = hostRef.slots().getSlotInfo (layerOfUnit (u));
        const bool builtIn = info.source == Source::builtIn;
        const bool plugin = info.source == Source::plugin && info.status == Status::playing;

        unit.previous.setVisible (builtIn);
        unit.next.setVisible (builtIn);
        unit.open.setVisible (plugin);
        if (builtIn)
        {
            unit.previous.place ({ 153.0f, y + bodyTop, 44.0f, nameRowHeight });
            unit.name.place ({ 205.0f, y + bodyTop, 208.0f, nameRowHeight });   // as wide as the A/B Morph slider, 8 from each arrow
            unit.next.place ({ 421.0f, y + bodyTop, 44.0f, nameRowHeight });
        }
        else if (plugin)
        {
            unit.name.place ({ 153.0f, y + bodyTop, 197.1f, nameRowHeight });
            unit.open.place ({ 358.1f, y + bodyTop, 106.9f, nameRowHeight });
        }
        else
        {
            unit.name.place ({ 153.0f, y + bodyTop, 312.0f, nameRowHeight });
        }
        unit.name.repaint();
    }
}

juce::String Screen::unitName (int layer) const
{
    using Status = host::Slots::Status;
    const auto info = hostRef.slots().getSlotInfo (layer);
    if (info.status == Status::empty)
        return layer == ampLayer ? "Choose an amp" : "Choose a room";
    if (info.source == Source::builtIn)
    {
        const auto choices = layer == ampLayer ? splitmix::params::ampModelChoices() : splitmix::params::roomModelChoices();
        const auto maxReal = layer == ampLayer ? splitmix::params::numBuiltInAmps : splitmix::params::numBuiltInRooms;
        const auto rawIdx = layer == ampLayer ? paramSet.ampModel.index() : paramSet.roomModel.index();
        return choices[juce::jlimit (0, maxReal - 1, rawIdx)];
    }
    if (info.status == Status::failed && info.source == Source::plugin)
        return "Could not load " + info.name;
    return info.name;
}

juce::String Screen::unitNote (int layer) const
{
    const auto m = paramSet.abMorph.norm();
    if (hostRef.session().hasSideB() && m > 0.004f && m < 0.996f)
    {
        const auto other = hostRef.session().getOtherSlotName (layer);
        if (other.isNotEmpty() && other != unitName (layer))
            return "with " + other;
    }

    using Status = host::Slots::Status;
    const auto info = hostRef.slots().getSlotInfo (layer);
    const auto stereo = layer == ampLayer && paramSet.ampStereo.on() ? juce::String (", stereo") : juce::String();
    switch (info.status)
    {
        case Status::empty:   return {};
        case Status::missing: return "Not installed";
        case Status::failed:  return "It did not load";
        case Status::loading: return "Loading";
        case Status::playing: break;
    }
    if (! paramSet.panelOn (layer))
        return "Off";
    if (info.source == Source::file)
        return "From a file" + stereo;
    if (info.source == Source::plugin)
    {
        // "Universal Audio (UADx)" reads as "Universal Audio", so the delay still fits after it.
        auto maker = info.maker;
        if (maker.endsWithChar (')') && maker.containsChar ('('))
            maker = maker.upToLastOccurrenceOf ("(", false, false).trim();
        if (info.latencyMs > host::Slots::Info::maxLinedUpMs)   // review finding 14
            return maker + ", adds " + juce::String (info.latencyMs / 1000.0, 1) + " s, too long to line up";
        return maker + (info.latencyMs >= 0.05 ? ", adds " + juce::String (info.latencyMs, 1) + " ms" : juce::String());
    }
    return "Built in" + stereo;
}

void Screen::paint (juce::Graphics& g)
{
    const auto& p = pal();
    g.fillAll (p.bg);

    // The preset bar's shared groove sits behind its three buttons (prev, name, next).
    box::inset (g, shadowCache, p, { 225.7f, 12.0f, 344.0f, 44.0f }, 22.0f);

    // The panels: pressed into the surface (Soft), or flat plates with hard edges (Screen).
    // Four uninterrupted columns from y = 68 to y = 724: IN | A/B Morph + AMP/ROOM | Scope + MIX | OUT.
    const auto radius = p.screen() ? 18.0f : 22.0f;
    box::panel (g, shadowCache, p, { 24.0f, topBandY, 104.0f, ioPanelHeight }, radius);
    box::panel (g, shadowCache, p, { 140.0f, topBandY, 338.0f, topBandHeight }, radius);
    box::panel (g, shadowCache, p, { 140.0f, unitTop[0], 338.0f, unitHeight }, radius);
    box::panel (g, shadowCache, p, { 140.0f, sendPanelY, 338.0f, sendPanelHeight }, radius);
    box::panel (g, shadowCache, p, { 140.0f, unitTop[1], 338.0f, unitHeight }, radius);
    if (p.screen())
        box::darkScreen (g, shadowCache, p, mixScreenPalette (p.dark).bg, mixScreenPalette (p.dark).edge, { 490.0f, panelTop, 330.0f, panelHeight }, radius);
    else
        box::panel (g, shadowCache, p, { 490.0f, panelTop, 330.0f, panelHeight }, radius);
    box::panel (g, shadowCache, p, { 832.0f, topBandY, 104.0f, ioPanelHeight }, radius);

    // The panel names: Unbounded in capitals (Screen), or plain text (Soft). All in the text color.
    const auto titleFont = p.screen() ? fontSet.title (12.0f) : fontSet.text (14.0f, 500);
    const auto titleText = [&] (const char* name) { return p.screen() ? juce::String (name).toUpperCase() : juce::String (name); };
    const auto titleColour = p.ink;
    // Every panel's name sits in the same place: see headRow at the top of this file.
    drawText (g, titleFont, titleColour, titleText ("In"),        headRow (24.0f, topBandY, 60.0f), juce::Justification::centredLeft);
    drawText (g, titleFont, titleColour, titleText ("A/B Morph"), headRow (140.0f, topBandY, 160.0f), juce::Justification::centredLeft);
    drawText (g, titleFont, titleColour, titleText ("Out"),       headRow (832.0f, topBandY, 60.0f), juce::Justification::centredLeft);
    drawText (g, titleFont, p.screen() ? mixScreenPalette (p.dark).ink : p.ink, titleText ("Mix"), headRow (490.0f, panelTop, 60.0f), juce::Justification::centredLeft);

    // A head with a mark before its name, and a note after it. It returns where the note starts.
    const auto markedHead = [&] (float panelY, const juce::String& name, juce::Colour nameColour, const juce::String& note, juce::Colour noteColour, float noteRight)
    {
        const auto row = headRow (140.0f, panelY, 160.0f, true);
        drawText (g, titleFont, nameColour, name, row, juce::Justification::centredLeft);
        const auto noteLeft = row.getX() + textWidth (titleFont, name) + 8.0f;
        drawText (g, fontSet.text (12.0f), noteColour, note, { noteLeft, row.getY(), noteRight - noteLeft, row.getHeight() }, juce::Justification::centredLeft, true);
    };

    // Amp and Room: a dot in the panel's color, the name, and what is loaded.
    for (int u = 0; u < 2; ++u)
    {
        const auto layer = layerOfUnit (u);
        const bool on = paramSet.panelOn (layer);
        const auto row = headRow (140.0f, unitTop[u], 8.0f);

        g.setColour (on ? p.layer (layer) : p.dim);
        g.fillEllipse (row.getX(), row.getCentreY() - 4.0f, 8.0f, 8.0f);
        markedHead (unitTop[u], titleText (unitTitles[u]), p.ink, unitNote (layer), p.muted, 347.6f);
    }

    // Room send panel (phase 5c): the head (an arrow, the name, and "pre-fader" as its note),
    // then the Clean and Amp throw labels.
    {
        const bool roomOn = paramSet.panelOn (roomLayer);
        const bool ampOn = paramSet.panelOn (ampLayer);
        // The arrow is drawn in a 12 box around the 8 wide mark, so it is 2 to the left of it.
        const auto row = headRow (140.0f, sendPanelY, 8.0f);
        icons::line (g, { row.getX() - 2.0f, row.getCentreY() - 6.0f, 12.0f, 12.0f }, icons::Line::into, roomOn ? p.roomLine : p.dim);
        markedHead (sendPanelY, titleText ("Room send"), roomOn ? p.ink : p.dim,
                    roomOn ? "pre-fader" : "Room is off", roomOn ? p.muted : p.dim, 465.0f);

        // Clean throw label (left)
        g.setColour (roomOn ? p.clean : p.dim);
        g.fillEllipse (153.0f, 446.5f, 6.0f, 6.0f);
        drawText (g, fontSet.text (12.0f, 500), roomOn ? p.ink : p.dim, "Clean",
                  { 165.0f, 440.0f, 76.0f, 19.0f }, juce::Justification::centredLeft);

        // Amp throw label (right)
        const bool ampThrowOn = roomOn && ampOn;
        g.setColour (ampThrowOn ? p.amp : p.dim);
        g.fillEllipse (315.0f, 446.5f, 6.0f, 6.0f);
        drawText (g, fontSet.text (12.0f, 500), ampThrowOn ? p.ink : p.dim, "Amp",
                  { 327.0f, 440.0f, 76.0f, 19.0f }, juce::Justification::centredLeft);
    }
}

// The screen uses no key of its own, so the space bar and the rest go on to the DAW.
// One exception: while a sheet is open, the Tab key must not walk through the controls
// under the dark veil. It goes to the sheet.
bool Screen::keyPressed (const juce::KeyPress& key)
{
    if (sheets.isOpen() && key.isKeyCode (juce::KeyPress::tabKey))
    {
        sheets.focusFirstControl();
        return true;
    }
    return false;
}

//==============================================================================
juce::String Screen::stateSignature() const
{
    auto& p = paramSet;
    auto& ses = hostRef.session();
    juce::String s;
    s << (int) p.bypass.on() << (int) p.ampOn.on() << (int) p.roomOn.on() << (int) p.ampFlip.on() << (int) p.roomFlip.on()
      << (int) p.ampStereo.on() << p.ampModel.index() << p.roomModel.index() << (int) p.levelMatch.on()
      << (int) helpOn << "|" << ses.getSessionChangeCount() << "|" << ses.getHeardSide() << "|" << (int) ses.hasSideB()
      << "|" << (int) ses.canUndo() << (int) ses.canRedo() << "|" << (int) ses.isCurrentPresetEdited();
    return s;
}

void Screen::tick()
{
    firstStartStep (isShowing());

    const auto in = hostRef.takePeaks (false);
    const auto out = hostRef.takePeaks (true);
    inMeter.push (in[0], in[1], hostRef.numChannels (false));
    outMeter.push (out[0], out[1], hostRef.numChannels (true));

    // Live morphed display values (phase 5b): continuous bars, faders and tiles glide smoothly
    // between A and B while morph is away from the active editing side.
    morphFader.refresh();
    auto& ses = hostRef.session();
    const float m = paramSet.abMorph.norm();
    const bool hasB = ses.hasSideB();
    const int editSide = ses.getHeardSide();
    const bool showMorphed = hasB && ((editSide == 0 && m > 0.004f) || (editSide == 1 && m < 0.996f));
    if (showMorphed)
    {
        const auto morphReal = [&ses, m] (const char* pid, bool log2Interp = false) -> float
        {
            const float a = ses.getSideParamValue (0, pid);
            const float b = ses.getSideParamValue (1, pid);
            if (log2Interp)
            {
                const float la = std::log2 (juce::jlimit (0.5f, 2.0f, a / 100.0f));
                const float lb = std::log2 (juce::jlimit (0.5f, 2.0f, b / 100.0f));
                return 100.0f * std::pow (2.0f, la + (lb - la) * m);
            }
            return a + (b - a) * m;
        };
        inputFader.setDisplayReal (morphReal (id::input));
        outputFader.setDisplayReal (morphReal (id::output));
        ampFilterTile.setDisplayReal (morphReal (id::ampFilter));
        driveTile.setDisplayReal (morphReal (id::ampDrive));
        ampToneTile.setDisplayReal (morphReal (id::ampTone));
        roomFilterTile.setDisplayReal (morphReal (id::roomFilter));
        sizeTile.setDisplayReal (morphReal (id::roomSize));
        distanceTile.setDisplayReal (morphReal (id::roomDistance));
        stretchTile.setDisplayReal (morphReal (id::roomStretch, true));
        cleanSendFader.setDisplayReal (morphReal (id::roomSendClean));
        ampSendFader.setDisplayReal (morphReal (id::roomSendAmp));
        bars.setDisplayLevels (
            std::array<float, 3> {
                morphReal (id::cleanLevel) / 100.0f,
                morphReal (id::ampLevel) / 100.0f,
                morphReal (id::roomLevel) / 100.0f
            },
            std::array<float, 3> {
                morphReal (id::cleanPan),
                morphReal (id::ampPan),
                morphReal (id::roomPan)
            });
    }
    else
    {
        inputFader.setDisplayReal (std::nullopt);
        outputFader.setDisplayReal (std::nullopt);
        ampFilterTile.setDisplayReal (std::nullopt);
        driveTile.setDisplayReal (std::nullopt);
        ampToneTile.setDisplayReal (std::nullopt);
        roomFilterTile.setDisplayReal (std::nullopt);
        sizeTile.setDisplayReal (std::nullopt);
        distanceTile.setDisplayReal (std::nullopt);
        stretchTile.setDisplayReal (std::nullopt);
        cleanSendFader.setDisplayReal (std::nullopt);
        ampSendFader.setDisplayReal (std::nullopt);
        bars.setDisplayLevels (std::nullopt);
    }

    // Incrementally repaint only the morph readout pill (and panel header notes on boundary cross)
    // instead of repainting the entire 960x736 screen on every 0.1% step of DAW automation.
    const auto morphText = valueText (control (id::abMorph), paramSet.abMorph.real());
    if (morphText != shownMorphText)
    {
        shownMorphText = morphText;
        morphValue.repaint();
    }
    const auto morphNotes = unitNote (ampLayer) + "|" + unitNote (roomLayer);
    if (morphNotes != shownMorphNotes)
    {
        shownMorphNotes = morphNotes;
        repaint (juce::Rectangle<float> (140.0f, unitTop[0], 338.0f, 44.0f).getSmallestIntegerContainer());
        repaint (juce::Rectangle<float> (140.0f, unitTop[1], 338.0f, 44.0f).getSmallestIntegerContainer());
    }

    inputFader.refresh();
    outputFader.refresh();
    // The names under the faders show the gain: redraw them when it changes.
    const auto gains = juce::String (inputFader.shownReal(), 2) + "|" + juce::String (outputFader.shownReal(), 2);
    if (gains != shownGains)
    {
        shownGains = gains;
        inputName.repaint();
        outputName.repaint();
    }
    for (auto* t : { &ampFilterTile, &driveTile, &ampToneTile, &cabTile, &roomFilterTile, &sizeTile, &distanceTile, &stretchTile })
        t->refresh();
    for (auto* t : { &ampFilterTile, &driveTile, &ampToneTile, &cabTile })
        t->setQuiet (! paramSet.panelOn (ampLayer));
    for (auto* t : { &roomFilterTile, &sizeTile, &distanceTile, &stretchTile })
        t->setQuiet (! paramSet.panelOn (roomLayer));

    const bool roomOnNow = paramSet.panelOn (roomLayer);
    cleanSendFader.setQuiet (! roomOnNow);
    ampSendFader.setQuiet (! roomOnNow || ! paramSet.panelOn (ampLayer));
    cleanSendFader.refresh();
    ampSendFader.refresh();
    const auto sendText = juce::String (cleanSendFader.shownReal(), 1) + "|" + juce::String (ampSendFader.shownReal(), 1)
                        + "|" + juce::String ((int) cleanSendFader.isQuiet()) + juce::String ((int) ampSendFader.isQuiet());
    if (sendText != shownSendText)
    {
        shownSendText = sendText;
        cleanSendValue.repaint();
        ampSendValue.repaint();
    }

    // The slots (phase 4): what is loaded changes the name rows, the notes and Size.
    auto& slots = hostRef.slots();
    const auto roomInfo = slots.getSlotInfo (roomLayer);
    const juce::String slotState = juce::String (slots.getSlotChangeCount()) + "|" + juce::String ((int) roomInfo.status)
                                 + juce::String ((int) slots.getSlotInfo (ampLayer).status);
    if (slotState != shownSlots)
    {
        shownSlots = slotState;
        placeUnits();
        const bool roomPlugin = roomInfo.source == Source::plugin && roomInfo.status == host::Slots::Status::playing;
        sizeTile.setNote (roomPlugin ? "In plugin" : juce::String());
        stretchTile.setNote (roomPlugin ? "In plugin" : juce::String());
        for (auto& unit : units)
            unit.power.repaint();
        repaint();
    }
    // A message from the slots: a file refused, a plugin that did not load, Cab turned off.
    if (const auto msg = slots.takeSlotMessage(); msg.isNotEmpty())
        toast (msg);

    bars.refresh();
    bars.setLevels (hostRef.takeLayerPeaks(), hostRef.numChannels (true));

    // The display, and the logo's waves: each goes from 45% to 100% as its layer is heard louder
    // in the mix.
    display.update();
    const auto heard = display.getLayerPeaks();
    bool wavesMoved = false;
    for (size_t k = 0; k < 3; ++k)
    {
        const auto w = 0.45f + 0.55f * juce::jlimit (0.0f, 1.0f, heard[k] * 3.2f);
        const auto eased = logoWaves[k] + (w > logoWaves[k] ? 1.0f : 0.25f) * (w - logoWaves[k]);
        wavesMoved = wavesMoved || std::abs (eased - logoWaves[k]) > 0.01f;
        logoWaves[k] = eased;
    }
    if (wavesMoved)
        nameButton.repaint();

    // The number beside Level match: the gain it adds right now.
    const auto match = paramSet.levelMatch.on() && ! paramSet.bypass.on() ? decibelText (hostRef.levelMatchDb()) : juce::String();
    if (match != shownMatch)
    {
        shownMatch = match;
        matchButton.repaint();
    }

    // Everything else changes only on a tap. Redraw the lot when it does.
    const auto signature = stateSignature();
    if (signature != shownSignature)
    {
        shownSignature = signature;
        repaint();
    }

    sheets.refresh();
}

//==============================================================================
void Screen::toast (const juce::String& message, std::function<void()> onTap)
{
    if (helpOn)
        return;   // in Help mode the strip shows the help texts
    toastBox->show (message, false, messageWidth, std::move (onTap));
}

juce::String Screen::getMessage() const
{
    return toastBox->isVisible() ? toastBox->getText() : juce::String();
}

void Screen::bubble (juce::Component& owner, juce::Point<float> topCentre, const juce::String& text)
{
    auto& b = bubbles[&owner];
    if (b == nullptr)
    {
        b = std::make_unique<Bubble> (*this);
        addChildComponent (*b, getIndexOfChildComponent (&sheets));   // above the controls, under the sheets
    }
    b->show (getLocalPoint (&owner, topCentre), text);
}

bool Screen::keyGoesToHelp (juce::Component& part, const juce::KeyPress& key)
{
    if (! helpOn || &part == &helpButton || key == juce::KeyPress::tabKey)
        return false;
    showHelpFor (dynamic_cast<Widget*> (&part));
    return true;
}

void Screen::openSheet (Sheet kind, const juce::String& what)
{
    if (helpOn)
        return;
    sheets.open (kind, what);
}

//==============================================================================
void Screen::setHelp (bool on)
{
    helpOn = on;
    sheets.close();
    helpOverlay->setVisible (on);
    helpTarget = nullptr;
    if (on)
        showHelpFor (nullptr);
    else
        toastBox->hide();
    tick();
}

void Screen::firstStartStep (bool shows)
{
    // A DAW can make the editor in a scan and never show it, so all of this waits for a window
    // that shows. Time in a hidden window does not count.
    if (! shows || firstStart == FirstStart::over)
        return;

    if (firstStart == FirstStart::unchecked)
    {
        firstStart = hostRef.localSettings().firstStartPending() ? FirstStart::waiting : FirstStart::over;
        if (firstStart == FirstStart::over)
            return;
    }

    constexpr int ticksUntilDone = 60, ticksTextStays = 300;   // two and ten seconds of the 30 Hz clock
    const auto textIsUp = [this] { return toastBox->isVisible() && toastBox->getText() == firstStartHint(); };

    // Another message took the top before the two seconds were over: the text comes back after it.
    if (firstStart == FirstStart::showing && firstStartTicks < ticksUntilDone && ! helpOn && ! textIsUp())
        firstStart = FirstStart::waiting;

    if (firstStart == FirstStart::waiting)
    {
        if (helpOn)
            firstStart = FirstStart::showing;          // the user found Help already: no text needed
        else if (! toastBox->isVisible())              // another message goes first
        {
            toastBox->show (firstStartHint(), true, messageWidth);
            firstStart = FirstStart::showing;
        }
        firstStartTicks = 0;
        return;
    }

    // The first start is done when the text was on a window that shows for two seconds (or the
    // user was in Help that long). A window that goes away sooner does not use it up: a host may
    // make a window, throw it away at once and make it again. The text itself stays ten seconds.
    ++firstStartTicks;
    if (firstStartTicks == ticksUntilDone)
        hostRef.localSettings().finishFirstStart();
    if (firstStartTicks >= ticksTextStays)
    {
        firstStart = FirstStart::over;
        if (! helpOn && textIsUp())
            toastBox->hide();                          // not a newer message, and not the Help text
    }
}

Widget* Screen::helpTargetAt (juce::Point<float> p) const
{
    for (int i = getNumChildComponents(); --i >= 0;)
    {
        auto* w = dynamic_cast<Widget*> (getChildComponent (i));
        if (w != nullptr && w->isVisible() && w->helpKey.isNotEmpty() && w->helpContains (p - w->getPosition().toFloat()))
            return w;
    }
    return nullptr;
}

void Screen::showHelpFor (Widget* target)
{
    helpTarget = target;
    toastBox->show (target != nullptr ? helpText (target->helpKey) : helpIntro(), true, messageWidth);
    helpOverlay->repaint();
}
} // namespace splitmix::ui
