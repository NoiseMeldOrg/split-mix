#pragma once

#include "LocalSettings.h"
#include "MixBars.h"
#include "Sheets.h"
#include "Widgets.h"

#include <map>

// The whole screen of Split Mix, on the mockup's 960 by 736 grid: the header, the display
// across the top, then In, the Amp panel above the Room panel, Mix and Out, left to right, in
// the order the sound travels. The window scales this grid from 75% to 200% (see PluginEditor).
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

    static constexpr int width = 960, height = 736;

    //==============================================================================
    const Palette& pal() const override { return *palette; }
    const Fonts& fonts() const override { return fontSet; }
    ShadowCache& shadows() override { return shadowCache; }
    juce::AudioProcessorValueTreeState& state() override { return apvts; }
    Params& params() override { return paramSet; }
    Host& host() override { return hostRef; }
    void toast (const juce::String&, std::function<void()> onTap = {}) override;
    void bubble (juce::Component& owner, juce::Point<float> topCentre, const juce::String& text) override;
    void openSheet (Sheet, const juce::String& what = {}) override;
    bool keyGoesToHelp (juce::Component& part, const juce::KeyPress&) override;

    //==============================================================================
    void setHelp (bool on);
    bool isHelpOn() const noexcept { return helpOn; }
    juce::String getMessage() const;           // the text at the top right now, or nothing
    SheetLayer& getSheets() noexcept { return sheets; }
    Meter& getMeter (bool output) noexcept { return output ? outMeter : inMeter; }
    Fader& getFader (bool output) noexcept { return output ? outputFader : inputFader; }
    MorphFader& getMorphFader() noexcept { return morphFader; }
    ThrowFader& getCleanSendFader() noexcept { return cleanSendFader; }
    ThrowFader& getAmpSendFader() noexcept { return ampSendFader; }
    MixBars& getBars() noexcept { return bars; }
    Display& getDisplay() noexcept { return display; }
    std::array<float, 3> getLogoWaves() const noexcept { return logoWaves; }

    // One step of the screen's clock: meters, values and states. The timer calls it
    // 30 times a second. The tests call it by hand.
    void tick();

    // One step of the first start (design/ui-bible.md, "The first start"): a short text at the top
    // that says how to get help, one time on this computer. `shows` says if this screen is in a
    // window that shows. The clock calls it with isShowing(). The tests call it by hand.
    void firstStartStep (bool shows);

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
    void placeUnits();   // the name row of each panel follows what is loaded (phase 4)

    juce::AudioProcessorValueTreeState& apvts;
    Host& hostRef;
    Params paramSet;
    Fonts fontSet;
    ShadowCache shadowCache;
    MenuLook menuLook;
    const Palette* palette = &splitmix::ui::palette (Style::screen, false);
    juce::Image noiseMeldLogo;

    // Header
    Button logoButton, nameButton, presetPrev, presetName, presetNext, undoButton, redoButton, helpButton, settingsButton, bypassButton;

    // A/B Morph panel (above Amp) and Display (above Mix)
    Button morphA, morphB, morphValue;
    MorphFader morphFader;
    Display display;
    std::array<float, 3> logoWaves { 0.45f, 0.45f, 0.45f };   // how strongly each wave of the logo shows

    // In and Out
    Fader inputFader, outputFader;
    Button inputName, outputName;
    Meter inMeter, outMeter;

    // The Amp and Room panels. Index 0 is the amp, 1 is the room.
    struct Unit
    {
        Unit (Ui&);
        Button flip, power, previous, name, next, open;
    };
    std::array<Unit, 2> units;
    Tile ampFilterTile, driveTile, ampToneTile, cabTile, roomFilterTile, sizeTile, distanceTile, stretchTile;
    // Room send panel between Amp and Room (phase 5c).
    ThrowFader cleanSendFader, ampSendFader;
    Button cleanSendValue, ampSendValue;

    // Mix
    Button matchButton;
    MixBars bars;

    std::map<juce::Component*, std::unique_ptr<Bubble>> bubbles;
    SheetLayer sheets;
    std::unique_ptr<HelpOverlay> helpOverlay;
    std::unique_ptr<Toast> toastBox;

    bool helpOn = false;
    enum class FirstStart { unchecked, waiting, showing, over };
    FirstStart firstStart = FirstStart::unchecked;
    int firstStartTicks = 0;           // how long the first start text has been on a window that shows
    Widget* helpTarget = nullptr;
    juce::String shownSignature, shownMatch, shownGains, shownSlots, shownMorphText, shownMorphNotes, shownSendText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Screen)
};
} // namespace splitmix::ui
