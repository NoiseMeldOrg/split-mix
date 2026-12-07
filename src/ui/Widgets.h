#pragma once

#include "Icons.h"
#include "Ui.h"

#include <optional>

// The parts the screen is made of: buttons, control tiles, faders, meters, the display and
// segmented choices.
// Sizes and behavior follow `design/mockup/kit.css` and `design/mockup/kit.js`.

namespace splitmix::ui
{
//==============================================================================
// A list that knows when it is still gliding after a flick. A touch that lands then only stops
// it, as on a phone: it never presses the row under the finger (phase 3's review, finding 15).
struct GlidingList
{
    virtual ~GlidingList() = default;
    virtual bool isGliding() const = 0;
};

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
    virtual bool helpContains (juce::Point<float> local) const
    {
        return (helpUsesFocusBox ? focusBox().expanded (4.0f) : touchArea()).contains (local);
    }

    // The visible shape that keyboard focus and Help mode outline. Defaults to box() and radius.
    virtual juce::Rectangle<float> focusBox() const { return box(); }
    virtual float focusRadius() const { return radius; }
    juce::Rectangle<float> getFocusShape() const { return focusBox() + getPosition().toFloat(); }

    juce::String helpKey;
    float radius = 0.0f;
    bool helpUsesFocusBox = false;

    // The colors for this part. In the Screen style the Mix panel is a dark screen, and the
    // parts on it (the bars, their names, M and S, Level match) use its colors.
    const Palette& pal() const;
    bool onMixScreen = false;

    // The invisible area around a small control that still takes a touch.
    void setSlop (float x, float y);
    void setSlop (float left, float top, float right, float bottom);
    juce::Rectangle<float> touchArea() const;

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
    float slopL = 0.0f, slopT = 0.0f, slopR = 0.0f, slopB = 0.0f;
    juce::Point<int> listPlaceAtTouch;
    bool glidingAtTouch = false;
};

//==============================================================================
// A button. How it looks is up to the code that makes it.
class Button final : public Widget
{
public:
    explicit Button (Ui&);

    std::function<void()> onClick;
    // A click with Option or Cmd held (Alt or Ctrl on Windows and Linux). Where it is not set,
    // such a click is a plain click.
    std::function<void()> onAltClick;
    std::function<void (juce::Graphics&, const Button&)> onPaint;

    bool isDown() const noexcept { return down; }
    bool inert = false;   // drawn, but it does nothing yet
    juce::Point<float> getLastClick() const noexcept { return lastClick; }
    bool wasKeyClick() const noexcept { return lastClickWasKey; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    bool down = false;
    bool altPress = false;   // Option or Cmd was held when the press began
    bool lastClickWasKey = false;
    juce::Point<float> lastClick;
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
    void setDisplayReal (std::optional<float>);  // live morphed display value (phase 5b); empty shows active side
    void setQuiet (bool);      // its panel is off: drawn dim, still editable (dimmed, not locked)
    // A note in place of the value ("In plugin": Size and Stretch with a hosted reverb). The tile
    // is drawn dim and locked while it has one.
    void setNote (const juce::String&);
    bool isOff() const noexcept { return quiet || note.isNotEmpty(); }
    bool isLocked() const noexcept { return note.isNotEmpty(); }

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

    float shownReal() const;
    float shownNorm() const;
    const Control& info;
    Param param;
    float iconSize;
    int colourLayer;
    std::optional<float> displayOverride;
    float shown = -1.0f;
    bool pressed = false, moved = false, held = false, quiet = false;
    juce::String note;
    juce::Point<float> start;
    float lastY = 0.0f, curValue = 0.0f, wheelSum = 0.0f;
    juce::Time lastTap;
};

// Draws the icon of a control at a value (norm: 0 to 1; real: in plain units).
void drawControlIcon (juce::Graphics&, juce::Rectangle<float>, const Control&, float norm, float real, int choice, juce::Colour);

//==============================================================================
// The levels of one bar's meter. All five bars (In, Clean, Amp, Room, Out) have the same meter
// since 2026-12-04. One column for a mono sound, two for stereo, in dB. A column falls about
// 27 dB a second. A line holds each column's loudest moment for 1.4 seconds, then falls 30 dB a
// second, never below its column.
struct MeterLevels
{
    static constexpr float yellowDb = -12.0f, redDb = -3.0f;
    static constexpr int holdTicks = 42;      // 1.4 s at 30 updates a second

    // New peak levels as plain gain (1 = full scale), 30 times a second. Returns true when a
    // column or a line moved enough to draw again.
    bool push (float left, float right, int numChannels);
    float loudestDb() const noexcept      { return juce::jmax (db[0], channels > 1 ? db[1] : -100.0f); }
    float loudestPeakDb() const noexcept  { return juce::jmax (peak[0], channels > 1 ? peak[1] : -100.0f); }

    std::array<float, 2> db { -100.0f, -100.0f }, peak { -100.0f, -100.0f };
    std::array<int, 2> hold { 0, 0 };
    int channels = 2;
};

// What every bar draws inside its track (the caller clips to the track's shape first).
// The meter: its columns 3 apart (4 when that puts their edges on whole points), on a scale from -60 dB at the bottom to +6 dB at the top,
// `under` below the handle (brighter) and `over` above it, in pieces like a row of small lamps in
// the Screen style, with the lines that hold the loudest moment. `zones`: yellow from -12 dB and
// red from -3 dB (the In and Out bars). `handleY`: the place of the bar's setting.
void drawBarMeter (juce::Graphics&, const Palette&, juce::Rectangle<float> track, const MeterLevels&, float handleY,
                   juce::Colour under, juce::Colour over, bool zones);
// The handle: the bar's setting. 10 tall across the track, with a hard shadow 2 points under it
// and a thin line across its middle.
void drawBarHandle (juce::Graphics&, const Palette&, juce::Rectangle<float> track, float handleY);

//==============================================================================
// Input or Output: one bar (2026-12-04; it was a slim fader beside a meter). The meter fills the
// track: one column for a mono sound, two for stereo (the levels come from a Meter, below). The
// fader is a handle across it. Under the handle the track is shaded and the meter is brighter, as
// on every bar. Only the track takes a touch, plus 12 points above it. Unlike a mix
// bar, a touch never jumps the level: the handle moves with the finger from where it is, so a tap
// can never make the sound suddenly loud. A tap clears the clip light. A right click opens its
// sheet; so does the name under it (a Button the screen makes).
class Meter;
class Fader final : public Widget
{
public:
    // `colourLayer`: cleanLayer for Input (green), -1 for Output (the text color).
    Fader (Ui&, const juce::String& paramId, int colourLayer);

    // The levels this bar shows. Set once. The bar reads the meter only while it paints or takes
    // a touch or a key.
    void setMeter (Meter*);

    juce::Rectangle<float> track() const;     // in this part's own coordinates
    bool hitTest (int x, int y) override;
    bool helpContains (juce::Point<float> local) const override { return box().contains (local); }

    void refresh();
    void setDisplayReal (std::optional<float>);  // live morphed display value (phase 5b); empty shows active side
    float shownReal() const;
    float shownNorm() const;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void showBubble();

    const Control& info;
    Param param;
    int colourLayer;
    Meter* meter = nullptr;
    std::optional<float> displayOverride;
    float shown = -1.0f;
    bool pressed = false, moved = false;
    float startY = 0.0f, lastY = 0.0f, curValue = 0.0f;
    juce::Time lastTap;
    static constexpr float deadZone = 3.0f;   // points a finger may wobble before the fader moves
};

//==============================================================================
// The horizontal A/B Morph crossfader (phase 5b). Slides smoothly from A (0%) to B (100%).
// Direct drag across the track, Shift for fine steps, double-tap or Option-click resets to A,
// right-click or touch press-and-hold opens its sheet for exact steps and MIDI learn.
class MorphFader final : public Widget,
                         private juce::Timer
{
public:
    explicit MorphFader (Ui&);

    juce::Rectangle<float> track() const;   // 26 pt inset groove centred inside the 44 pt hit box
    juce::Rectangle<float> focusBox() const override { return track(); }
    float focusRadius() const override;
    void refresh();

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
    float valueAtX (float x) const;
    void showBubble();
    void syncEndSide();

    const Control& info;
    Param param;
    float shown = -1.0f;
    bool pressed = false, dragged = false, held = false;
    juce::Point<float> start;
    float lastX = 0.0f, curValue = 0.0f;
    juce::Time lastTap;
};

//==============================================================================
// Horizontal pre-fader Room send throw bar (phase 5c): Clean (green) or Amp (orange).
// Direct click/drag for fast dub throws, Shift for fine steps, double-click or Option-click
// resets to default, right-click or touch-hold opens its sheet for exact steps and MIDI learn.
class ThrowFader final : public Widget,
                         private juce::Timer
{
public:
    ThrowFader (Ui&, const juce::String& paramId, int colourLayer);

    juce::Rectangle<float> track() const;   // 26 pt inset groove (as the A/B Morph slider) at box().getY() + 4 inside the 44 pt hit box
    juce::Rectangle<float> focusBox() const override { return track(); }
    float focusRadius() const override;
    bool helpContains (juce::Point<float> local) const override { return track().expanded (0.0f, 6.0f).contains (local); }

    void setQuiet (bool shouldBeQuiet);
    bool isQuiet() const noexcept { return quiet; }
    void setDisplayReal (std::optional<float>);
    float shownReal() const;
    float shownNorm() const;
    void refresh();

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
    float valueAtX (float x) const;
    void showBubble();

    const Control& info;
    Param param;
    int colourLayer;
    bool quiet = false;
    std::optional<float> displayOverride;
    float shown = -1.0f;
    bool pressed = false, dragged = false, held = false;
    juce::Point<float> start;
    float lastX = 0.0f, curValue = 0.0f;
    juce::Time lastTap;
};

//==============================================================================
// The levels of the In or the Out bar, and the number under the bar: the held peak.
// (Until 2026-12-04 this part drew its own column beside the fader. Now the bar draws the
// columns; see Fader.) Green, then yellow from -12 dB, then red from -3 dB, on a scale of -60 to
// +6 dB. A line holds the loudest moment for 1.4 seconds, then falls 30 dB a second. One column
// for a mono sound, two for stereo. The number is a readout and takes no touch: a tap on the
// bar clears the clip light.
class Meter final : public Widget
{
public:
    explicit Meter (Ui&);

    static constexpr float yellowDb = MeterLevels::yellowDb, redDb = MeterLevels::redDb;
    static constexpr int holdTicks = MeterLevels::holdTicks;

    // New peak levels as plain gain (1 = full scale), from the screen's timer.
    void push (float left, float right, int numChannels);
    bool isClipped() const noexcept { return clipped; }
    void clearClip();
    float getPeakLineDb() const noexcept { return levels.loudestPeakDb(); }
    const juce::String& getReading() const noexcept { return reading; }

    // For the bar that draws the columns.
    const MeterLevels& getLevels() const noexcept { return levels; }
    std::function<void()> onLevels;   // a level, a peak line or the clip light changed

    int valueLayer = -1;    // the color of its number in a value window: cleanLayer for In

    void paint (juce::Graphics&) override;

private:
    MeterLevels levels;
    bool clipped = false;
    juce::String reading;
};

//==============================================================================
// The display across the top (phase 3b). Scope: each layer's wave as it is heard in the mix,
// in its color, and the sound going out. Blend: the last 8 seconds of the output, split into
// the three layers. A tap switches.
class Display final : public Widget
{
public:
    explicit Display (Ui&);

    enum class View { scope, blend };
    View getView() const noexcept { return view; }
    void setView (View);

    static constexpr int feedSamples = 4096;   // read from the engine on each update (25 ms of scope up to 160 kHz)
    static constexpr int historySize = 240;    // 8 seconds: one column per 1/30 second of sound

    // From the screen's timer: reads the engine's feed and keeps the blend history.
    void update();
    // The loudest sample of each layer, as heard, in the newest update (for the logo's waves).
    std::array<float, 3> getLayerPeaks() const noexcept { return newestPeaks; }
    // The blend's columns, oldest first (for the tests).
    const std::vector<std::array<float, 3>>& getHistory() const noexcept { return history; }

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void paintScope (juce::Graphics&, juce::Rectangle<float>);
    void paintBlend (juce::Graphics&, juce::Rectangle<float>);

    void pushColumn (std::array<float, 3> rms);

    View view = View::scope;
    std::array<std::vector<float>, 4> lines;
    juce::uint32 lastWritten = 0;
    bool haveRead = false, showingSound = false;
    std::array<float, 3> newestPeaks {};
    std::vector<std::array<float, 3>> history;   // RMS of Clean, Amp, Room as heard, oldest first
    std::array<double, 3> columnPower {};        // the column being filled
    int columnSamples = 0, emptyUpdates = 0, loudColumns = 0;
};

//==============================================================================
// A search box: an inset pill with a placeholder, drawn like the mockup's. A tap starts typing;
// a tap anywhere else, Return, Escape or closing the sheet stops it. It keeps its own text and
// caret, and it takes keys from the host's key monitor too (Host::keysForTyping), because in
// VST3 and CLAP on the Mac the window gets no keys of its own (phase 4, Michael's choice).
class SearchBox final : public Widget,
                        private juce::Timer
{
public:
    SearchBox (Ui&, juce::String placeholder);
    ~SearchBox() override;

    const juce::String& getText() const noexcept { return text; }
    void setText (const juce::String&);
    std::function<void()> onChange;
    std::function<void()> onReturn;
    std::function<void()> onEscape;

    void startTyping();
    void stopTyping();
    bool isTyping() const noexcept { return typing; }

    // One key, from JUCE or from the host's key monitor. Returns true when it was used.
    bool type (const juce::KeyPress&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusLost (FocusChangeType) override;

private:
    void timerCallback() override;
    void globalMouseDown (const juce::MouseEvent&);

    struct Outside final : juce::MouseListener
    {
        explicit Outside (SearchBox& o) : owner (o) {}
        void mouseDown (const juce::MouseEvent& e) override { owner.globalMouseDown (e); }
        SearchBox& owner;
    } outside { *this };

    juce::String placeholder, text;
    bool typing = false, caretOn = false;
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
