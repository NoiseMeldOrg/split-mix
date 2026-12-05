#pragma once

#include "Shadows.h"
#include "Theme.h"
#include "../Session.h"
#include "../host/Slots.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

// What every part of the screen can ask the screen for, and the small helpers they share.

namespace splitmix::ui
{
//==============================================================================
// One DAW parameter, as the screen uses it. Every change goes through the DAW,
// so the DAW can record it as automation.
class Param
{
public:
    Param (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~Param() { end(); }

    float norm() const { return p->getValue(); }                      // 0 to 1
    float real() const { return p->convertFrom0to1 (p->getValue()); } // plain units
    bool on() const { return p->getValue() >= 0.5f; }
    int index() const { return juce::roundToInt (real()); }
    float defaultNorm() const { return p->getDefaultValue(); }
    float toNorm (float realValue) const { return p->convertTo0to1 (realValue); }
    float toReal (float normValue) const { return p->convertFrom0to1 (normValue); }

    // One gesture, such as a drag: begin, any number of drags, end.
    // begin() is called by the first drag(), so a plain tap tells the DAW nothing.
    void drag (float normValue);
    void end();

    // A change in one step, such as a tap or one turn of the scroll wheel.
    void set (float normValue);
    void setReal (float realValue) { set (toNorm (realValue)); }
    void setOn (bool shouldBeOn) { set (shouldBeOn ? 1.0f : 0.0f); }
    void toggle() { setOn (! on()); }

private:
    juce::RangedAudioParameter* p = nullptr;
    bool inGesture = false;
};

//==============================================================================
// A control with a value: its name, its small step and how its value reads on the screen.
// The texts follow `design/mockup/kit.js`.
struct Control
{
    enum class Kind { percent, decibels, tone, distance, filter, pan, width, cab, morph };

    const char* paramId;
    const char* label;      // on the screen, under a tile: "Tone"
    const char* longLabel;  // in a sheet's title: "Amp tone"
    const char* help;       // the key of its help text
    Kind kind;
    float fine;             // one small step, in plain units
};

const Control& control (const juce::String& paramId);
juce::String valueText (const Control&, float realValue);
// The name under a tile. The Filter's follows its side: Filter, Low cut or High cut.
juce::String controlName (const Control&, float realValue);
// One small step up (+1) or down (-1), as the minus and plus buttons of a sheet make.
void nudge (Param&, const Control&, int direction);

juce::String percentText (float zeroToOne);
juce::String decibelText (float db);
juce::String cabName (int choice);       // "Off", "1×12", ...

//==============================================================================
// Every parameter the screen reads or sets with a tap. (A control tile and a mix bar keep
// their own Param for drags, so each drag is its own gesture.)
struct Params
{
    explicit Params (juce::AudioProcessorValueTreeState&);

    std::array<Param, 3> level, mute, solo, pan, width;
    Param input, output, levelMatch, bypass, ampOn, roomOn;
    Param ampFilter, drive, ampTone, cab, ampFlip, ampStereo, ampModel;
    Param roomFilter, roomSize, roomDistance, roomTone, roomStretch, roomFlip, roomModel;
    Param roomSendClean, roomSendAmp;
    Param abMorph;

    bool anySolo() const { return solo[0].on() || solo[1].on() || solo[2].on(); }
    // Mute wins over Solo. With any Solo on, only soloed layers are heard.
    bool audible (int layer) const { return ! mute[(size_t) layer].on() && (! anySolo() || solo[(size_t) layer].on()); }

    // The Amp and Room slots (phase 4). Set by the screen.
    const host::Slots* slots = nullptr;
    // Something plays in the slot: built in, or the user's plugin or file that loaded. An empty,
    // missing or failed slot acts as switched off.
    bool slotPlays (int layer) const
    {
        return layer == cleanLayer || slots == nullptr || slots->getSlotInfo (layer).status == host::Slots::Status::playing;
    }
    // The Amp panel and the Room panel can be switched off. Clean is always on.
    bool panelOn (int layer) const
    {
        const bool on = layer == ampLayer ? ampOn.on() : layer == roomLayer ? roomOn.on() : true;
        return on && slotPlays (layer);
    }
};

//==============================================================================
// chooseAmp and chooseRoom take the tab as `what` ("0" built in, "1" your plugins, "2" from a
// file; empty: the tab of what plays now). knobs takes the layer. presets takes optional rename id.
enum class Sheet { none, layer, tile, cabinet, chooseAmp, chooseRoom, settings, knobs, presets, about, licenses };

class LocalSettings;

// The loudest sample of each layer, left and right, since the last call: [layer][channel].
using LayerPeaks = std::array<std::array<float, 2>, 3>;

// What the screen needs from outside: the sound's meters, this computer's settings,
// and (in the standalone app only) the sound devices. The plugin window gives it.
class Host
{
public:
    virtual ~Host() = default;

    // The loudest sample of each channel since the last call, as plain gain.
    virtual std::array<float, 2> takePeaks (bool output) = 0;
    // The loudest sample of each layer as it is heard in the mix, left and right, since the last
    // call (the mix bars' meters). With a mono output both values are the same.
    virtual LayerPeaks takeLayerPeaks() = 0;
    // The display's feed: the newest `count` samples of Clean, Amp and Room as heard, and the
    // output, in mono. Returns how many samples were ever written (see Engine::readScope).
    virtual juce::uint32 readScope (const std::array<float*, 4>& dest, int count) = 0;
    virtual double sampleRate() const = 0;
    virtual int numChannels (bool output) const = 0;
    virtual float levelMatchDb() const = 0;
    virtual double latencyMs() const = 0;

    virtual bool extraOutputOn (int layer) const = 0;
    virtual void setExtraOutputOn (int layer, bool) = 0;

    virtual LocalSettings& localSettings() = 0;
    virtual std::vector<float> windowScalesThatFit() const = 0;
    virtual float windowScale() const = 0;
    virtual void setWindowScale (float) = 0;

    // The standalone app's sound and MIDI devices. Null in a DAW.
    virtual juce::AudioDeviceManager* audioDevices() = 0;

    // The Amp and Room slots: the user's plugins and files (phase 4).
    virtual host::Slots& slots() = 0;

    // Presets, undo and redo, A and B, and MIDI learn (phase 5).
    virtual Session& session() = 0;

    // Asks the user for a file (the system's file chooser), then calls `chosen` with it. Nothing
    // is called when the user cancels. `patterns`: "*.nam" or "*.wav;*.aif;*.aiff".
    virtual void chooseFile (const juce::String& title, const juce::String& patterns, std::function<void (const juce::File&)> chosen) = 0;

    // Asks the user for a folder (extra VST3 plugin folder in Settings).
    virtual void chooseFolder (const juce::String& title, std::function<void (const juce::File&)> chosen) = 0;

    // Opens a web page in the user's default browser (Support, Check for updates).
    virtual void openWebPage (const juce::String& url) = 0;

    // While the user types in a search box, the host sends it every key press meant for this
    // window (in VST3 and CLAP on the Mac the window gets none of its own, so the space bar stays
    // with the DAW). nullptr stops it. The target's keyPressed takes each key.
    virtual void keysForTyping (juce::Component* target) { juce::ignoreUnused (target); }
};

class Ui
{
public:
    virtual ~Ui() = default;

    virtual const Palette& pal() const = 0;
    virtual const Fonts& fonts() const = 0;
    virtual ShadowCache& shadows() = 0;
    virtual juce::AudioProcessorValueTreeState& state() = 0;
    virtual Params& params() = 0;
    virtual Host& host() = 0;

    // A message at the top of the window, for 5 seconds. Pass `onTap` for an actionable toast (e.g. Delete undo).
    virtual void toast (const juce::String& message, std::function<void()> onTap = {}) = 0;
    // The small value bubble above a control. `topCentre` is in the owner's own coordinates.
    virtual void bubble (juce::Component& owner, juce::Point<float> topCentre, const juce::String& text) = 0;
    // Opens a sheet. `what` is a layer number for Sheet::layer and a parameter id for Sheet::tile.
    virtual void openSheet (Sheet, const juce::String& what = {}) = 0;
    // In Help mode a key press on a part shows its help text, and changes nothing.
    // Returns true when Help took the key.
    virtual bool keyGoesToHelp (juce::Component& part, const juce::KeyPress&) = 0;
};

//==============================================================================
// A value under a control: plain small text (Soft), or in a small dark window in the
// layer's color (Screen). `line` is the 15 point line the text sits on; the window adds
// 2 points above and below. layer: cleanLayer, ampLayer, roomLayer, or -1 for the text color.
// quiet: a silent layer. dim: a control that does nothing now. warn: too hot. strong: "Off" under a bar.
enum class ValueTone { normal, quiet, dim, warn, strong };
void drawValue (juce::Graphics&, const Palette&, const Fonts&, const juce::String&, juce::Rectangle<float> line,
                int layer, ValueTone = ValueTone::normal);

//==============================================================================
// Text helpers.
float textWidth (const juce::Font&, const juce::String&);
void drawText (juce::Graphics&, const juce::Font&, juce::Colour, const juce::String&, juce::Rectangle<float>,
               juce::Justification = juce::Justification::centred, bool ellipsis = false);
// Text on several lines, wrapped at the area's width. Returns the height it took.
float drawParagraph (juce::Graphics*, const juce::Font&, juce::Colour, const juce::String&, juce::Rectangle<float>,
                     float lineHeight, juce::Justification = juce::Justification::topLeft);
} // namespace splitmix::ui
