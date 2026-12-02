#pragma once

#include "Widgets.h"

// The three mix bars, with the name, Mute (M) and Solo (S) under each one. The pale part of a
// bar is the level you set; the bright part is that layer's sound right now (phase 3b).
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
    float live = 0.0f;          // the bright part, 0 to 1 of the level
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
    // The loudest sample of each layer before its bar since the last tick, as plain gain.
    // Shown as the bright part of each bar, on a scale of -60 to 0 dB, falling 27 dB a second.
    void setLive (std::array<float, 3> peaks);
    float getLive (int bar) const { return bars[(size_t) bar]->live; }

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
    std::array<float, 3> liveDb { -100.0f, -100.0f, -100.0f };
};
} // namespace splitmix::ui
