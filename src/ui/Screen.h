#pragma once

#include "LocalSettings.h"
#include "MixBars.h"
#include "Sheets.h"
#include "Widgets.h"

#include <map>

// The whole screen of Split Mix, on the mockup's 960 by 628 grid: the header, then In,
// the Amp panel above the Room panel, Mix and Out, left to right, in the order the sound
// travels. The window scales this grid from 75% to 200% (see PluginEditor).
//
// The look is locked in `design/mockup/`. Every place and size here was measured in
// `design/mockup/built/1-plugin.html`. To change the look, change the mockup first.

namespace splitmix::ui
{
class Screen final : public juce::Component,
                     public Ui,
                     private juce::Timer,
                     private juce::ChangeListener,
                     private juce::DarkModeSettingListener
{
public:
    Screen (juce::AudioProcessorValueTreeState&, Host&);
    ~Screen() override;

    static constexpr int width = 960, height = 628;

    //==============================================================================
    const Palette& pal() const override { return *palette; }
    const Fonts& fonts() const override { return fontSet; }
    ShadowCache& shadows() override { return shadowCache; }
    juce::AudioProcessorValueTreeState& state() override { return apvts; }
    Params& params() override { return paramSet; }
    Host& host() override { return hostRef; }
    void toast (const juce::String&) override;
    void bubble (juce::Component& owner, juce::Point<float> topCentre, const juce::String& text) override;
    void openSheet (Sheet, const juce::String& what = {}) override;
    bool keyGoesToHelp (juce::Component& part, const juce::KeyPress&) override;

    //==============================================================================
    void setHelp (bool on);
    bool isHelpOn() const noexcept { return helpOn; }
    juce::String getMessage() const;           // the text at the top right now, or nothing
    SheetLayer& getSheets() noexcept { return sheets; }
    Meter& getMeter (bool output) noexcept { return output ? outMeter : inMeter; }
    MixBars& getBars() noexcept { return bars; }

    // One step of the screen's clock: meters, values and states. The timer calls it
    // 30 times a second. The tests call it by hand.
    void tick();

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class Bubble;
    class Toast;
    class HelpOverlay;

    // The look of the lists that open from the standalone app's device rows.
    struct MenuLook final : juce::LookAndFeel_V4
    {
        juce::Font getPopupMenuFont() override { return font; }
        juce::Font font { juce::FontOptions() };
    };

    void timerCallback() override { tick(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { applyTheme(); }
    void darkModeSettingChanged() override { applyTheme(); }

    void applyTheme();
    void build();
    void layout();
    Widget* helpTargetAt (juce::Point<float>) const;
    void showHelpFor (Widget*);
    juce::String stateSignature() const;
    juce::String unitName (int layer) const;
    juce::String unitNote (int layer) const;

    juce::AudioProcessorValueTreeState& apvts;
    Host& hostRef;
    Params paramSet;
    Fonts fontSet;
    ShadowCache shadowCache;
    MenuLook menuLook;
    const Palette* palette = &lightPalette();
    juce::Image noiseMeldLogo;

    // Header
    Button logoButton, nameButton, presetBar, undoButton, redoButton, compare, helpButton, settingsButton, bypassButton;

    // In and Out
    Tile inputTile, outputTile;
    Meter inMeter, outMeter;

    // The Amp and Room panels. Index 0 is the amp, 1 is the room.
    struct Unit
    {
        Unit (Ui&);
        Button flip, power, previous, name, next;
    };
    std::array<Unit, 2> units;
    Tile lowCutTile, driveTile, ampToneTile, cabTile, sizeTile, distanceTile, roomToneTile;
    Button feedButton;

    // Mix
    Button matchButton;
    MixBars bars;

    std::map<juce::Component*, std::unique_ptr<Bubble>> bubbles;
    SheetLayer sheets;
    std::unique_ptr<HelpOverlay> helpOverlay;
    std::unique_ptr<Toast> toastBox;

    bool helpOn = false;
    Widget* helpTarget = nullptr;
    juce::String shownSignature, shownMatch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Screen)
};
} // namespace splitmix::ui
