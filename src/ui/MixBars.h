#pragma once

#include "Widgets.h"

#include <optional>

// The three mix bars, with the name, Mute (M) and Solo (S) under each one. A mix bar is drawn like
// the In and Out bars (Michael, 2026-12-04: "I want consistency"): a meter in the track that shows
// how loud its layer is in the mix right now, a handle for the level you set, and a brighter
// shade and a brighter meter under the handle. The touch is the mix bars' own:
//
// Touch rules (design/README.md):
// - Only a bar's track takes a touch, plus 12 points above and below it. The icon, the name,
//   the number and the gaps do nothing.
// - The first 10 points of movement decide the gesture. Mostly up or down keeps the finger
//   on that one bar until it lifts. Mostly sideways is a sweep that sets every bar it crosses.
// - A long touch on a track never opens a sheet. The name under the bar does.

namespace splitmix::ui
{
class MixBars;

class MixBar final : public Widget
{
public:
    MixBar (Ui&, MixBars&, int layer);

    enum class Look { playing, muted, off };

    juce::Rectangle<float> track() const;      // in this bar's own coordinates
    bool hitTest (int x, int y) override;
    bool helpContains (juce::Point<float> local) const override { return box().contains (local); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    friend class MixBars;
    MixBars& group;
    int layer;
    float level = -1.0f;
    MeterLevels levels;         // its meter: the layer as heard in the mix
    Look look = Look::playing;
    bool pressed = false;
};

class MixBars
{
public:
    explicit MixBars (Ui&);

    void addTo (juce::Component& parent);
    void layout();     // the places from the mockup, on the 960 by 736 grid
    void refresh();    // called by the screen's timer
    void setDisplayLevels (std::optional<std::array<float, 3>> levelsNorm,
                           std::optional<std::array<float, 3>> pansReal = std::nullopt);   // live morphed levels & pans (phase 5b)
    float shownLevel (int bar) const;
    float shownPan (int bar) const;
    // The loudest sample of each layer as heard in the mix since the last tick, left and right, as
    // plain gain. Each bar's meter shows it on the scale of the In and Out meters (-60 to +6 dB).
    // `numChannels`: 1 for a mono output (one column), else 2.
    void setLevels (const LayerPeaks& peaks, int numChannels);
    float getLevelDb (int bar) const { return bars[(size_t) bar]->levels.loudestDb(); }
    float getPeakLineDb (int bar) const { return bars[(size_t) bar]->levels.loudestPeakDb(); }
    // False while the layer is silent in the mix (muted, soloed out, off or bypassed): no meter is drawn.
    bool showsMeter (int bar) const { return bars[(size_t) bar]->look == MixBar::Look::playing; }

    std::array<std::unique_ptr<MixBar>, 3> bars;
    std::array<std::unique_ptr<Button>, 3> names, mutes, solos;

    static constexpr float decideDistance = 10.0f;

    // One finger (or the mouse), in the coordinates of the bars' parent. Each finger has its
    // own number, so two fingers on two bars do not disturb each other. The bars call these;
    // so do the tests, which have only one mouse to send touches with.
    void down (int finger, int bar, juce::Point<float>);
    void move (int finger, juce::Point<float>);
    void up (int finger);

private:
    friend class MixBar;

    float valueAt (int bar, float y) const;
    int barAt (float x) const;
    void setLevel (int bar, float zeroToOne, bool asGesture);
    void showPressed();
    void showBubble (int bar);
    void step (int bar, float by);

    Ui& ui;
    std::array<Param, 3> level;   // their own, so a touch is one gesture per bar
    std::optional<std::array<float, 3>> displayOverride;
    std::optional<std::array<float, 3>> panOverride;

    enum class Mode { undecided, oneBar, sweep };
    struct Touch
    {
        int finger = -1;          // -1: this slot is free
        int first = 0, last = 0;
        unsigned barsSet = 0;     // one bit per bar this finger has set
        float lastValue = 0.0f;
        juce::Point<float> start;
        Mode mode = Mode::undecided;
    };
    std::array<Touch, 4> touches;
    Touch* touchOf (int finger);
};
} // namespace splitmix::ui
