#pragma once

#include "Icons.h"
#include "Ui.h"

// The parts the screen is made of: buttons, control tiles, meters and segmented choices.
// Sizes and behavior follow `design/mockup/kit.css` and `design/mockup/kit.js`.

namespace splitmix::ui
{
//==============================================================================
// The base of every part. A part's bounds are bigger than the shape the user sees,
// because its soft shadow falls outside the shape. Only the shape (plus a small area
// around a small control) takes a touch.
class Widget : public juce::Component
{
public:
    explicit Widget (Ui&);

    // Puts the visible shape at `shape`, in the parent's coordinates.
    void place (juce::Rectangle<float> shape);
    juce::Rectangle<float> box() const noexcept { return shape - getPosition().toFloat(); }
    juce::Rectangle<float> getShape() const noexcept { return shape; }

    bool hitTest (int x, int y) override;

    // Where Help mode counts a touch as "on this part".
    virtual bool helpContains (juce::Point<float> local) const { return touchArea().contains (local); }

    juce::String helpKey;
    float radius = 0.0f;

    // The invisible area around a small control that still takes a touch.
    void setSlop (float x, float y) { slopX = x; slopY = y; }
    juce::Rectangle<float> touchArea() const { return box().expanded (slopX, slopY); }

protected:
    // A part can sit in a list that scrolls. On a touch screen a finger drags the list, and the
    // list moves with the finger, so the finger is still over the part when it lifts.
    // touchStarted() remembers where the list was. listScrolled() is true when it has moved
    // since: the touch was a scroll, not a tap.
    void touchStarted();
    bool listScrolled() const;
    void paintFocusRing (juce::Graphics&) const;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    Ui& ui;
    float margin = 14.0f;   // room around the shape for its shadow
    float below = 0.0f;     // more room under the shape, for a caption

private:
    juce::Rectangle<float> shape;
    float slopX = 0.0f, slopY = 0.0f;
    juce::Point<int> listPlaceAtTouch;
};

//==============================================================================
// A button. How it looks is up to the code that makes it.
class Button final : public Widget
{
public:
    explicit Button (Ui&);

    std::function<void()> onClick;
    std::function<void (juce::Graphics&, const Button&)> onPaint;

    bool isDown() const noexcept { return down; }
    bool inert = false;   // drawn, but it does nothing yet

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    bool down = false;
};

// The usual looks of a button.
namespace look
{
    // A raised pill with a centred text. Pressed, it sinks.
    void raisedText (juce::Graphics&, Ui&, const Button&, const juce::String& text, const juce::Font&, juce::Colour);
    // A flat pill filled with one color (a lit Mute, Solo, Flip or Help).
    void filledText (juce::Graphics&, Ui&, const Button&, const juce::String& text, const juce::Font&, juce::Colour fill, juce::Colour textColour);
    // An underlined text link.
    void link (juce::Graphics&, Ui&, const Button&, const juce::String& text, juce::Colour);
}

//==============================================================================
// A control tile: an icon that redraws from its value, with its name and value under it.
// Drag up or down, scroll, or use the arrow keys. A double tap resets it.
// Press and hold, or right click, opens its sheet. Cab moves one step per tap.
class Tile final : public Widget,
                   private juce::Timer
{
public:
    // `colourLayer`: ampLayer or roomLayer for the panel's color, -1 for the text color.
    Tile (Ui&, const juce::String& paramId, float iconSize, int colourLayer);

    void refresh();            // called by the screen's timer: redraws when the value changed
    void setQuiet (bool);      // its panel is off: drawn dim, and it takes no touch

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int holdMs = 550;
    static constexpr int doubleTapMs = 320;

private:
    void timerCallback() override;
    float dragValue() const;          // 0 to 1 over what a drag can reach
    void setDragValue (float, bool asGesture);
    void openSheet();
    void showBubble();
    juce::String text() const;

    const Control& info;
    Param param;
    float iconSize;
    int colourLayer;
    float shown = -1.0f;
    bool pressed = false, moved = false, held = false, quiet = false;
    juce::Point<float> start;
    float startValue = 0.0f, wheelSum = 0.0f;
    juce::Time lastTap;
};

// Draws the icon of a control at a value.
void drawControlIcon (juce::Graphics&, juce::Rectangle<float>, const Control&, float norm, int choice, juce::Colour);

//==============================================================================
// A level meter with a clip light: one bar for a mono sound, two for stereo.
// A tap anywhere on it clears the clip light.
class Meter final : public Widget
{
public:
    explicit Meter (Ui&);

    // New peak levels as plain gain (1 = full scale), from the screen's timer.
    void push (float left, float right, int numChannels);
    bool isClipped() const noexcept { return clipped; }
    void clearClip();

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    std::array<float, 2> db { -100.0f, -100.0f };
    float held = -100.0f;
    int holdTicks = 0;
    int channels = 2;
    bool clipped = false;
    juce::String reading;
};

//==============================================================================
// A row of choices, one of them chosen.
class Segmented final : public Widget
{
public:
    Segmented (Ui&, juce::StringArray items);

    void setSelected (int index);
    int getSelected() const noexcept { return selected; }
    void setItemEnabled (int index, bool);
    std::function<void (int)> onChange;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<float> itemBox (int index) const;
    int itemAt (juce::Point<float>) const;

    juce::StringArray items;
    std::vector<bool> enabled;
    int selected = 0;
    int pressedItem = -1;   // the choice under the finger since it came down, or -1
};
} // namespace splitmix::ui
