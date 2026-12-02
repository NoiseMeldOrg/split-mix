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
const float unitTop[] { 68.0f, 376.0f };   // the top of the Amp panel and of the Room panel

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
// A message at the top, over the preset name. It hides no control.
class Screen::Toast final : public juce::Component,
                            private juce::Timer
{
public:
    explicit Toast (Ui& u) : ui (u) { setInterceptsMouseClicks (false, false); }

    void show (const juce::String& newText, bool stay, float maxWidth)
    {
        text = newText;
        const auto font = ui.fonts().text (12.0f, 500);
        const auto oneLine = textWidth (font, text) + 2.0f;
        const auto inner = juce::jmin (oneLine, maxWidth - 36.0f);
        const auto h = drawParagraph (nullptr, font, ui.pal().bg, text, { 0.0f, 0.0f, inner, 100.0f }, lineHeight);
        setBounds (juce::Rectangle<float> ((float) Screen::width * 0.5f - (inner + 36.0f) * 0.5f, 12.0f, inner + 36.0f, h + 26.0f)
                       .getSmallestIntegerContainer());
        setVisible (true);
        repaint();
        stay ? stopTimer() : startTimer (5000);
    }

    void hide()
    {
        stopTimer();
        setVisible (false);
        text.clear();
    }

    const juce::String& getText() const noexcept { return text; }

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
            g.drawRoundedRectangle (t->getShape().expanded (4.0f), t->radius + 4.0f, 2.0f);
        }
    }

private:
    Screen& screen;
};

//==============================================================================
Screen::Unit::Unit (Ui& u) : flip (u), power (u), previous (u), name (u), next (u) {}

Screen::Screen (juce::AudioProcessorValueTreeState& s, Host& h)
    : apvts (s), hostRef (h), paramSet (s),
      noiseMeldLogo (juce::ImageCache::getFromMemory (SplitMixAssets::noisemeldlogo_png, SplitMixAssets::noisemeldlogo_pngSize)),
      logoButton (*this), nameButton (*this), presetBar (*this), undoButton (*this), redoButton (*this), compare (*this),
      helpButton (*this), settingsButton (*this), bypassButton (*this),
      inputTile (*this, id::input, 48.0f, -1), outputTile (*this, id::output, 48.0f, -1),
      inMeter (*this), outMeter (*this),
      units { Unit (*this), Unit (*this) },
      lowCutTile (*this, id::ampLowCut, 44.0f, ampLayer), driveTile (*this, id::ampDrive, 44.0f, ampLayer),
      ampToneTile (*this, id::ampTone, 44.0f, ampLayer), cabTile (*this, id::ampCab, 44.0f, ampLayer),
      sizeTile (*this, id::roomSize, 44.0f, roomLayer), distanceTile (*this, id::roomDistance, 44.0f, roomLayer),
      roomToneTile (*this, id::roomTone, 44.0f, roomLayer),
      feedButton (*this), matchButton (*this), bars (*this), sheets (*this)
{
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
    palette = dark ? &darkPalette() : &lightPalette();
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

    nameButton.radius = 12.0f;
    nameButton.helpKey = "wm";
    nameButton.inert = true;   // About comes with the presets and MIDI
    nameButton.setTitle ("Split Mix");
    nameButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto b = self.box();
        icons::logo (g, { b.getX(), b.getY() + 5.0f, 32.0f, 32.0f }, pal());
        drawText (g, fontSet.name (22.0f), paramSet.bypass.on() ? pal().muted : pal().ink, "split mix",
                  b.withTrimmedLeft (40.0f).withWidth (140.0f), juce::Justification::centredLeft);
    };
    addAndMakeVisible (nameButton);

    presetBar.radius = 22.0f;
    presetBar.helpKey = "preset";
    presetBar.inert = true;    // presets come later; one default preset shows
    presetBar.setTitle ("Preset");
    presetBar.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto b = self.box();
        box::inset (g, shadowCache, pal(), b, self.radius);
        icons::line (g, juce::Rectangle<float> (b.getX() + 2.0f, b.getY(), 44.0f, 44.0f).withSizeKeepingCentre (16.0f, 16.0f), icons::Line::left, pal().muted);
        icons::line (g, juce::Rectangle<float> (b.getRight() - 46.0f, b.getY(), 44.0f, 44.0f).withSizeKeepingCentre (16.0f, 16.0f), icons::Line::right, pal().muted);

        const juce::String name ("Default");
        const auto font = fontSet.text (14.0f, 500);
        const auto w = textWidth (font, name);
        const auto left = b.getCentreX() - (w + 7.0f + 12.0f) * 0.5f;
        drawText (g, font, pal().ink, name, { left, b.getY(), w + 1.0f, b.getHeight() }, juce::Justification::centredLeft);
        icons::line (g, { left + w + 7.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f }, icons::Line::down, pal().muted);
    };
    addAndMakeVisible (presetBar);

    iconButton (undoButton, "undo", "Undo", icons::Line::undo, true);
    iconButton (redoButton, "redo", "Redo", icons::Line::redo, true);

    compare.radius = 22.0f;
    compare.helpKey = "ab";
    compare.inert = true;      // A and B start to work with undo and redo
    compare.setTitle ("Compare A and B");
    compare.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto b = self.box();
        box::inset (g, shadowCache, pal(), b, self.radius);
        const juce::Rectangle<float> a (b.getX() + 3.0f, b.getY() + 3.0f, 44.0f, 38.0f);
        box::chip (g, shadowCache, pal(), a, 19.0f);
        drawText (g, fontSet.text (14.0f, 600), pal().ink, "A", a);
        drawText (g, fontSet.text (14.0f, 600), pal().muted, "B", a.translated (46.0f, 0.0f));
    };
    addAndMakeVisible (compare);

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
        toast (paramSet.bypass.on() ? "Bypassed. The sound passes through unchanged, and stays in time." : "Split Mix is on.");
        tick();
    };
    addAndMakeVisible (bypassButton);

    // In ---------------------------------------------------------------------------
    inputTile.radius = 20.0f;
    addAndMakeVisible (inputTile);
    inMeter.helpKey = "inm";
    inMeter.setTitle ("Input level meter. Tap to clear the clip light.");
    addAndMakeVisible (inMeter);

    // The Amp and Room panels -------------------------------------------------------
    for (int u = 0; u < 2; ++u)
    {
        auto& unit = units[(size_t) u];
        const auto layer = layerOfUnit (u);
        const juce::String what (u == 0 ? "amp" : "room");
        const auto on = [this, u] () -> Param& { return u == 0 ? paramSet.ampOn : paramSet.roomOn; };
        const auto flipped = [this, u] () -> Param& { return u == 0 ? paramSet.ampFlip : paramSet.roomFlip; };
        const auto model = [this, u] () -> Param& { return u == 0 ? paramSet.ampModel : paramSet.roomModel; };

        unit.flip.radius = 16.0f;
        unit.flip.helpKey = "flip_" + what;
        unit.flip.setSlop (3.0f, 6.0f);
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
        unit.power.setSlop (6.0f, 7.0f);
        unit.power.setTitle ("Turn the " + what + " on or off");
        unit.power.onPaint = [this, on, layer] (juce::Graphics& g, const Button& self)
        {
            box::toggle (g, shadowCache, pal(), self.box(), on().on(), pal().layer (layer));
        };
        unit.power.onClick = [this, on, u]
        {
            on().toggle();
            const bool nowOn = on().on();
            toast (u == 0 ? (nowOn ? "The amp is on." : "The amp is off. The room now hears the clean sound.")
                          : (nowOn ? "The room is on." : "The room is off, so that layer is silent."));
            tick();
        };
        addAndMakeVisible (unit.power);

        const auto count = (u == 0 ? splitmix::params::ampModelChoices() : splitmix::params::roomModelChoices()).size();
        const auto stepButton = [this, model, what, count] (Button& b, int direction)
        {
            b.radius = 22.0f;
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

        unit.name.radius = 22.0f;
        unit.name.helpKey = "name_" + what;
        unit.name.setTitle ("Choose the " + what);
        unit.name.onPaint = [this, layer, on] (juce::Graphics& g, const Button& self)
        {
            const auto b = self.box();
            box::raised (g, shadowCache, pal(), b, self.radius, self.isDown());
            const auto font = fontSet.text (14.0f, 500);
            const auto name = unitName (layer);
            const auto w = juce::jmin (textWidth (font, name) + 1.0f, b.getWidth() - 28.0f - 19.0f);
            const auto left = b.getCentreX() - (w + 7.0f + 12.0f) * 0.5f;
            drawText (g, font, on().on() ? pal().ink : pal().muted, name, { left, b.getY(), w, b.getHeight() }, juce::Justification::centredLeft, true);
            icons::line (g, { left + w + 7.0f, b.getCentreY() - 6.0f, 12.0f, 12.0f }, icons::Line::down, pal().muted);
        };
        unit.name.onClick = [this, u] { openSheet (u == 0 ? Sheet::chooseAmp : Sheet::chooseRoom); };
        addAndMakeVisible (unit.name);

        stepButton (unit.next, 1);

        if (u == 0)
        {
            for (auto* t : { &lowCutTile, &driveTile, &ampToneTile, &cabTile })
            {
                t->radius = 17.0f;
                addAndMakeVisible (*t);
            }

            // The button between the panels says what the room hears.
            feedButton.radius = 18.0f;
            feedButton.helpKey = "feed";
            feedButton.setSlop (0.0f, 4.0f);
            feedButton.setTitle ("Choose what the room hears");
            feedButton.onPaint = [this] (juce::Graphics& g, const Button& self)
            {
                const auto b = self.box();
                const bool roomOn = paramSet.roomOn.on(), ampOn = paramSet.ampOn.on();
                box::raised (g, shadowCache, pal(), b, self.radius, self.isDown());

                const juce::String text = ! roomOn ? "The room is off"
                                        : ! ampOn  ? "Room hears the clean sound"
                                        : paramSet.roomHears.index() == 1 ? "Room hears the amp and the clean sound"
                                                                          : "Room hears the amp";
                icons::line (g, { b.getX() + 12.0f, b.getCentreY() - 6.5f, 13.0f, 13.0f }, icons::Line::into, roomOn ? pal().roomLine : pal().dim);
                drawText (g, fontSet.text (12.0f, 500), roomOn ? pal().ink : pal().dim, text,
                          { b.getX() + 31.0f, b.getY(), b.getWidth() - 31.0f - 80.0f, b.getHeight() }, juce::Justification::centredLeft, true);
                if (roomOn && ampOn)
                    drawText (g, fontSet.text (12.0f), pal().muted, "pre-fader", b.withTrimmedRight (14.0f), juce::Justification::centredRight);
            };
            feedButton.onClick = [this]
            {
                if (! paramSet.roomOn.on())
                    return;
                if (! paramSet.ampOn.on())
                {
                    toast ("The amp is off, so the room hears the clean sound.");
                    return;
                }
                paramSet.roomHears.setReal (paramSet.roomHears.index() == 1 ? 0.0f : 1.0f);
                tick();
            };
            addAndMakeVisible (feedButton);
        }
        else
        {
            for (auto* t : { &sizeTile, &distanceTile, &roomToneTile })
            {
                t->radius = 17.0f;
                addAndMakeVisible (*t);
            }
        }
    }

    // Mix --------------------------------------------------------------------------
    matchButton.radius = 16.0f;
    matchButton.helpKey = "match";
    matchButton.setSlop (0.0f, 6.0f);
    matchButton.setTitle ("Level match");
    matchButton.onPaint = [this] (juce::Graphics& g, const Button& self)
    {
        const auto b = self.box();
        const juce::Rectangle<float> sw (b.getRight() - 54.0f, b.getY() + 1.0f, 54.0f, 30.0f);
        box::toggle (g, shadowCache, pal(), sw, paramSet.levelMatch.on(), pal().ink);

        const auto font = fontSet.text (14.0f, 500);
        const juce::String label ("Level match");
        const auto w = textWidth (font, label) + 1.0f;
        const auto labelLeft = sw.getX() - 9.0f - w;
        drawText (g, font, pal().ink, label, { labelLeft, b.getY(), w, b.getHeight() }, juce::Justification::centredLeft);
        // The small number shows the gain that Level match adds.
        drawText (g, fontSet.text (12.0f), pal().muted, shownMatch, { b.getX(), b.getY(), labelLeft - 9.0f - b.getX(), b.getHeight() }, juce::Justification::centredRight);
    };
    matchButton.onClick = [this]
    {
        paramSet.levelMatch.toggle();
        toast (paramSet.levelMatch.on() ? "Level match is on. The mix stays as loud as the input."
                                        : "Level match is off. Higher bars and more Drive make a louder mix.");
        tick();
    };
    addAndMakeVisible (matchButton);

    bars.addTo (*this);

    // Out --------------------------------------------------------------------------
    outputTile.radius = 20.0f;
    addAndMakeVisible (outputTile);
    outMeter.helpKey = "outm";
    outMeter.setTitle ("Output level meter. Tap to clear the clip light.");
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
    logoButton.place ({ 24.0f, 12.0f, 44.0f, 44.0f });
    nameButton.place ({ 80.0f, 12.0f, 143.4f, 44.0f });
    presetBar.place ({ 250.7f, 12.0f, 304.0f, 44.0f });
    undoButton.place ({ 582.0f, 12.0f, 44.0f, 44.0f });
    redoButton.place ({ 632.0f, 12.0f, 44.0f, 44.0f });
    compare.place ({ 684.0f, 9.0f, 96.0f, 50.0f });
    helpButton.place ({ 788.0f, 12.0f, 44.0f, 44.0f });
    settingsButton.place ({ 840.0f, 12.0f, 44.0f, 44.0f });
    bypassButton.place ({ 892.0f, 12.0f, 44.0f, 44.0f });

    inputTile.place ({ 38.0f, 117.0f, 76.0f, 76.0f });
    inMeter.place ({ 37.0f, 243.5f, 78.0f, 348.5f });
    outputTile.place ({ 846.0f, 117.0f, 76.0f, 76.0f });
    outMeter.place ({ 845.0f, 243.5f, 78.0f, 348.5f });

    for (int u = 0; u < 2; ++u)
    {
        auto& unit = units[(size_t) u];
        const auto y = unitTop[u];
        unit.flip.place ({ 355.6f, y + 9.0f, 45.4f, 32.0f });
        unit.power.place ({ 411.0f, y + 10.0f, 54.0f, 30.0f });
        unit.previous.place ({ 153.0f, y + 47.0f, 44.0f, 44.0f });
        unit.name.place ({ 203.0f, y + 47.0f, 212.0f, 44.0f });
        unit.next.place ({ 421.0f, y + 47.0f, 44.0f, 44.0f });
    }

    int i = 0;
    for (auto* t : { &lowCutTile, &driveTile, &ampToneTile, &cabTile })
        t->place ({ 158.0f + 78.0f * (float) i++, unitTop[0] + 130.5f, 68.0f, 68.0f });
    i = 0;
    for (auto* t : { &sizeTile, &distanceTile, &roomToneTile })
        t->place ({ 171.0f + 104.0f * (float) i++, unitTop[1] + 130.5f, 68.0f, 68.0f });

    feedButton.place ({ 140.0f, 330.0f, 338.0f, 36.0f });
    matchButton.place ({ 600.0f, 79.0f, 207.0f, 32.0f });
    bars.layout();

    sheets.setBounds (getLocalBounds());
    helpOverlay->setBounds (getLocalBounds());
}

//==============================================================================
juce::String Screen::unitName (int layer) const
{
    return layer == ampLayer ? splitmix::params::ampModelChoices()[paramSet.ampModel.index()]
                             : splitmix::params::roomModelChoices()[paramSet.roomModel.index()];
}

juce::String Screen::unitNote (int layer) const
{
    if (! paramSet.panelOn (layer))
        return "Off";
    return layer == ampLayer && paramSet.ampStereo.on() ? "Built in, stereo" : "Built in";
}

void Screen::paint (juce::Graphics& g)
{
    const auto& p = pal();
    g.fillAll (p.bg);

    // The panels are pressed into the surface.
    const auto panel = [&] (juce::Rectangle<float> r)
    {
        box::inset (g, shadowCache, p, r, 22.0f, 2.0f, 6.0f);
        g.setColour (p.line);
        g.drawRoundedRectangle (r.reduced (0.5f), 21.5f, 1.0f);
    };
    // As in the mockup, the panels run down to the bottom edge of the window.
    panel ({ 24.0f, 68.0f, 104.0f, 560.0f });
    panel ({ 140.0f, unitTop[0], 338.0f, 252.0f });
    panel ({ 140.0f, unitTop[1], 338.0f, 252.0f });
    panel ({ 490.0f, 68.0f, 330.0f, 560.0f });
    panel ({ 832.0f, 68.0f, 104.0f, 560.0f });

    const auto title = fontSet.text (14.0f, 500);
    drawText (g, title, p.muted, "In",  { 41.0f, 79.0f, 60.0f, 32.0f }, juce::Justification::centredLeft);
    drawText (g, title, p.muted, "Mix", { 507.0f, 79.0f, 60.0f, 32.0f }, juce::Justification::centredLeft);
    drawText (g, title, p.muted, "Out", { 849.0f, 79.0f, 60.0f, 32.0f }, juce::Justification::centredLeft);

    // Each panel's top row: a dot in the panel's color, its name, and what is loaded.
    for (int u = 0; u < 2; ++u)
    {
        const auto layer = layerOfUnit (u);
        const auto y = unitTop[u] + 14.0f;
        const bool on = paramSet.panelOn (layer);

        g.setColour (on ? p.layer (layer) : p.dim);
        g.fillEllipse (157.0f, y + 7.0f, 8.0f, 8.0f);

        const juce::String name (unitTitles[u]);
        drawText (g, title, p.ink, name, { 172.0f, y, 80.0f, 22.0f }, juce::Justification::centredLeft);
        const auto noteLeft = 172.0f + textWidth (title, name) + 8.0f;
        drawText (g, fontSet.text (12.0f), p.muted, unitNote (layer), { noteLeft, y, 347.6f - noteLeft, 22.0f }, juce::Justification::centredLeft, true);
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
    juce::String s;
    s << (int) p.bypass.on() << (int) p.ampOn.on() << (int) p.roomOn.on() << (int) p.ampFlip.on() << (int) p.roomFlip.on()
      << (int) p.ampStereo.on() << p.ampModel.index() << p.roomModel.index() << p.roomHears.index() << (int) p.levelMatch.on()
      << (int) helpOn;
    return s;
}

void Screen::tick()
{
    const auto in = hostRef.takePeaks (false);
    const auto out = hostRef.takePeaks (true);
    inMeter.push (in[0], in[1], hostRef.numChannels (false));
    outMeter.push (out[0], out[1], hostRef.numChannels (true));

    for (auto* t : { &inputTile, &outputTile, &lowCutTile, &driveTile, &ampToneTile, &cabTile, &sizeTile, &distanceTile, &roomToneTile })
        t->refresh();
    for (auto* t : { &lowCutTile, &driveTile, &ampToneTile, &cabTile })
        t->setQuiet (! paramSet.ampOn.on());
    for (auto* t : { &sizeTile, &distanceTile, &roomToneTile })
        t->setQuiet (! paramSet.roomOn.on());

    bars.refresh();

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
void Screen::toast (const juce::String& message)
{
    if (helpOn)
        return;   // in Help mode the strip shows the help texts
    toastBox->show (message, false, messageWidth);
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
