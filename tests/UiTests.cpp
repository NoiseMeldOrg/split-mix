// Tests for Split Mix's screen. Run by ctest on every build.
//
// The screen is built with no window, and the tests send it touches the way a finger or a
// mouse would, at places on the 960 by 736 layout. Each check prints PASS or FAIL.
//
// With "--shots <folder>", the program also saves pictures of the screen: every sheet,
// both themes, both styles, and the sizes 75%, 100% and 200%. With "--cost", it times the drawing.

#include "PluginProcessor.h"
#include "host/PluginList.h"
#include "Parameters.h"
#include "engine/FilterMap.h"
#include "ui/Help.h"
#include "ui/Licenses.h"
#include "ui/Links.h"
#include "ui/Screen.h"

#include <iostream>

namespace
{
namespace id = splitmix::params::id;
using namespace splitmix::ui;
using Pt = juce::Point<float>;

int failures = 0;
int checks = 0;

void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok)
        ++failures;
    std::cout << (ok ? "PASS  " : "FAIL  ") << what << "\n";
}

// (Not named "near": the Windows headers define that word.)
bool about (float a, float b, float within = 0.51f) { return std::abs (a - b) <= within; }

//==============================================================================
// Stands in for the plugin window: fake meters, a fake feed for the display, and settings in a
// file of its own.
struct TestHost final : Host
{
    explicit TestHost (SplitMixProcessor& p)
        : proc (p), file (juce::File::createTempFile (".settings")), settings (file) {}
    ~TestHost() override { file.deleteFile(); }

    std::array<float, 2> takePeaks (bool output) override { return output ? outPeaks : inPeaks; }
    LayerPeaks takeLayerPeaks() override { return layerPeaks; }
    double sampleRate() const override { return 48000.0; }

    // The display's feed: a sine per layer (the Amp one squared off), and their sum as the output.
    // `written` grows by `samplesPerTick` on each sound tick, as the audio thread would make it.
    juce::uint32 readScope (const std::array<float*, 4>& dest, int count) override
    {
        for (int i = 0; i < count; ++i)
        {
            const auto n = (double) (written - (juce::uint32) (count - i));
            const auto phase = juce::MathConstants<double>::twoPi * 220.0 * n / 48000.0;
            const auto c = scope[0] * (float) std::sin (phase);
            const auto a = scope[1] * (float) (std::tanh (3.0 * std::sin (phase + 0.4)) / std::tanh (3.0));
            const auto r = scope[2] * (float) std::sin (phase - 1.1);
            dest[0][i] = c;
            dest[1][i] = a;
            dest[2][i] = r;
            dest[3][i] = c + a + r;
        }
        return written;
    }

    int numChannels (bool output) const override { return output ? outChannels : inChannels; }
    float levelMatchDb() const override { return matchDb; }
    double latencyMs() const override { return latency; }
    bool extraOutputOn (int layer) const override { return proc.isExtraOutputOn (layer); }
    void setExtraOutputOn (int layer, bool on) override { proc.setExtraOutputOn (layer, on); }
    LocalSettings& localSettings() override { return settings; }
    std::vector<float> windowScalesThatFit() const override { return scales; }
    float windowScale() const override { return scale; }
    void setWindowScale (float s) override { scale = s; }
    juce::AudioDeviceManager* audioDevices() override { return devices; }
    splitmix::host::Slots& slots() override { return proc; }
    splitmix::Session& session() override { return proc; }
    // The file chooser: the tests hand over a file in place of the user.
    void chooseFile (const juce::String& title, const juce::String&, std::function<void (const juce::File&)> chosen) override
    {
        askedFor = title;
        if (fileToGive.existsAsFile())
            chosen (fileToGive);
    }
    void chooseFolder (const juce::String& title, std::function<void (const juce::File&)> chosen) override
    {
        askedFor = title;
        if (folderToGive.isDirectory())
            chosen (folderToGive);
    }
    void openWebPage (const juce::String& url) override { openedUrl = url; }
    void keysForTyping (juce::Component* target) override { typingTarget = target; }
    juce::File fileToGive, folderToGive;
    juce::String askedFor, openedUrl;
    juce::Component* typingTarget = nullptr;

    SplitMixProcessor& proc;
    juce::File file;
    LocalSettings settings;
    std::array<float, 2> inPeaks { 0.126f, 0.126f }, outPeaks { 0.126f, 0.126f };   // -18 dB, as in the mockup
    LayerPeaks layerPeaks {};   // each layer as heard in the mix: [layer][left, right]
    std::array<float, 3> scope { 0.0f, 0.0f, 0.0f };   // the amplitude of each layer's sine on the display
    juce::uint32 written = 0;
    static constexpr juce::uint32 samplesPerTick = 1600;   // 48 kHz at 30 updates a second
    int inChannels = 2, outChannels = 2;
    float matchDb = -2.7f;
    double latency = 0.0;
    std::vector<float> scales { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
    float scale = 1.0f;
    juce::AudioDeviceManager* devices = nullptr;
};

//==============================================================================
// Counts what the DAW is told: each gesture must begin once and end once.
struct GestureCounter final : juce::AudioProcessorListener
{
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override
    {
        ++begins;
        if (open.contains (index))
            ++faults;       // began twice
        open.add (index);
    }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override
    {
        ++ends;
        if (! open.contains (index))
            ++faults;       // ended without a begin
        open.removeFirstMatchingValue (index);
    }

    bool balanced() const { return begins > 0 && begins == ends && open.isEmpty() && faults == 0; }
    juce::String text() const { return juce::String (begins) + " begun, " + juce::String (ends) + " ended, " + juce::String (faults) + " faults"; }

    int begins = 0, ends = 0, faults = 0;
    juce::Array<int> open;
};

// A plugin, its screen, and a finger.
struct Rig
{
    Rig() : host (proc), screen (proc.getState(), host)
    {
        proc.addListener (&gestures);
        screen.setVisible (true);   // no window, but touches only find parts that count as visible
        screen.tick();
    }
    ~Rig() { proc.removeListener (&gestures); }

    float value (const char* paramId)
    {
        auto* p = proc.getState().getParameter (paramId);
        return p->convertFrom0to1 (p->getValue());
    }

    void set (const char* paramId, float realValue)
    {
        auto* p = proc.getState().getParameter (paramId);
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        screen.tick();
    }

    // One tick of the screen's clock while sound plays: the feed moves on, as the audio thread would move it.
    void soundTick()
    {
        host.written += TestHost::samplesPerTick;
        screen.tick();
    }

    // A made-up sound for the pictures: the meters, the bars, the logo and the display all move.
    void playSound (int ticks = 120)
    {
        for (int i = 0; i < ticks; ++i)
        {
            // Notes every quarter second, falling away between them.
            const auto env = 0.25f + 0.75f * std::exp (-(float) (i % 8) / 3.0f);
            host.scope = { 0.22f * env, 0.20f * env, 0.10f * env };
            host.layerPeaks = {{ { 0.36f * env, 0.33f * env }, { 0.24f * env, 0.22f * env }, { 0.07f * env, 0.08f * env } }};
            host.inPeaks = { 0.4f * env, 0.37f * env };
            host.outPeaks = { 0.45f * env, 0.42f * env };
            soundTick();
        }
    }

    std::array<int, 3> levels() { return { juce::roundToInt (value (id::cleanLevel)), juce::roundToInt (value (id::ampLevel)), juce::roundToInt (value (id::roomLevel)) }; }
    bool levelsAre (int c, int a, int r) { const auto l = levels(); return l[0] == c && l[1] == a && l[2] == r; }
    juce::String levelsText() { const auto l = levels(); return juce::String (l[0]) + ", " + juce::String (l[1]) + ", " + juce::String (l[2]); }

    // A touch. Places are on the 960 by 736 layout.
    juce::MouseEvent event (Pt at, bool dragged, juce::ModifierKeys withMods) const
    {
        return { juce::Desktop::getInstance().getMainMouseSource(), target->getLocalPoint (&screen, at), withMods,
                 juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                 juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                 target, target, clock, target->getLocalPoint (&screen, downAt), downTime, 1, dragged };
    }

    void down (Pt at, bool rightClick = false)
    {
        target = screen.getComponentAt (at);
        downAt = at;
        downTime = clock;
        mods = rightClick ? juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier) : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        if (target != nullptr)
            target->mouseDown (event (at, false, mods));
    }

    void move (Pt at)
    {
        clock += juce::RelativeTime::milliseconds (16);
        if (target != nullptr)
            target->mouseDrag (event (at, true, mods));
    }

    void up (Pt at)
    {
        clock += juce::RelativeTime::milliseconds (16);
        if (target != nullptr)
            target->mouseUp (event (at, at != downAt, mods));
        target = nullptr;
        screen.tick();
    }

    void tap (Pt at) { down (at); up (at); clock += juce::RelativeTime::milliseconds (600); }
    void quickTap (Pt at) { down (at); up (at); clock += juce::RelativeTime::milliseconds (100); }
    void rightClick (Pt at) { down (at, true); up (at); clock += juce::RelativeTime::milliseconds (600); }

    // A click with a key held: juce::ModifierKeys::altModifier or commandModifier.
    void tapWith (Pt at, int heldKey)
    {
        target = screen.getComponentAt (at);
        downAt = at;
        downTime = clock;
        mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | heldKey);
        if (target != nullptr)
            target->mouseDown (event (at, false, mods));
        up (at);
        clock += juce::RelativeTime::milliseconds (600);
    }

    // Drags in small steps, like a finger.
    void drag (Pt from, Pt to, int steps = 12)
    {
        down (from);
        for (int i = 1; i <= steps; ++i)
            move (from + (to - from) * ((float) i / (float) steps));
        up (to);
        clock += juce::RelativeTime::milliseconds (600);
    }

    void wheel (Pt at, float deltaY)
    {
        target = screen.getComponentAt (at);
        downAt = at;
        juce::MouseWheelDetails w;
        w.deltaX = 0.0f;
        w.deltaY = deltaY;
        w.isReversed = false;
        w.isSmooth = false;
        w.isInertial = false;
        if (target != nullptr)
            target->mouseWheelMove (event (at, false, {}), w);
        target = nullptr;
        screen.tick();
    }

    // Lets timers run, for a press and hold.
    void wait (int ms)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
        clock += juce::RelativeTime::milliseconds (ms);
    }

    void tapButton (const juce::String& name)
    {
        if (auto* b = screen.getSheets().findButton (name))
        {
            showInSheet (*b);
            tap (screen.getLocalPoint (b, b->box().getCentre()));
        }
        else
            check (false, "the sheet has a button named " + name);
    }

    // A part further down a sheet is scrolled into the middle of the view first, as a finger would do.
    void showInSheet (Widget& w)
    {
        if (auto* list = w.findParentComponentOfClass<juce::Viewport>(); list != nullptr && list->getViewedComponent() != nullptr)
        {
            const auto area = list->getViewedComponent()->getLocalArea (&w, w.box().getSmallestIntegerContainer());
            const auto view = list->getViewArea();
            if (! view.reduced (0, 50).contains (area))
            {
                list->setViewPosition (0, juce::jmax (0, area.getCentreY() - view.getHeight() / 2));
                juce::Thread::sleep (120);   // the list comes to rest (a touch while it glides only stops it)
            }
        }
    }

    // A part of the screen by the name a screen reader says.
    Widget* part (const juce::String& title)
    {
        for (auto* c : screen.getChildren())
            if (auto* w = dynamic_cast<Widget*> (c); w != nullptr && w->getTitle() == title)
                return w;
        return nullptr;
    }

    juce::Image picture (float scale) { return screen.createComponentSnapshot (screen.getLocalBounds(), true, scale); }

    SplitMixProcessor proc;
    GestureCounter gestures;
    TestHost host;
    Screen screen;
    juce::Component* target = nullptr;
    Pt downAt;
    juce::Time clock { 2026, 11, 2, 12, 0, 0, 0, false }, downTime;
    juce::ModifierKeys mods;
};

// Places on the layout (design/mockup/built/1-plugin.html, measured; see design/README.md).
constexpr float barX[] { 549.0f, 655.0f, 761.0f };   // the middle of each bar
constexpr float trackTop = 288.0f, trackHeight = 313.0f;
float trackY (float level) { return trackTop + (1.0f - level) * trackHeight; }
constexpr float barIconY = 250.0f;                    // the icon above each track
constexpr float barNameY = 628.0f, barNumberY = 650.0f; // the name under a bar, and its number
constexpr float msY = 689.0f;                          // the middle of M and S
float muteX (int k) { return 525.0f + 106.0f * (float) k; }
float soloX (int k) { return 573.0f + 106.0f * (float) k; }

// The panel tiles: Amp is Filter, Drive, Tone, Cab; Room is Filter, Size, Distance, Stretch.
float tileX (int i) { constexpr float x[] { 187.0f, 268.0f, 350.0f, 431.0f }; return x[i]; }   // the middle of each tile
constexpr float ampTileY = 292.5f, roomTileY = 632.5f;
const Pt ampFilterTile { tileX (0), ampTileY }, driveTile { tileX (1), ampTileY }, ampToneTile { tileX (2), ampTileY }, cabTile { tileX (3), ampTileY };
const Pt roomFilterTile { tileX (0), roomTileY }, sizeTile { tileX (1), roomTileY }, distanceTile { tileX (2), roomTileY }, stretchTile { tileX (3), roomTileY };

// In and Out: full-height rails (phase 5b), one bar each with the meter in it, the name under it, then the held peak.
const Pt inputTrack { 76.0f, 400.0f }, outputTrack { 884.0f, 400.0f };   // the middle of each bar's track
const Pt inputName { 76.0f, 664.0f }, outputName { 884.0f, 664.0f };
const Pt inPeakNumber { 76.0f, 701.0f }, outPeakNumber { 884.0f, 701.0f };   // the held peak, under each name
constexpr float faderTrackHeight = 452.0f;

// The Amp and Room panels' top rows (y: Amp, Room) and Room send panel (phase 5c).
constexpr float switchX = 438.0f, flipX = 378.0f, nameX = 309.0f, leftX = 175.0f, rightX = 443.0f;
constexpr float ampRowY = 191.0f, roomRowY = 531.0f, ampPickY = 232.0f, roomPickY = 572.0f;
const Pt cleanSendTrack { 228.0f, 476.0f }, ampSendTrack { 390.0f, 476.0f };
const Pt cleanSendPill { 285.0f, 449.5f }, ampSendPill { 447.0f, 449.5f };
const Pt matchLabel { 720.0f, 191.0f }, matchSwitch { 780.0f, 191.0f };
const Pt display { 655.0f, 116.0f };
const Pt nothing { 300.0f, 730.0f };   // the gap under the panels

// The header and A/B Morph panel (phase 5b Candidate D).
const Pt splitMixName { 100.0f, 34.0f }, presetPrev { 249.7f, 34.0f }, presetName { 397.7f, 34.0f }, presetNext { 545.7f, 34.0f };
const Pt undoKey { 640.0f, 34.0f }, redoKey { 690.0f, 34.0f };
const Pt sideA { 175.0f, 130.0f }, sideB { 443.0f, 130.0f };
const Pt morphTrack { 309.0f, 130.0f }, morphReadout { 437.0f, 89.0f };
const Pt help { 748.0f, 34.0f }, gear { 798.0f, 34.0f }, bypass { 856.0f, 34.0f }, logo { 914.0f, 34.0f };

//==============================================================================
void testBars()
{
    std::cout << "\nMix bars\n";
    {
        Rig r;
        check (r.levelsAre (70, 60, 35), "the bars start at 70, 60 and 35: " + r.levelsText());

        // Only the track takes a touch. The name, the number, the icon and the gaps do nothing.
        r.tap ({ barX[1], barIconY });   // the icon above the Amp track
        r.tap ({ barX[1], 270.0f });     // low on the icon, more than 12 points above the track
        r.tap ({ 602.0f, 400.0f });      // the gap between Clean and Amp
        r.tap ({ 498.0f, 400.0f });      // left of the Clean bar
        r.tap ({ 602.0f, msY });         // between Clean's S and Amp's M
        r.tap ({ 655.0f, msY });         // the gap between M and S
        r.tap ({ 708.0f, msY });         // between Amp's S and Room's M
        check (r.levelsAre (70, 60, 35), "taps on the icon, the gaps and around the buttons change no level: " + r.levelsText());

        r.tap ({ barX[1], barNameY });   // the name "Amp"
        check (r.levelsAre (70, 60, 35) && r.screen.getSheets().getKind() == Sheet::layer, "a tap on a bar's name opens its sheet and changes no level");
        r.tapButton ("Done");
        r.tap ({ barX[1], barNumberY }); // the number under the name
        check (r.levelsAre (70, 60, 35), "a tap on a bar's number changes no level");
        r.tapButton ("Done");
        check (! r.screen.getSheets().isOpen(), "Done closes the sheet");
    }
    {
        Rig r;
        r.tap ({ barX[0], trackY (0.25f) });
        check (about (r.value (id::cleanLevel), 25.0f), "a touch on a track sets that bar: Clean " + juce::String (r.value (id::cleanLevel), 1));
        r.tap ({ barX[2], trackTop - 9.0f });   // 9 points above the Room track: still its touch zone
        check (about (r.value (id::roomLevel), 100.0f), "a touch just above a track sets the bar to the top: Room " + juce::String (r.value (id::roomLevel), 1));
    }
    {
        // A finger that drifts sideways while it moves one bar does not change the next bar.
        Rig r;
        for (const float drift : { 30.0f, 34.0f, 38.0f })
        {
            r.drag ({ barX[1], trackY (0.6f) }, { barX[1] + drift, trackY (0.2f) });
            check (about (r.value (id::roomLevel), 35.0f) && about (r.value (id::cleanLevel), 70.0f) && about (r.value (id::ampLevel), 20.0f, 1.0f),
                   "a drag down the Amp bar with " + juce::String (drift, 0) + " points of sideways drift moves only Amp: " + r.levelsText());
            r.set (id::ampLevel, 60.0f);
        }

        // Even a finger that ends over the Room bar stays on Amp, once it has started up or down.
        r.down ({ barX[1], trackY (0.6f) });
        r.move ({ barX[1] + 2.0f, trackY (0.6f) + 14.0f });
        r.move ({ barX[2], trackY (0.3f) });
        r.up ({ barX[2], trackY (0.3f) });
        check (about (r.value (id::roomLevel), 35.0f) && about (r.value (id::ampLevel), 30.0f, 1.0f), "a finger that started down the Amp bar and ends over Room still moves only Amp: " + r.levelsText());
    }
    {
        // One finger, sideways across all three, sets all three.
        Rig r;
        r.drag ({ barX[0], trackY (0.5f) }, { barX[2], trackY (0.5f) }, 20);
        check (r.levelsAre (50, 50, 50), "a sweep at half height sets all three bars to 50: " + r.levelsText());
        r.drag ({ barX[2], trackY (0.99f) }, { barX[0], trackY (0.99f) }, 20);
        check (r.levelsAre (99, 99, 99), "a sweep back along the top sets all three to 99: " + r.levelsText());

        // A very fast sweep that jumps over the middle bar still sets it.
        r.down ({ barX[0], trackY (0.2f) });
        r.move ({ barX[2], trackY (0.4f) });
        r.up ({ barX[2], trackY (0.4f) });
        check (about (r.value (id::ampLevel), 30.0f, 1.0f), "a sweep that jumps from Clean to Room gives Amp the value in between: " + r.levelsText());
    }
    {
        Rig r;
        r.quickTap ({ barX[1], trackY (0.6f) });
        r.quickTap ({ barX[1], trackY (0.6f) });
        check (about (r.value (id::ampLevel), 60.0f, 1.0f), "two quick taps on a track reset nothing: Amp " + juce::String (r.value (id::ampLevel), 1));

        // A long touch on a track never opens a sheet.
        r.down ({ barX[1], trackY (0.6f) });
        r.wait (700);
        r.up ({ barX[1], trackY (0.6f) });
        check (! r.screen.getSheets().isOpen(), "a long touch on a bar's track opens no sheet");

        r.rightClick ({ barX[2], trackY (0.5f) });
        check (r.screen.getSheets().getKind() == Sheet::layer && about (r.value (id::roomLevel), 35.0f), "a right click on a track opens the layer's sheet and changes no level");
        r.tapButton ("Done");

        r.wheel ({ barX[0], trackY (0.5f) }, 0.1f);
        check (r.value (id::cleanLevel) > 70.5f, "the scroll wheel moves a bar: Clean " + juce::String (r.value (id::cleanLevel), 1));
        r.wheel ({ barX[0], barIconY }, 0.1f);
        const auto before = r.value (id::cleanLevel);
        r.wheel ({ barX[0], barIconY - 7.0f }, 0.1f);
        check (about (r.value (id::cleanLevel), before, 0.01f), "the scroll wheel over a bar's icon does nothing");
    }
    {
        // Two fingers on two bars, as on a touch screen. Each finger keeps its own bar.
        Rig r;
        auto& bars = r.screen.getBars();
        bars.down (0, 0, { barX[0], trackY (0.5f) });
        bars.down (1, 2, { barX[2], trackY (0.2f) });
        bars.move (0, { barX[0], trackY (0.9f) });
        check (about (r.value (id::cleanLevel), 90.0f, 1.0f) && about (r.value (id::roomLevel), 20.0f, 1.0f),
               "two fingers: the first moves Clean to 90 and leaves Room at 20: " + r.levelsText());
        bars.up (0);
        bars.move (1, { barX[2], trackY (0.6f) });
        check (about (r.value (id::roomLevel), 60.0f, 1.0f) && about (r.value (id::cleanLevel), 90.0f, 1.0f),
               "two fingers: after the first lifts, the second still moves Room to 60: " + r.levelsText());
        bars.up (1);
        check (r.gestures.balanced(), "two fingers: the DAW saw each bar's gesture begin once and end once (" + r.gestures.text() + ")");

        // The mouse and the first finger share a number. A second touch-down with no lift in
        // between must still end the first touch's gesture.
        bars.down (0, 0, { barX[0], trackY (0.3f) });
        bars.down (0, 2, { barX[2], trackY (0.7f) });
        bars.up (0);
        check (r.gestures.balanced(), "a second touch-down for the same finger leaves no gesture open (" + r.gestures.text() + ")");
    }
    {
        // What the DAW is told during a sweep and a drag.
        Rig r;
        r.drag ({ barX[0], trackY (0.5f) }, { barX[2], trackY (0.5f) }, 20);
        r.drag ({ barX[1], trackY (0.6f) }, { barX[1] + 30.0f, trackY (0.2f) });
        r.drag (driveTile, driveTile + Pt (0.0f, -55.0f));
        check (r.gestures.balanced() && r.gestures.begins == 5, "a sweep, a bar drag and a tile drag reach the DAW as 5 gestures, each begun and ended once (" + r.gestures.text() + ")");
    }
    {
        // M (Mute) and S (Solo).
        Rig r;
        r.tap ({ muteX (0), msY });
        check (r.value (id::cleanMute) > 0.5f, "M under Clean mutes Clean");
        r.tap ({ soloX (1), msY });
        check (r.value (id::ampSolo) > 0.5f, "S under Amp solos Amp");
        r.tap ({ soloX (2), msY });
        check (r.value (id::roomSolo) > 0.5f && r.value (id::ampSolo) > 0.5f, "more than one layer can be soloed");
        r.tap ({ muteX (0), msY });
        r.tap ({ muteX (2), msY });
        check (r.value (id::cleanMute) < 0.5f && r.value (id::roomMute) > 0.5f, "a second tap takes Mute off again");
        check (r.levelsAre (70, 60, 35), "M and S change no level");

        // M and S sit 4 points apart; each pair is further from the next one.
        auto& bars = r.screen.getBars();
        const auto inPair = bars.solos[0]->getShape().getX() - bars.mutes[0]->getShape().getRight();
        const auto betweenPairs = bars.mutes[1]->getShape().getX() - bars.solos[0]->getShape().getRight();
        check (about (inPair, 4.0f, 0.01f) && betweenPairs > inPair + 3.0f && about (bars.mutes[0]->getShape().getHeight(), 44.0f, 0.01f),
               "M and S are 44 points, 4 apart, and a pair is " + juce::String (betweenPairs, 0) + " points from the next pair");
    }
}

//==============================================================================
// Each mix bar's meter: how loud its layer is in the mix right now (2026-12-04; before that a
// bar had a bright part that was a share of its level).
void testLiveBars()
{
    std::cout << "\nThe meters of the mix bars\n";
    Rig r;
    auto& bars = r.screen.getBars();
    const auto all = [&r] (float left, float right) { r.host.layerPeaks = {{ { left, right }, { left, right }, { left, right } }}; };
    const auto levels = [&bars] () { return juce::String (bars.getLevelDb (0), 1) + ", " + juce::String (bars.getLevelDb (1), 1) + ", " + juce::String (bars.getLevelDb (2), 1) + " dB"; };

    check (bars.getLevelDb (0) <= -99.0f && bars.getLevelDb (1) <= -99.0f && bars.getLevelDb (2) <= -99.0f, "with no sound, no bar's meter shows a level");

    all (0.25f, 0.125f);   // -12 dB left, -18 dB right
    r.screen.tick();
    check (about (bars.getLevelDb (0), -12.04f, 0.05f) && about (bars.getLevelDb (1), -12.04f, 0.05f) && about (bars.getLevelDb (2), -12.04f, 0.05f)
           && about (bars.getPeakLineDb (0), -12.04f, 0.05f) && bars.showsMeter (0) && bars.showsMeter (1) && bars.showsMeter (2),
           "each bar's meter shows how loud its layer is in the mix, and a line holds the loudest moment: " + levels());

    // The same scale as the In and Out meters.
    r.host.outPeaks = { 0.25f, 0.125f };
    r.screen.tick();
    check (about (r.screen.getMeter (true).getPeakLineDb(), bars.getPeakLineDb (0), 0.01f), "a layer as loud as the output reads the same as the Out meter");

    r.set (id::cleanMute, 1.0f);
    check (! bars.showsMeter (0) && bars.showsMeter (1), "a muted layer shows no meter, the others keep theirs");
    r.set (id::cleanMute, 0.0f);

    r.set (id::ampSolo, 1.0f);
    check (! bars.showsMeter (0) && bars.showsMeter (1) && ! bars.showsMeter (2), "with Amp soloed, only Amp shows its meter");
    r.set (id::ampSolo, 0.0f);

    r.set (id::roomOn, 0.0f);
    check (! bars.showsMeter (2) && bars.showsMeter (0), "a switched-off Room shows no meter");
    r.set (id::roomOn, 1.0f);

    r.set (id::bypass, 1.0f);
    check (! bars.showsMeter (0) && ! bars.showsMeter (1) && ! bars.showsMeter (2), "while bypassed, no bar shows a meter");
    r.set (id::bypass, 0.0f);

    // It falls like the In and Out meters: about 27 dB a second, and the line holds for 1.4 seconds.
    all (0.25f, 0.25f);
    r.screen.tick();
    all (0.0f, 0.0f);
    r.screen.tick();
    const auto afterOne = bars.getLevelDb (0);
    for (int i = 0; i < 30; ++i)
        r.screen.tick();
    check (afterOne > -14.0f && bars.getLevelDb (0) < afterOne - 20.0f && about (bars.getPeakLineDb (0), -12.04f, 0.05f),
           "when the sound stops, the meter falls about 27 dB in a second, and the line still holds the loudest moment: " + levels());

    // A touch still sets a mix bar at once: the handle jumps to the finger (only the look changed).
    r.tap ({ barX[1], 500.0f });
    const auto track = bars.bars[1]->track() + bars.bars[1]->getPosition().toFloat();
    check (about (r.value (id::ampLevel), 100.0f * (1.0f - (500.0f - track.getY()) / track.getHeight()), 0.6f), "a touch on a mix bar's track still sets its level at once: Amp " + juce::String (r.value (id::ampLevel), 1) + "%");

    // A mono output: one column.
    Rig m;
    m.host.outChannels = 1;
    m.host.layerPeaks = {{ { 0.25f, 0.9f }, { 0.25f, 0.9f }, { 0.25f, 0.9f } }};
    m.screen.tick();
    check (about (m.screen.getBars().getLevelDb (0), -12.04f, 0.05f), "with a mono output a bar's meter reads one column only: " + juce::String (m.screen.getBars().getLevelDb (0), 1) + " dB");

    // What a mix bar draws: its own color over and under the handle, and never the yellow or the
    // red of the In and Out meters, even at full level.
    Rig d;
    d.host.layerPeaks = {{ { 1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f } }};
    d.screen.tick();
    const auto picture = d.picture (1.0f);
    auto& ampBar = *d.screen.getBars().bars[1];
    const auto& p = ampBar.pal();
    const auto area = (ampBar.track() + ampBar.getPosition().toFloat()).getSmallestIntegerContainer();
    int over = 0, under = 0, warning = 0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
        {
            const auto c = picture.getPixelAt (x, y).withAlpha (1.0f);
            over += c == p.bar[ampLayer].over ? 1 : 0;
            under += c == p.bar[ampLayer].under ? 1 : 0;
            warning += (c == p.lamp || c == p.solo) ? 1 : 0;
        }
    check (over > 200 && under > 200 && warning == 0, "a mix bar's meter is in its own color, brighter under the handle, with no yellow and no red ("
           + juce::String (under) + " brighter pixels, " + juce::String (over) + " plainer, " + juce::String (warning) + " yellow or red)");

    // A layer that comes back starts from nothing: no old line from before it was muted.
    Rig q;
    q.host.layerPeaks = {{ { 0.5f, 0.5f }, { 0.5f, 0.5f }, { 0.5f, 0.5f } }};
    q.screen.tick();
    q.set (id::cleanMute, 1.0f);
    q.host.layerPeaks = {{ { 0.01f, 0.01f }, { 0.01f, 0.01f }, { 0.01f, 0.01f } }};
    q.set (id::cleanMute, 0.0f);
    check (about (q.screen.getBars().getPeakLineDb (0), -40.0f, 0.1f) && about (q.screen.getBars().getPeakLineDb (1), -6.02f, 0.05f),
           "an unmuted layer's line starts again, and the others keep theirs: " + juce::String (q.screen.getBars().getPeakLineDb (0), 1) + " and " + juce::String (q.screen.getBars().getPeakLineDb (1), 1) + " dB");
}

//==============================================================================
void testTiles()
{
    std::cout << "\nControl tiles\n";
    Rig r;

    r.drag (driveTile, driveTile + Pt (0.0f, -55.0f));
    check (about (r.value (id::ampDrive), 12.0f, 0.3f), "a drag up by a quarter of the range moves Drive from 0 to +12 dB: " + juce::String (r.value (id::ampDrive), 1));

    r.quickTap (driveTile);
    r.quickTap (driveTile);
    check (about (r.value (id::ampDrive), 0.0f, 0.01f), "a double tap resets Drive: " + juce::String (r.value (id::ampDrive), 1));

    r.tap (driveTile);
    check (about (r.value (id::ampDrive), 0.0f, 0.01f) && ! r.screen.getSheets().isOpen(), "one tap on a tile changes nothing");

    // Cab moves one step per tap: 2x12, 4x12, Off, 1x12.
    juce::String steps;
    for (int i = 0; i < 4; ++i)
    {
        r.tap (cabTile);
        steps << juce::roundToInt (r.value (id::ampCab));
    }
    check (steps == "3012", "Cab moves one step per tap, and never lands on the cab file: " + steps);

    // Holding the mouse still on a tile must not hijack a drag into opening a sheet.
    r.down (sizeTile);
    r.wait (Tile::holdMs + 150);
    check (! r.screen.getSheets().isOpen(), "mouse hold on Size does not hijack drags with a sheet");
    r.up (sizeTile);
    check (about (r.value (id::roomSize), 50.0f, 0.01f), "mouse hold changes no value");

    // Right click opens the tile's sheet.
    r.rightClick (sizeTile);
    check (r.screen.getSheets().getKind() == Sheet::tile, "right click on Size opens its sheet");

    r.tapButton ("A little more");
    check (about (r.value (id::roomSize), 51.0f, 0.01f), "plus in the sheet adds one exact step: Size " + juce::String (r.value (id::roomSize), 1));
    r.tapButton ("A little less");
    r.tapButton ("A little less");
    check (about (r.value (id::roomSize), 49.0f, 0.01f), "minus takes one exact step: Size " + juce::String (r.value (id::roomSize), 1));
    r.tapButton ("Reset");
    check (about (r.value (id::roomSize), 50.0f, 0.01f), "Reset in the sheet brings Size back to 50%");
    r.tapButton ("Done");

    // A finger that moves is a drag, not a press and hold.
    r.down (driveTile);
    r.move (driveTile + Pt (0.0f, -20.0f));
    r.wait (Tile::holdMs + 150);
    r.up (driveTile + Pt (0.0f, -20.0f));
    check (! r.screen.getSheets().isOpen() && r.value (id::ampDrive) > 1.0f, "a finger that moves on a tile drags it and opens no sheet");

    r.rightClick (cabTile);
    check (r.screen.getSheets().getKind() == Sheet::cabinet, "a right click on Cab opens the list of cabinets");
    r.tapButton (cabName (1));
    check (juce::roundToInt (r.value (id::ampCab)) == 1, "a tap in the list chooses that cabinet");
    r.tapButton ("Done");

    // The other tiles of both panels take a drag.
    r.drag (ampToneTile, ampToneTile + Pt (0.0f, -22.0f));
    r.drag (distanceTile, distanceTile + Pt (0.0f, -22.0f));
    r.drag (stretchTile, stretchTile + Pt (0.0f, 22.0f));
    check (r.value (id::ampTone) > 10.0f && r.value (id::roomDistance) > 9.5f && r.value (id::roomStretch) < 92.0f,
           "Amp Tone, Distance and Room Stretch each follow a drag");

    // Dimmed, not locked: a tile on an off panel draws dim yet stays editable.
    r.set (id::roomOn, 0.0f);
    auto* szTile = dynamic_cast<Tile*> (r.part ("Room size"));
    r.drag (sizeTile, sizeTile + Pt (0.0f, -60.0f));
    check (szTile != nullptr && szTile->isOff() && ! szTile->isLocked() && r.value (id::roomSize) > 65.0f,
           "with the Room off, its tiles draw dim yet stay editable");
}

//==============================================================================
// The Filter: one knob per panel, like a DJ filter.
void testFilter()
{
    std::cout << "\nThe Filter\n";
    Rig r;
    const auto& amp = control (id::ampFilter);
    const auto& room = control (id::roomFilter);
    const auto nameOf = [&r] (const char* paramId) { return controlName (control (paramId), r.value (paramId)); };
    const auto textOf = [&r] (const char* paramId) { return valueText (control (paramId), r.value (paramId)); };

    check (controlName (amp, 0.0f) == "Filter" && valueText (amp, 0.0f) == "Off", "in the middle the Filter tile says Filter, Off");
    check (controlName (amp, 50.0f) == "Low cut" && valueText (amp, 50.0f).endsWith (" Hz") && ! valueText (amp, 50.0f).contains ("k"),
           "turned up it says Low cut, in Hz: " + valueText (amp, 50.0f));
    check (controlName (amp, -50.0f) == "High cut" && valueText (amp, -50.0f).endsWith (" kHz"),
           "turned down it says High cut, in kHz: " + valueText (amp, -50.0f));
    check (valueText (amp, 3.0f) == "Off" && valueText (room, -3.0f) == "Off", "close to the middle it is still Off");

    // The text a DAW shows, and text typed into a DAW.
    auto* p = r.proc.getState().getParameter (id::ampFilter);
    const auto typed = [p] (const juce::String& t) { return p->convertFrom0to1 (p->getValueForText (t)); };
    check (p->getName (100) == "Amp filter" && r.proc.getState().getParameter (id::roomFilter)->getName (100) == "Room filter",
           "a DAW sees Amp filter and Room filter");
    check (p->getText (p->convertTo0to1 (0.0f), 100) == "Off" && p->getText (p->convertTo0to1 (100.0f), 100) == "Low cut 500 Hz"
               && p->getText (p->convertTo0to1 (-100.0f), 100) == "High cut 1.0 kHz",
           "a DAW reads Off, Low cut 500 Hz and High cut 1.0 kHz: " + p->getText (p->convertTo0to1 (-100.0f), 100));
    check (about (splitmix::filter::lowCutHz (typed ("Low cut 120 Hz")), 120.0f, 1.0f) && about (splitmix::filter::highCutHz (typed ("High cut 5 kHz")), 5000.0f, 20.0f)
               && about (typed ("Off"), 0.0f, 0.01f),
           "text typed into a DAW sets the Filter: Low cut 120 Hz, High cut 5 kHz, Off");
    check (p->getText (p->getValueForText ("Low cut 120 Hz"), 100) == "Low cut 120 Hz", "Low cut 120 Hz comes back as the same words");
    check (about (splitmix::filter::lowCutHz (typed ("150")), 150.0f, 1.0f) && about (splitmix::filter::highCutHz (typed ("4000")), 4000.0f, 20.0f),
           "a bare number bigger than the knob's range is a frequency: 150 is a 150 Hz low cut, 4000 a 4 kHz high cut");

    // The tiles.
    r.drag (ampFilterTile, ampFilterTile + Pt (0.0f, -55.0f));
    check (nameOf (id::ampFilter) == "Low cut" && r.value (id::ampFilter) > 40.0f, "dragging the Amp Filter up makes it a low cut: " + nameOf (id::ampFilter) + ", " + textOf (id::ampFilter));
    r.drag (ampFilterTile, ampFilterTile + Pt (0.0f, 110.0f));
    check (nameOf (id::ampFilter) == "High cut" && r.value (id::ampFilter) < -40.0f, "dragging it down makes it a high cut: " + nameOf (id::ampFilter) + ", " + textOf (id::ampFilter));
    r.quickTap (ampFilterTile);
    r.quickTap (ampFilterTile);
    check (nameOf (id::ampFilter) == "Filter" && textOf (id::ampFilter) == "Off", "a double tap puts it back in the middle: Filter, Off");

    check (! r.screen.getSheets().isOpen() && about (r.value (id::roomFilter), 0.0f, 0.001f), "the Room's Filter starts in the middle");
    r.drag (roomFilterTile, roomFilterTile + Pt (0.0f, 55.0f));
    check (nameOf (id::roomFilter) == "High cut", "the Room's Filter, the first of its four tiles, dragged down is a high cut: " + textOf (id::roomFilter));
    r.drag (roomFilterTile, roomFilterTile + Pt (0.0f, -110.0f));
    check (nameOf (id::roomFilter) == "Low cut", "dragged up it is a low cut: " + textOf (id::roomFilter));
    r.quickTap (roomFilterTile);
    r.quickTap (roomFilterTile);
    check (nameOf (id::roomFilter) == "Filter" && textOf (id::roomFilter) == "Off", "a double tap resets the Room's Filter");

    r.rightClick (roomFilterTile);
    check (r.screen.getSheets().getKind() == Sheet::tile, "a right click on the Room's Filter opens its sheet");
    r.tapButton ("A little more");
    check (about (r.value (id::roomFilter), 2.0f, 0.01f), "plus moves it one step up");
    r.tapButton ("Done");

    // Dimmed, not locked: Amp Filter draws dim when Amp is off yet stays editable.
    r.set (id::ampOn, 0.0f);
    r.drag (ampFilterTile, ampFilterTile + Pt (0.0f, -55.0f));
    check (r.value (id::ampFilter) > 30.0f, "with the Amp off, its Filter draws dim yet stays editable");
}

//==============================================================================
// Input and Output: one bar each, with the meter in it.
void testFaders()
{
    std::cout << "\nInput and Output faders\n";
    {
        Rig r;
        r.tap (inputTrack);
        r.tap (inputTrack + Pt (0.0f, -150.0f));
        check (about (r.value (id::input), 0.0f, 0.01f), "a tap on the Input fader never jumps the level: Input " + juce::String (r.value (id::input), 1));

        // The first 3 points of a drag are the dead zone (a wobble moves nothing), so a drag moves 3 points less.
        const auto deadDb = 48.0f * 3.0f / faderTrackHeight;
        r.drag (inputTrack, inputTrack + Pt (0.0f, -faderTrackHeight * 0.25f));
        check (about (r.value (id::input), 12.0f - deadDb, 0.3f), "a drag up by a quarter of the track moves Input a quarter of its range (less the 3 point dead zone), from 0 to about +12 dB: " + juce::String (r.value (id::input), 1));
        r.drag (inputTrack + Pt (0.0f, 100.0f), inputTrack + Pt (0.0f, 100.0f - faderTrackHeight * 0.125f));
        check (about (r.value (id::input), 18.0f - 2.0f * deadDb, 0.3f), "a second drag starts from where the fader is, wherever the finger lands: " + juce::String (r.value (id::input), 1));
        check (r.gestures.balanced() && r.gestures.begins == 2, "two drags reach the DAW as 2 gestures, each begun and ended once (" + r.gestures.text() + ")");

        r.drag (inputTrack, inputTrack + Pt (0.0f, faderTrackHeight * 2.0f));
        check (about (r.value (id::input), -24.0f, 0.01f), "a long drag down stops at the bottom, -24 dB");

        const auto before = r.gestures.begins;
        r.drag (inputTrack, inputTrack + Pt (1.0f, -2.5f), 4);
        check (about (r.value (id::input), -24.0f, 0.01f) && r.gestures.begins == before,
               "a finger that wobbles less than 3 points moves nothing and tells the DAW nothing");
    }
    {
        Rig r;
        r.wheel (inputTrack, 0.1f);
        check (r.value (id::input) > 0.5f, "the scroll wheel moves Input: " + juce::String (r.value (id::input), 1));
        r.wheel (outputTrack, -0.1f);
        check (r.value (id::output) <= -0.45f, "and Output: " + juce::String (r.value (id::output), 1));

        r.set (id::output, 0.0f);
        r.rightClick (outputTrack);
        check (r.screen.getSheets().getKind() == Sheet::tile, "a right click on the Output fader opens its sheet");
        r.tapButton ("A little less");
        check (about (r.value (id::output), -0.5f, 0.01f), "minus takes Output down by 0.5 dB: " + juce::String (r.value (id::output), 1));
        r.tap ({ 60.0f, 400.0f });   // the dark veil beside the sheet
        check (! r.screen.getSheets().isOpen(), "a tap beside a sheet closes it");

        r.set (id::input, 0.0f);
        r.tap (inputName);
        check (r.screen.getSheets().getKind() == Sheet::tile, "a tap on the name under the Input fader opens its sheet");
        r.tapButton ("A little less");
        check (about (r.value (id::input), -0.5f, 0.01f), "and that sheet is the Input's: minus takes it to -0.5 dB");
        r.tapButton ("Done");
        r.tap (outputName);
        r.tapButton ("A little more");
        check (about (r.value (id::output), 0.0f, 0.01f), "the name under the Output fader opens the Output's sheet");
        r.tapButton ("Done");

        // A long touch on a fader's track opens nothing, and changes nothing.
        r.down (inputTrack);
        r.wait (Tile::holdMs + 150);
        r.up (inputTrack);
        check (! r.screen.getSheets().isOpen() && about (r.value (id::input), -0.5f, 0.01f), "a long touch on a fader opens no sheet");

        // Only the track takes a touch, plus 12 points above it.
        const auto track = r.screen.getFader (false).track() + r.screen.getFader (false).getPosition().toFloat();
        r.drag ({ inputTrack.x, track.getY() - 20.0f }, { inputTrack.x, track.getY() - 60.0f });
        check (about (r.value (id::input), -0.5f, 0.01f), "a drag that starts on the fader's icon, above its track, does nothing");
    }
}

//==============================================================================
// The meters: three zones, and a line that holds the peak.
void testMeters()
{
    std::cout << "\nMeters\n";
    Rig r;
    auto& in = r.screen.getMeter (false);

    r.host.inPeaks = { 0.5f, 0.5f };   // -6 dB
    r.screen.tick();
    check (about (in.getPeakLineDb(), -6.02f, 0.05f) && in.getReading() == decibelText (-6.0f), "the peak line and the number show the loudest moment: " + in.getReading());

    r.host.inPeaks = { 0.01f, 0.01f };   // -40 dB
    for (int i = 0; i < Meter::holdTicks; ++i)
        r.screen.tick();
    check (about (in.getPeakLineDb(), -6.02f, 0.05f), "the peak line holds for 1.4 seconds (" + juce::String (Meter::holdTicks) + " ticks): " + juce::String (in.getPeakLineDb(), 1) + " dB");
    for (int i = 0; i < 10; ++i)
        r.screen.tick();
    check (in.getPeakLineDb() < -14.0f && in.getPeakLineDb() > -18.0f,
           "then it falls about 30 dB a second: " + juce::String (in.getPeakLineDb(), 1) + " dB a third of a second later");
    for (int i = 0; i < 60; ++i)
        r.screen.tick();
    check (about (in.getPeakLineDb(), -40.0f, 0.1f) && in.getReading() == decibelText (-40.0f), "and it never falls below the level: " + in.getReading());

    r.host.inPeaks = { 1.2f, 0.5f };
    r.screen.tick();
    check (in.isClipped() && ! r.screen.getMeter (true).isClipped(), "a level over full scale lights the In clip light, and only that one");
    r.host.inPeaks = { 0.1f, 0.1f };
    r.screen.tick();
    check (in.isClipped(), "the clip light stays on after the level falls");
    r.tap (inputTrack);
    check (! in.isClipped() && about (r.value (id::input), 0.0f, 0.01f), "a tap on the bar clears it, and moves no level");
    r.host.inPeaks = { 1.2f, 0.5f };
    r.screen.tick();
    r.host.inPeaks = { 0.1f, 0.1f };
    r.screen.tick();
    r.drag (inputTrack, inputTrack + Pt (0.0f, -30.0f));
    check (in.isClipped(), "a drag of the handle does not clear it");
    r.wheel (inputTrack, 0.05f);
    r.tap (inPeakNumber);
    check (in.isClipped(), "nor does the scroll wheel, nor a tap on the number under the bar (a readout)");
    r.rightClick (inputTrack);
    check (in.isClipped() && r.screen.getSheets().getKind() == Sheet::tile, "a right click opens the Input sheet and leaves the light on");
    r.tapButton ("Done");
    const auto inputBefore = r.value (id::input);
    r.screen.getFader (false).keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
    check (! in.isClipped() && about (r.value (id::input), inputBefore, 0.001f), "Return on the bar clears it, and moves no level");

    // The Out bar works the same way.
    auto& out = r.screen.getMeter (true);
    r.host.outPeaks = { 0.5f, 1.3f };
    r.screen.tick();
    r.host.outPeaks = { 0.1f, 0.1f };
    r.screen.tick();
    const auto outputBefore = r.value (id::output);
    check (out.isClipped() && ! in.isClipped(), "a level over full scale going out lights the Out clip light only");
    r.tap (outputTrack);
    check (! out.isClipped() && about (r.value (id::output), outputBefore, 0.001f), "a tap on the Out bar clears it, and moves no level");

    Rig m;
    m.host.inChannels = 1;
    m.host.inPeaks = { 0.25f, 0.9f };
    m.screen.tick();
    check (about (m.screen.getMeter (false).getPeakLineDb(), -12.04f, 0.05f),
           "with a mono sound the meter reads one channel only: " + juce::String (m.screen.getMeter (false).getPeakLineDb(), 1) + " dB");
}

//==============================================================================
// The display across the top.
void testDisplay()
{
    std::cout << "\nThe display\n";
    Rig r;
    auto& d = r.screen.getDisplay();

    check (d.getView() == Display::View::scope, "the display starts on the scope");
    r.tap (display);
    check (d.getView() == Display::View::blend, "a tap switches it to the blend");
    r.tap (display);
    check (d.getView() == Display::View::scope, "a second tap switches it back");
    r.drag (display, display + Pt (120.0f, 0.0f));
    check (d.getView() == Display::View::scope, "a drag across it changes nothing");

    const auto waves = r.screen.getLogoWaves();
    check (about (waves[0], 0.45f, 0.01f) && about (waves[1], 0.45f, 0.01f) && about (waves[2], 0.45f, 0.01f), "with no sound, the logo's waves rest at 45%");

    r.host.scope = { 0.2f, 0.2f, 0.1f };
    for (int i = 0; i < 4; ++i)
        r.soundTick();
    const auto peaks = d.getLayerPeaks();
    check (peaks[0] > 0.15f && peaks[1] > 0.15f && peaks[2] > 0.05f, "the display hears each layer: " + juce::String (peaks[0], 2) + ", " + juce::String (peaks[1], 2) + ", " + juce::String (peaks[2], 2));
    const auto loud = r.screen.getLogoWaves();
    check (loud[0] > 0.7f && loud[1] > 0.7f && loud[2] > 0.55f, "and the logo's three waves light up with the three layers: "
           + juce::String (loud[0], 2) + ", " + juce::String (loud[1], 2) + ", " + juce::String (loud[2], 2));

    r.host.scope = { 0.0f, 0.2f, 0.0f };
    for (int i = 0; i < 20; ++i)
        r.soundTick();
    const auto ampOnly = r.screen.getLogoWaves();
    check (ampOnly[0] < 0.5f && ampOnly[1] > 0.7f && ampOnly[2] < 0.5f, "with only the amp heard, only the middle wave stays lit");

    // An extra tick with no new samples (a tap on the screen runs one) changes nothing: the
    // waves keep their peaks for a moment, and the blend gets no empty column.
    r.host.scope = { 0.2f, 0.2f, 0.2f };
    for (int i = 0; i < 4; ++i)
        r.soundTick();
    const auto columns = d.getHistory();
    const auto held = d.getLayerPeaks();
    for (int i = 0; i < 3; ++i)
        r.screen.tick();
    check (d.getHistory() == columns, "a tick with no new sound adds no column to the blend, so it never gets a gap");
    check (d.getLayerPeaks() == held, "and the logo's waves do not dip on such a tick");
    for (int i = 0; i < 8; ++i)
        r.screen.tick();
    const auto still = d.getLayerPeaks();
    check (still[0] <= 0.0f && still[1] <= 0.0f && still[2] <= 0.0f, "when no new sound arrives for a while, the display hears nothing");

    // Big DAW blocks: 4800 samples every third tick (more than the feed holds) still make one
    // column per 1/30 second of sound.
    {
        Rig big;
        big.host.scope = { 0.2f, 0.2f, 0.2f };
        for (int i = 0; i < 30; ++i)
        {
            if (i % 3 == 0)
                big.host.written += 4800;
            big.screen.tick();
        }
        int loudColumns = 0;
        for (const auto& c : big.screen.getDisplay().getHistory())
            loudColumns += c[0] + c[1] + c[2] > 1.0e-6f ? 1 : 0;
        check (loudColumns == 30, "big blocks fill the blend evenly, one column per 1/30 second of sound: " + juce::String (loudColumns) + " columns from 1 second");
    }

    // Help mode explains it, and a tap does not switch it.
    r.tap (help);
    r.tap (display);
    check (r.screen.getMessage() == helpText ("band") && d.getView() == Display::View::scope, "in Help mode a tap on the display explains it, and does not switch it");
    r.tap (help);
}

//==============================================================================
void testPanelsAndHeader()
{
    std::cout << "\nPanels and header\n";
    Rig r;

    r.tap ({ switchX, ampRowY });
    check (r.value (id::ampOn) < 0.5f, "the Amp switch turns the amp off");
    check (r.screen.getMessage().contains ("amp is off"), "and a message says the amp is off");
    r.tap ({ switchX, ampRowY });
    r.tap ({ switchX, roomRowY });
    check (r.value (id::ampOn) > 0.5f && r.value (id::roomOn) < 0.5f, "the Room switch turns the room off");
    r.tap ({ switchX, roomRowY });

    r.tap ({ flipX, ampRowY });
    r.tap ({ flipX, roomRowY });
    check (r.value (id::ampFlip) > 0.5f && r.value (id::roomFlip) > 0.5f, "the two Flip buttons flip the amp and the room");

    r.tap ({ rightX, ampPickY });
    check (juce::roundToInt (r.value (id::ampModel)) == 1, "the right arrow steps to the next built-in amp");
    r.tap ({ leftX, ampPickY });
    r.tap ({ leftX, ampPickY });
    check (juce::roundToInt (r.value (id::ampModel)) == 5, "the left arrow steps back, and round to the last one");
    r.tap ({ rightX, roomPickY });
    check (juce::roundToInt (r.value (id::roomModel)) == 1, "the right arrow in the Room panel steps to the next room");

    r.tap ({ nameX, ampPickY });
    check (r.screen.getSheets().getKind() == Sheet::chooseAmp, "a tap on the amp's name opens the list");
    r.tapButton ("British crunch");
    check (juce::roundToInt (r.value (id::ampModel)) == 2, "a tap in the list chooses that amp");
    if (auto* runs = r.screen.getSheets().findSegmented (1))
    {
        const auto b = runs->box();
        r.tap (r.screen.getLocalPoint (runs, Pt (b.getRight() - 40.0f, b.getCentreY())));
    }
    check (r.value (id::ampStereo) > 0.5f, "Stereo in the amp list makes the amp run in stereo");
    r.tapButton ("Done");

    r.tap ({ nameX, roomPickY });
    check (r.screen.getSheets().getKind() == Sheet::chooseRoom, "a tap on the room's name opens the list");
    r.set (id::roomOn, 0.0f);
    r.tapButton ("Large hall");
    check (juce::roundToInt (r.value (id::roomModel)) == 4 && r.value (id::roomOn) > 0.5f, "a room chosen from the list plays, even if the Room was off");
    r.tapButton ("Done");

    r.tap (cleanSendTrack);
    check (about (r.value (id::roomSendClean), 50.0f, 5.0f), "tapping the Clean room throw bar jumps it to ~50%");
    r.set (id::roomSendClean, 0.0f);
    r.set (id::ampOn, 0.0f);
    r.tap (ampSendTrack);
    check (r.screen.getAmpSendFader().isQuiet() && about (r.value (id::roomSendAmp), 50.0f, 5.0f),
           "with the amp off, the Amp throw bar draws dim yet stays editable");
    r.set (id::roomSendAmp, 100.0f);
    r.set (id::ampOn, 1.0f);

    r.tap (matchLabel);
    check (r.value (id::levelMatch) < 0.5f, "a tap on Level match turns it off");
    check (about (r.value (id::output), -2.7f, 0.05f) && r.screen.getMessage().contains ("Output took over"),
           "switched off, Output takes over the -2.7 dB Level match was adding, so the level does not jump: Output " + juce::String (r.value (id::output), 1));
    r.tap (matchSwitch);
    check (r.value (id::levelMatch) > 0.5f, "a tap on its switch turns it on again");
    check (about (r.value (id::output), 0.0f, 0.05f) && r.screen.getMessage().contains ("Output gave back"),
           "switched on, Output gives it back: Output " + juce::String (r.value (id::output), 1));

    r.set (id::output, 11.0f);
    r.host.matchDb = 3.0f;
    r.tap (matchLabel);
    check (about (r.value (id::output), 12.0f, 0.05f) && r.screen.getMessage().contains ("reached its limit, so the level changes by 2.0 dB"),
           "when Output cannot take it all, it stops at +12 dB and the message says the level changes by 2.0 dB");
    r.host.matchDb = -2.7f;
    r.set (id::output, 0.0f);
    r.set (id::levelMatch, 1.0f);
    check (about (r.value (id::output), 0.0f, 0.05f), "a change of the switch from the DAW (automation) leaves Output alone");

    const auto beforeBypassMsg = r.screen.getMessage();
    r.tap (bypass);
    check (r.value (id::bypass) > 0.5f && r.screen.getMessage() == beforeBypassMsg, "the Bypass button bypasses quietly with no toast");
    r.tap (bypass);
    check (r.value (id::bypass) < 0.5f, "a second tap turns Split Mix on again");

    // The logo switches between dark and light.
    check (r.screen.pal().dark, "the screen starts dark");
    r.tap (logo);
    check (! r.screen.pal().dark && r.host.settings.getTheme() == LocalSettings::Theme::light, "a tap on the Noise Meld logo switches to light, and the setting is kept");
    r.tap (logo);
    check (r.screen.pal().dark, "a second tap switches back to dark");

    // Header controls (phase 5): About, presets, Undo, Redo, A and B are all live.
    r.tap (splitMixName);
    check (r.screen.getSheets().getKind() == Sheet::about, "tapping Split Mix opens About");
    r.tapButton ("Done");

    r.tap (presetName);
    check (r.screen.getSheets().getKind() == Sheet::presets, "tapping preset name opens Presets");
    r.tapButton ("Done");

    const auto startPreset = r.proc.getCurrentPresetName();
    r.tap (presetNext);
    check (r.proc.getCurrentPresetName() != startPreset, "next preset arrow steps forward");
    r.tap (presetPrev);
    check (r.proc.getCurrentPresetName() == startPreset, "previous preset arrow steps back");

    const float prevClean = r.value (id::cleanLevel);
    r.tap ({ barX[0], barNameY });
    r.tapButton ("A little more: Clean level");
    r.tapButton ("Done");
    check (r.proc.canUndo() && ! about (r.value (id::cleanLevel), prevClean, 0.1f), "parameter edit enables Undo");
    r.tap (undoKey);
    check (about (r.value (id::cleanLevel), prevClean, 0.1f) && r.proc.canRedo(), "tapping Undo restores value and enables Redo");
    r.tap (redoKey);
    check (! about (r.value (id::cleanLevel), prevClean, 0.1f), "tapping Redo brings change back");

    check (r.proc.getHeardSide() == 0, "A/B starts on A");
    r.tap (sideB);
    check (r.proc.getHeardSide() == 1, "tapping right side of A/B switches to B");
    r.tap (sideA);
    check (r.proc.getHeardSide() == 0, "tapping left side of A/B switches back to A");

    // The A/B Morph controls sit in the A/B Morph panel above Amp (phase 5b Candidate D).
    if (auto* mf = r.part ("A/B morph"))
        check (mf->getShape() == juce::Rectangle<float> (205.0f, 108.0f, 208.0f, 44.0f), "the A/B morph crossfader is 208 by 44 in the A/B Morph panel");
    else
        check (false, "the screen has the A/B morph crossfader");

    // The panels leave 12 points at the bottom, as at the top.
    const auto lowest = juce::jmax (r.screen.getMeter (false).getShape().getBottom(), r.screen.getBars().mutes[0]->getShape().getBottom());
    check (lowest <= (float) Screen::height - 12.0f && Screen::height == 736, "the window is 960 by 736, and nothing reaches the 12 points at the bottom");
}

//==============================================================================
void testSheetsAndSettings()
{
    std::cout << "\nSheets and settings\n";
    Rig r;

    r.tap ({ barX[1], barNameY });
    r.tapButton ("A little more: Amp level");
    check (about (r.value (id::ampLevel), 61.0f, 0.01f), "plus in the layer sheet adds 1% to the level");
    r.tapButton ("A little more: Amp pan");
    r.tapButton ("A little more: Amp pan");
    check (about (r.value (id::ampPan), 10.0f, 0.01f), "plus on Pan moves the layer right by 5 each time: " + juce::String (r.value (id::ampPan), 1));
    r.tapButton ("A little less: Amp width");
    check (about (r.value (id::ampWidth), 95.0f, 0.01f), "minus on Width takes 5% off: " + juce::String (r.value (id::ampWidth), 1));
    r.tapButton ("Reset this layer");
    check (about (r.value (id::ampLevel), 60.0f, 0.01f) && about (r.value (id::ampPan), 0.0f, 0.01f) && about (r.value (id::ampWidth), 100.0f, 0.01f),
           "Reset this layer brings back level, pan and width");
    r.tapButton ("Done");

    r.tap (gear);
    check (r.screen.getSheets().getKind() == Sheet::settings, "the gear opens the settings");

    const auto pick = [&r] (int segment, float fromLeft)
    {
        if (auto* s = r.screen.getSheets().findSegmented (segment))
            r.tap (r.screen.getLocalPoint (s, Pt (s->box().getX() + s->box().getWidth() * fromLeft, s->box().getCentreY())));
        else
            check (false, "the settings have choice row " + juce::String (segment));
    };

    pick (0, 0.9f);
    check (about (r.host.scale, 2.0f, 0.001f), "Window size: the last choice asks for 200%");
    pick (0, 0.1f);
    check (about (r.host.scale, 0.75f, 0.001f), "Window size: the first choice asks for 75%");

    pick (1, 0.1f);
    check (! r.screen.pal().dark, "Theme: Light makes the screen light");
    pick (1, 0.9f);
    check (r.host.settings.getTheme() == LocalSettings::Theme::system, "Theme: Follow the computer is kept as the setting");
    pick (1, 0.5f);
    check (r.screen.pal().dark && r.host.settings.getTheme() == LocalSettings::Theme::dark, "Theme: Dark makes the screen dark");

    check (r.screen.pal().screen() && r.host.settings.getStyle() == Style::screen, "the style starts as Screen");
    pick (2, 0.75f);
    check (! r.screen.pal().screen() && r.host.settings.getStyle() == Style::soft, "Style: Soft gives the screen the soft look, and the setting is kept");
    pick (2, 0.25f);
    check (r.screen.pal().screen() && r.host.settings.getStyle() == Style::screen, "Style: Screen brings the Screen look back");

    check (! r.proc.isExtraOutputOn (0) && ! r.proc.isExtraOutputOn (1) && ! r.proc.isExtraOutputOn (2), "the extra outputs start off");
    r.tapButton ("Amp on outputs 5 and 6");
    check (! r.proc.isExtraOutputOn (0) && r.proc.isExtraOutputOn (1) && ! r.proc.isExtraOutputOn (2), "the Amp switch turns on the Amp output only");
    r.tapButton ("Done");

    // Only the sizes that fit on the screen are offered.
    r.host.scales = { 0.75f, 1.0f };
    r.host.scale = 1.0f;
    r.tap (gear);
    pick (0, 0.9f);
    check (about (r.host.scale, 1.0f, 0.001f), "on a small screen the biggest choice is 100%");
    r.tapButton ("Done");

    // On a touch screen a finger scrolls a sheet, and the list moves with the finger. The finger
    // is then still over the control it landed on when it lifts. That must not count as a tap.
    {
        const std::function<juce::Viewport* (juce::Component&)> findList = [&] (juce::Component& c) -> juce::Viewport*
        {
            for (auto* child : c.getChildren())
            {
                if (auto* v = dynamic_cast<juce::Viewport*> (child))
                    return v;
                if (auto* v = findList (*child))
                    return v;
            }
            return nullptr;
        };
        const auto scrollWithFinger = [&findList] (Rig& rig, Pt start, int by)
        {
            auto* list = findList (rig.screen.getSheets());
            const auto y0 = list != nullptr ? list->getViewPositionY() : 0;
            rig.down (start);
            for (int i = 1; i <= 10; ++i)
            {
                if (list != nullptr)
                    list->setViewPosition (0, y0 + by * i / 10);   // what JUCE's drag to scroll does
                const auto moved = list != nullptr ? (float) (list->getViewPositionY() - y0) : 0.0f;
                rig.move (start - Pt (0.0f, moved));
            }
            const auto moved = list != nullptr ? list->getViewPositionY() - y0 : 0;
            rig.up (start - Pt (0.0f, (float) moved));
            juce::Thread::sleep (120);   // the list comes to rest (a touch while it glides only stops it)
            return moved;
        };

        Rig f;
        f.tap (gear);
        auto* size = f.screen.getSheets().findSegmented (0);
        auto* theme = f.screen.getSheets().findSegmented (1);
        const auto moved = scrollWithFinger (f, f.screen.getLocalPoint (size, Pt (size->box().getRight() - 40.0f, size->box().getCentreY())), 60);
        check (moved > 30 && about (f.host.scale, 1.0f, 0.001f), "a finger that lands on Window size and scrolls the settings by " + juce::String (moved) + " points leaves the size alone");
        scrollWithFinger (f, f.screen.getLocalPoint (theme, Pt (theme->box().getX() + 40.0f, theme->box().getCentreY())), 40);
        check (f.screen.pal().dark, "a finger that lands on Light and scrolls leaves the theme alone");
        if (auto* sw = f.screen.getSheets().findButton ("Amp on outputs 5 and 6"))
        {
            f.showInSheet (*sw);
            check (f.screen.getComponentAt (f.screen.getLocalPoint (sw, sw->box().getCentre())) == sw, "the extra output switch is in view before the finger lands on it");
            scrollWithFinger (f, f.screen.getLocalPoint (sw, sw->box().getCentre()), -40);
            check (! f.proc.isExtraOutputOn (1), "a finger that lands on an extra output switch and scrolls leaves the switch alone");
            f.tapButton ("Amp on outputs 5 and 6");
            check (f.proc.isExtraOutputOn (1), "a plain tap on that switch still works after the scroll");
        }
        f.tapButton ("Done");

        f.tap ({ nameX, ampPickY });   // the amp list: six rows, five show
        if (auto* row = f.screen.getSheets().findButton ("High gain stack"))
        {
            const auto listMoved = scrollWithFinger (f, f.screen.getLocalPoint (row, row->box().getCentre()), 40);
            check (listMoved > 20 && juce::roundToInt (f.value (id::ampModel)) == 0, "a finger that scrolls the amp list by " + juce::String (listMoved) + " points chooses no amp");
            f.tapButton ("High gain stack");
            check (juce::roundToInt (f.value (id::ampModel)) == 4, "a plain tap on a row still chooses that amp");
        }
    }

    // The extra output switches are saved with the project.
    juce::MemoryBlock saved;
    r.proc.getStateInformation (saved);
    SplitMixProcessor other;
    other.setStateInformation (saved.getData(), (int) saved.getSize());
    check (other.isExtraOutputOn (1) && ! other.isExtraOutputOn (0), "a saved project brings the extra output switches back");
}

//==============================================================================
// The first start on a computer: dark, with a short text at the top that says how to get help.
// The controls work at once. It is done when the text was on a window that shows for two seconds.
void testFirstStart()
{
    std::cout << "\nThe first start\n";
    const int twoSeconds = 60, tenSeconds = 300;   // ticks of the 30 Hz clock
    const auto pendingInFile = [] (const juce::File& f) { return LocalSettings (f).firstStartPending(); };
    const auto doneInFile = [] (const juce::File& f) { return LocalSettings (f).firstStartDoneForTests(); };   // reads the value itself
    const auto steps = [] (Screen& screen, int count, bool shows = true) { for (int i = 0; i < count; ++i) screen.firstStartStep (shows); };

    Rig r;
    check (r.host.settings.getTheme() == LocalSettings::Theme::dark && r.screen.pal().dark, "with no settings yet, the look is dark");
    check (r.screen.getMessage().isEmpty(), "a screen that no window shows says nothing yet (a DAW can make it in a scan)");

    steps (r.screen, 1);
    check (r.screen.getMessage() == firstStartHint() && ! r.screen.isHelpOn(), "the first time it shows on this computer, a text at the top says how to get help, and Help is off");
    r.tap ({ muteX (0), msY });
    check (r.value (id::cleanMute) > 0.5f, "the controls work from the first moment");
    r.tap ({ muteX (0), msY });
    check (pendingInFile (r.host.file), "a window that just opened has not used up the first start");

    steps (r.screen, twoSeconds - 2);
    check (pendingInFile (r.host.file), "nor has one that showed for less than two seconds");
    steps (r.screen, 3);
    check (doneInFile (r.host.file) && ! pendingInFile (r.host.file), "after two seconds on the screen, the first start is done");
    check (r.screen.getMessage() == firstStartHint(), "and the text stays for now");
    steps (r.screen, tenSeconds);
    check (r.screen.getMessage().isEmpty(), "after ten seconds the text goes away");
    steps (r.screen, tenSeconds);
    check (r.screen.getMessage().isEmpty() && ! r.screen.isHelpOn(), "it does not come back in the same window");
    {
        Screen next (r.proc.getState(), r.host);
        steps (next, 5);
        check (next.getMessage().isEmpty(), "the next window on this computer opens with no text");
    }

    // A host may make a window, throw it away at once, and make it again.
    {
        Rig t;
        {
            Screen thrownAway (t.proc.getState(), t.host);
            steps (thrownAway, 5);
            check (thrownAway.getMessage() == firstStartHint(), "a window that the host throws away at once shows the text");
        }
        check (pendingInFile (t.host.file), "but it does not use up the first start");
        steps (t.screen, 1);
        check (t.screen.getMessage() == firstStartHint(), "so the window that stays shows the text too");
    }

    // A window that the host hides again: its time does not count while nobody can see it.
    {
        Rig h;
        steps (h.screen, 1);
        steps (h.screen, 3 * tenSeconds, false);
        check (h.screen.getMessage() == firstStartHint() && pendingInFile (h.host.file), "the text on a hidden window does not use up the first start, however long");
    }

    // Another message is at the top when the window first shows: it goes first.
    {
        Rig m;
        m.screen.toast ("Something else");
        steps (m.screen, twoSeconds + 5);
        check (m.screen.getMessage() == "Something else" && pendingInFile (m.host.file), "the first start text waits for another message, and the first start stays open");
        m.screen.setHelp (true);
        m.screen.setHelp (false);   // leaving Help clears the top
        steps (m.screen, 1);
        check (m.screen.getMessage() == firstStartHint(), "when the top is free, the text shows");
    }

    // The user taps ? while the text is up: Help takes the top, and the ten seconds do not take it away.
    {
        Rig q;
        steps (q.screen, 5);
        q.tap (help);
        check (q.screen.isHelpOn() && q.screen.getMessage() == helpIntro(), "a tap on ? during the text starts Help as usual");
        steps (q.screen, tenSeconds + 5);
        check (q.screen.isHelpOn() && q.screen.getMessage() == helpIntro() && doneInFile (q.host.file), "Help keeps the top after the ten seconds, and the first start is done");
        q.tap (help);
        check (! q.screen.isHelpOn() && q.screen.getMessage().isEmpty(), "and leaving Help leaves the top empty");
    }

    // A newer message replaces the text after its two seconds: the ten seconds do not take that one away.
    {
        Rig n;
        steps (n.screen, twoSeconds + 5);
        n.screen.toast ("A newer message");
        steps (n.screen, tenSeconds + 5);
        check (n.screen.getMessage() == "A newer message" && doneInFile (n.host.file), "a newer message is not removed when the text's time is over");
    }

    // A message replaces the text before its two seconds: the first start stays open, and the text comes back.
    {
        Rig b;
        steps (b.screen, 10);
        b.screen.toast ("A plugin did not load");
        steps (b.screen, tenSeconds);
        check (b.screen.getMessage() == "A plugin did not load" && ! doneInFile (b.host.file), "a message that takes the top in the first two seconds does not end the first start");
        b.screen.setHelp (true);
        b.screen.setHelp (false);   // leaving Help clears the top
        steps (b.screen, 1);
        check (b.screen.getMessage() == firstStartHint(), "and the text comes back when the top is free");
        steps (b.screen, twoSeconds + 1);
        check (doneInFile (b.host.file), "then its two seconds end the first start");
    }

    // A window that is hidden and then shown again goes on from where it was.
    {
        Rig a;
        steps (a.screen, twoSeconds / 2);
        steps (a.screen, tenSeconds, false);
        check (! doneInFile (a.host.file), "one second on the screen and a long time hidden is not enough");
        steps (a.screen, twoSeconds / 2 + 1);
        check (doneInFile (a.host.file) && a.screen.getMessage() == firstStartHint(), "shown again for the second second, it ends the first start");
    }

    // Two windows of two plugins in one program are open at the first start.
    {
        Rig two;
        Screen other (two.proc.getState(), two.host);
        steps (two.screen, 1);
        steps (other, 1);
        check (two.screen.getMessage() == firstStartHint() && other.getMessage() == firstStartHint(), "two windows that are open at the first start both show the text");
        steps (two.screen, twoSeconds + 1);
        check (doneInFile (two.host.file) && other.getMessage() == firstStartHint(), "when one ends the first start, the other keeps its text for its ten seconds");
        steps (other, tenSeconds);
        check (other.getMessage().isEmpty(), "and then it goes away there too");
    }

    // Two plugins that were loaded before either window showed.
    {
        const auto shared = juce::File::createTempFile (".settings");
        {
            LocalSettings one (shared), two (shared);
            check (one.firstStartPending() && two.firstStartPending(), "two loaded plugins both see a first start that is not done");
            one.finishFirstStart();
            check (! one.firstStartPending() && ! two.firstStartPending(), "when one of them ends it, the other one sees that in the file");
            two.setWindowScale (1.5f);
            check (! two.firstStartPending() && about (two.getWindowScale(), 1.5f, 0.001f), "asking again keeps a setting that is not saved yet");
        }   // both write what they hold as they go away
        {
            LocalSettings third (shared);
            check (! third.firstStartPending() && about (third.getWindowScale(), 1.5f, 0.001f), "and the file keeps both: the first start and the other setting");
        }
        shared.deleteFile();
    }

    // In a real window, the screen's own clock does all of it. (The checks above give the steps by hand.)
    {
        Rig w;
        w.screen.addToDesktop (0);
        w.screen.setVisible (true);
        w.screen.tick();
        if (w.screen.isShowing())
        {
            check (w.screen.getMessage() == firstStartHint() && pendingInFile (w.host.file), "in a real window, the first tick of the clock shows the text");
            for (int i = 0; i < twoSeconds + 1; ++i)
                w.screen.tick();
            check (w.screen.getMessage() == firstStartHint() && doneInFile (w.host.file), "and two seconds of the clock end the first start");
        }
        else
            std::cout << "SKIP  there is no window system here, so the first start in a real window is not checked\n";
        w.screen.removeFromDesktop();
    }

    // A settings folder that cannot be written: no text, not even once. The text at every start would be worse.
    {
        const auto notAFolder = juce::File::createTempFile (".txt");
        notAFolder.replaceWithText ("x");
        {
            LocalSettings blocked (notAFolder.getChildFile ("Split Mix.settings"));
            check (! blocked.firstStartPending() && ! blocked.firstStartPending(), "when the settings cannot be saved, there is no first start");
        }
        notAFolder.deleteFile();
    }

    // Split Mix keeps its own files side by side, and on Linux not straight in the home folder.
    {
        const auto folder = LocalSettings::defaultFile().getParentDirectory();
        check (splitmix::MidiMap::defaultFile().getParentDirectory() == folder
                   && splitmix::host::PluginList::defaultListFile().getParentDirectory() == folder,
               "the settings, the MIDI map and the plugin list live in one folder: " + folder.getFullPathName());
       #if JUCE_LINUX || JUCE_BSD
        check (folder == juce::File ("~/.config/Noise Meld"), "on Linux that folder is ~/.config/Noise Meld");
       #endif
    }
}

void testHelp()
{
    std::cout << "\nHelp mode\n";
    Rig r;
    const auto before = r.proc.getState().copyState().toXmlString();

    r.tap (help);
    check (r.screen.isHelpOn() && r.screen.getMessage() == helpIntro(), "a tap on ? turns Help on and says how it works");

    struct Spot { Pt at; const char* key; };
    const Spot spots[] {
        { logo, "nm" }, { splitMixName, "wm" }, { presetName, "preset" }, { undoKey, "undo" },
        { redoKey, "redo" }, { sideA, "ab" }, { sideB, "ab" }, { morphTrack, "abm" }, { morphReadout, "abm" },
        { gear, "gear" }, { bypass, "byp" }, { display, "band" },
        { inputTrack, "input" }, { inputName, "lab_io" }, { inPeakNumber, "input" }, { outputTrack, "output" }, { outputName, "lab_io" }, { outPeakNumber, "output" },
        { { switchX, ampRowY }, "pwr_amp" }, { { switchX, roomRowY }, "pwr_room" }, { { flipX, ampRowY }, "flip_amp" }, { { flipX, roomRowY }, "flip_room" },
        { { nameX, ampPickY }, "name_amp" }, { { nameX, roomPickY }, "name_room" }, { { leftX, ampPickY }, "step" }, { { rightX, roomPickY }, "step" },
        { ampFilterTile, "afilt" }, { driveTile, "drive" }, { ampToneTile, "atone" }, { cabTile, "cab" },
        { roomFilterTile, "rfilt" }, { sizeTile, "size" }, { distanceTile, "dist" }, { stretchTile, "stretch" },
        { cleanSendTrack, "send_clean" }, { cleanSendPill, "send_clean" }, { ampSendTrack, "send_amp" }, { ampSendPill, "send_amp" },
        { matchLabel, "match" }, { { barX[0], 400.0f }, "bar_clean" }, { { barX[1], barIconY }, "bar_amp" }, { { barX[2], 400.0f }, "bar_room" },
        { { muteX (0), msY }, "mute" }, { { soloX (1), msY }, "solo" }, { { barX[2], barNameY }, "lab" } };

    int explained = 0;
    juce::String missed;
    for (const auto& s : spots)
    {
        r.tap (s.at);
        if (helpText (s.key).isNotEmpty() && r.screen.getMessage() == helpText (s.key))
            ++explained;
        else
            missed << s.key << " ";
    }
    check (explained == (int) std::size (spots), "in Help mode a tap on each of " + juce::String ((int) std::size (spots)) + " controls shows its own text" + (missed.isEmpty() ? juce::String() : " (missed: " + missed + ")"));

    r.drag ({ barX[0], trackY (0.5f) }, { barX[2], trackY (0.5f) });
    r.drag (driveTile, driveTile + Pt (0.0f, -60.0f));
    r.drag (ampFilterTile, ampFilterTile + Pt (0.0f, -60.0f));
    r.drag (inputTrack, inputTrack + Pt (0.0f, -60.0f));
    r.wheel ({ barX[1], 400.0f }, 0.2f);
    r.wheel (outputTrack, 0.2f);
    check (before == r.proc.getState().copyState().toXmlString() && ! r.screen.getSheets().isOpen(), "in Help mode nothing changes, and no sheet opens");

    r.tap (nothing);
    check (r.screen.getMessage() == helpIntro(), "a tap on nothing shows how Help works again");
    r.tap ({ 288.0f, 417.0f });
    check (r.screen.getMessage() == helpIntro(), "hovering or tapping 'pre-fader' in Help mode does not hit the Clean send pill");

    r.tap (help);
    check (! r.screen.isHelpOn() && r.screen.getMessage().isEmpty(), "a second tap on ? leaves Help");
    r.tap ({ muteX (0), msY });
    check (r.value (id::cleanMute) > 0.5f, "and the controls work again");
}

//==============================================================================
void testRules()
{
    std::cout << "\nTouch and focus rules\n";
    Rig r;

    // Everything that can be tapped is at least 44 points tall, counting the invisible area
    // around a small control. And no control takes keyboard focus from a click.
    const auto audit = [&r] (const juce::String& where)
    {
        juce::String tooSmall, grabbers, overlaps;
        int count = 0;
        const std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
        {
            std::vector<std::pair<Widget*, juce::Rectangle<float>>> siblings;
            for (auto* child : c.getChildren())
            {
                if (auto* w = dynamic_cast<Widget*> (child))
                {
                    if (! w->isVisible())
                        continue;
                    if (dynamic_cast<Meter*> (w) != nullptr)
                        continue;   // a readout that takes no touch: the peak number under the In and Out bars
                    ++count;
                    if (w->touchArea().getHeight() < 43.99f)
                        tooSmall << (w->getTitle().isNotEmpty() ? w->getTitle() : w->helpKey) << " (" << juce::String (w->touchArea().getHeight(), 1) << "), ";
                    if (w->getMouseClickGrabsKeyboardFocus())
                        grabbers << w->getTitle() << ", ";
                    if (dynamic_cast<MixBars*> (w) == nullptr)
                    {
                        auto rTouch = w->touchArea() + w->getPosition().toFloat();
                        // Fader's real hitTest only covers the track (y+50..bottom+4), not the icon area above it.
                        if (auto* f = dynamic_cast<Fader*> (w))
                        {
                            const auto b = f->box();
                            rTouch = juce::Rectangle<float> (b.getX() - 4.0f, b.getY() + 50.0f, b.getWidth() + 8.0f, b.getHeight() - 46.0f) + f->getPosition().toFloat();
                        }
                        for (const auto& [other, otherRect] : siblings)
                        {
                            const auto hit = rTouch.getIntersection (otherRect);
                            if (hit.getWidth() > 0.5f && hit.getHeight() > 0.5f)
                                overlaps << other->getTitle() << " vs " << w->getTitle()
                                         << " (" << juce::String (hit.getWidth(), 1) << "x" << juce::String (hit.getHeight(), 1) << "), ";
                        }
                        siblings.push_back ({ w, rTouch });
                    }
                }
                walk (*child);
            }
        };
        walk (r.screen);
        check (tooSmall.isEmpty(), where + ": all " + juce::String (count) + " controls are at least 44 points tall" + (tooSmall.isEmpty() ? juce::String() : ". Too small: " + tooSmall));
        check (grabbers.isEmpty(), where + ": no control takes keyboard focus from a click" + (grabbers.isEmpty() ? juce::String() : ": " + grabbers));
        check (overlaps.isEmpty(), where + ": no sibling touch areas overlap" + (overlaps.isEmpty() ? juce::String() : ": " + overlaps));
    };

    audit ("main screen");
    // The parts phases 3b, 5b and 5c added are among them.
    const juce::StringArray added { "Input", "Output", "Input: steps, reset and MIDI learn", "Output: steps, reset and MIDI learn",
                                    "Amp filter", "Room filter", "The display. Tap to switch between the scope and the blend.",
                                    "Select A", "Select B", "A/B morph", "A/B morph: exact steps and MIDI learn",
                                    "Room send clean", "Room send amp",
                                    "Room send clean: exact steps and MIDI learn", "Room send amp: exact steps and MIDI learn",
                                    "Mute Clean", "Solo Room" };
    juce::String absent;
    for (const auto& title : added)
    {
        auto* w = r.part (title);
        if (w == nullptr || w->touchArea().getHeight() < 43.99f)
            absent << title << ", ";
    }
    check (absent.isEmpty(), "the faders, their names, the Filter tiles, the display, M and S are on the screen and at least 44 points tall"
                                 + (absent.isEmpty() ? juce::String() : ": " + absent));

    r.tap ({ barX[0], barNameY }); audit ("layer sheet");      r.tapButton ("Done");
    r.rightClick (driveTile);      audit ("tile sheet");       r.tapButton ("Done");
    r.tap (inputName);             audit ("Input sheet");      r.tapButton ("Done");
    r.rightClick (cabTile);        audit ("cabinet sheet");    r.tapButton ("Done");
    r.tap ({ nameX, ampPickY });   audit ("amp list");         r.tapButton ("Done");
    r.tap (gear);                  audit ("settings sheet");   r.tapButton ("Done");
    r.tap (presetName);            audit ("presets sheet");    r.tapButton ("Done");
    r.tap (splitMixName);          audit ("about sheet");      r.tapButton ("Done");
    r.screen.openSheet (Sheet::licenses); r.screen.tick(); audit ("licenses sheet"); r.tapButton ("Done");

    // The screen takes the keyboard when the window gets it, and uses no key, so every key goes on to the DAW.
    check (r.screen.getWantsKeyboardFocus() && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey))
               && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::returnKey))
               && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::tabKey)),
           "the screen itself uses no key: the space bar goes on to the DAW");
    // While a sheet is open, the screen takes the Tab key and sends it into the sheet.
    r.tap (gear);
    check (r.screen.keyPressed (juce::KeyPress (juce::KeyPress::tabKey)) && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)),
           "with a sheet open, the Tab key goes to the sheet, not to the controls under it");
    r.tapButton ("Done");

    // The arrow keys move a fader that has keyboard focus (after the user tabs in).
    {
        auto& fader = r.screen.getFader (false);
        const auto before = r.value (id::input);
        fader.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
        check (r.value (id::input) > before + 0.5f, "the up arrow moves the Input fader: " + juce::String (r.value (id::input), 1));
    }

    // The words on the screen.
    check (decibelText (0.0f) == "0.0 dB" && decibelText (3.3f) == "+3.3 dB" && decibelText (-6.0f) == juce::String::fromUTF8 ("\xe2\x88\x92") + "6.0 dB" && decibelText (-90.0f) == "Silent",
           "level text: 0.0 dB, +3.3 dB, a real minus sign, Silent");
    check (valueText (control (id::roomDistance), 9.0f) == "3.1 m, 9 ms", "Distance shows metres and milliseconds: " + valueText (control (id::roomDistance), 9.0f));
    check (valueText (control (id::ampFilter), 0.0f) == "Off" && valueText (control (id::roomFilter), 100.0f) == "500 Hz" && valueText (control (id::ampFilter), -100.0f) == "1.0 kHz",
           "Filter shows Off, then Hz for a low cut and kHz for a high cut");
    check (valueText (control (id::ampTone), -30.0f) == "Dark 30" && valueText (control (id::ampTone), 0.0f) == "Flat", "Tone shows Dark, Flat or Bright");
    check (valueText (control (id::cleanPan), -20.0f) == "Left 20" && valueText (control (id::cleanWidth), 0.0f) == "Mono", "Pan and Width read in words");
}

//==============================================================================
// The extra output switches, through the real audio path.
void testOldProject()
{
    std::cout << "\nAn older project\n";
    SplitMixProcessor proc;
    auto& state = proc.getState();
    const auto setReal = [&state] (const char* paramId, float v) { auto* p = state.getParameter (paramId); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    const auto real = [&state] (const char* paramId) { auto* p = state.getParameter (paramId); return p->convertFrom0to1 (p->getValue()); };

    // A project saved before phase 3b: "amp_low_cut", and no filters. Made from today's state.
    juce::MemoryBlock saved;
    proc.getStateInformation (saved);
    auto xml = SplitMixProcessor::readProject (saved.getData(), (int) saved.getSize());
    for (auto* e : { xml->getChildByAttribute ("id", id::ampFilter), xml->getChildByAttribute ("id", id::roomFilter) })
        xml->removeChildElement (e, true);
    auto* old = xml->createNewChildElement ("PARAM");
    old->setAttribute ("id", "amp_low_cut");
    old->setAttribute ("value", 180.0);
    xml->getChildByAttribute ("id", id::cleanLevel)->setAttribute ("value", 40.0);
    juce::MemoryBlock oldProject;
    juce::AudioProcessor::copyXmlToBinary (*xml, oldProject);

    // This copy of the plugin has its filters turned. The old project must not keep them.
    setReal (id::ampFilter, 50.0f);
    setReal (id::roomFilter, -30.0f);
    proc.setStateInformation (oldProject.getData(), (int) oldProject.getSize());
    check (about (real (id::cleanLevel), 40.0f, 0.01f), "an older project loads its own settings: Clean at 40%");
    check (about (real (id::ampFilter), 0.0f, 0.01f) && about (real (id::roomFilter), 0.0f, 0.01f),
           "its missing Filters load flat, whatever this plugin had before: " + juce::String (real (id::ampFilter), 1) + ", " + juce::String (real (id::roomFilter), 1));

    juce::MemoryBlock again;
    proc.getStateInformation (again);
    const auto resaved = SplitMixProcessor::readProject (again.getData(), (int) again.getSize());
    check (resaved->getChildByAttribute ("id", "amp_low_cut") == nullptr, "the old Low cut is dropped, so a saved project no longer carries it");
}

void testExtraOutputs()
{
    std::cout << "\nExtra outputs\n";
    SplitMixProcessor proc;
    auto layout = proc.getBusesLayout();
    for (int bus = 1; bus < layout.outputBuses.size(); ++bus)
        layout.outputBuses.getReference (bus) = juce::AudioChannelSet::stereo();
    check (proc.setBusesLayout (layout), "the DAW can turn on the three extra outputs");

    proc.setRateAndBufferSizeDetails (48000.0, 256);
    proc.prepareToPlay (48000.0, 256);

    const auto loudest = [&proc] (int firstChannel)
    {
        juce::AudioBuffer<float> buffer (8, 256);
        juce::MidiBuffer midi;
        juce::Random random (7);
        float peak = 0.0f;
        for (int block = 0; block < 60; ++block)
        {
            buffer.clear();
            for (int i = 0; i < 256; ++i)
            {
                const auto x = 0.2f * (random.nextFloat() * 2.0f - 1.0f);
                buffer.setSample (0, i, x);
                buffer.setSample (1, i, x);
            }
            proc.processBlock (buffer, midi);
            peak = juce::jmax (peak, buffer.getMagnitude (firstChannel, 0, 256), buffer.getMagnitude (firstChannel + 1, 0, 256));
        }
        return peak;
    };

    check (loudest (2) < 1.0e-6f && loudest (4) < 1.0e-6f && loudest (6) < 1.0e-6f, "with the switches off, the extra outputs are silent");
    proc.setExtraOutputOn (splitmix::Layer::clean, true);
    const auto cleanOut = loudest (2);
    check (cleanOut > 0.01f && loudest (4) < 1.0e-6f, "the Clean switch sends the clean layer to outputs 3 and 4 only (peak " + juce::String (cleanOut, 3) + ")");
    check (loudest (0) > 0.01f, "the main mix still plays on outputs 1 and 2");

    // A switch fades its output in, so it does not click.
    {
        juce::AudioBuffer<float> buffer (8, 256);
        juce::MidiBuffer midi;
        proc.setExtraOutputOn (splitmix::Layer::clean, false);
        for (int block = 0; block < 20; ++block)
        {
            for (int ch = 0; ch < 8; ++ch)
                juce::FloatVectorOperations::fill (buffer.getWritePointer (ch), ch < 2 ? 0.25f : 0.0f, 256);
            proc.processBlock (buffer, midi);
        }
        const auto afterOff = buffer.getMagnitude (2, 0, 256);

        proc.setExtraOutputOn (splitmix::Layer::clean, true);
        for (int ch = 0; ch < 8; ++ch)
            juce::FloatVectorOperations::fill (buffer.getWritePointer (ch), ch < 2 ? 0.25f : 0.0f, 256);
        proc.processBlock (buffer, midi);
        const auto first = std::abs (buffer.getSample (2, 0)), last = std::abs (buffer.getSample (2, 255));
        check (afterOff < 1.0e-6f && last > 0.001f && first < 0.2f * last,
               "a switch fades its output in: the first sample is " + juce::String (first, 5) + ", the last of the block " + juce::String (last, 5));
    }

    const auto peaks = proc.takePeaks (true);
    check (peaks[0] > 0.01f && proc.takePeaks (false)[0] > 0.1f, "the meters get the input and the output level");
    proc.releaseResources();
}

//==============================================================================
void savePicture (const juce::Image& image, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;
    if (out.openedOk() && png.writeImageToStream (image, out))
        std::cout << "saved " << file.getFileName() << " (" << image.getWidth() << " x " << image.getHeight() << ")\n";
    else
        std::cout << "COULD NOT SAVE " << file.getFullPathName() << "\n";
}

//==============================================================================
// The slots (phase 4): the user's plugins and files, the Change list, the knobs and the cab file.
void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

template <typename Condition>
bool waitUntil (Condition&& condition, int timeoutMs)
{
    const auto start = juce::Time::getMillisecondCounter();
    while (! condition())
    {
        if (juce::Time::getMillisecondCounter() - start > (juce::uint32) timeoutMs)
            return false;
        pump (20);
    }
    return true;
}

// A scan of the test plugins, once: the Change list then has something to show.
void scanTestPlugins (SplitMixProcessor& proc)
{
    auto& list = proc.getPluginList();
    if (list.hasScanned())
        return;
    list.startScan (false);
    waitUntil ([&list] { return ! list.isScanning(); }, 60000);
}

// The centre of a tab of the Change list (0 built in, 1 your plugins, 2 from a file).
Pt tabAt (int tab) { return { 198.0f + 564.0f * ((float) tab + 0.5f) / 3.0f, 154.0f }; }

const juce::File testSounds (SPLIT_MIX_TEST_SOUNDS);

void testSlots()
{
    std::cout << "\nYour own plugins and files\n";
    Rig r;
    scanTestPlugins (r.proc);
    using Status = splitmix::host::Slots::Status;
    using splitmix::Source;

    // The Change list opens on Built in, and its other tabs work.
    r.tap ({ nameX, ampPickY });
    check (r.screen.getSheets().getKind() == Sheet::chooseAmp, "the amp's name opens the Change list");
    r.tap (tabAt (1));
    r.screen.tick();
    auto* row = r.screen.getSheets().findButton ("Split Mix Test Delay");
    check (row != nullptr, "\"Your plugins\" lists the scanned plugins");
    check (r.screen.getSheets().findButton ("Split Mix Test Crash") == nullptr, "a plugin that crashed in the scan is not offered");
    check (r.screen.getSheets().findButton ("Look for plugins again") != nullptr, "\"Look for plugins again\" is at the foot");

    if (row != nullptr)
    {
        r.set (id::ampCab, 2.0f);
        r.tapButton ("Split Mix Test Delay");
        pump (50);
        r.screen.tick();
        r.screen.tick();
        const auto info = r.proc.getSlotInfo (splitmix::amp);
        check (info.source == Source::plugin && info.status == Status::playing, "a tap on a plugin loads it into the Amp slot");
        check (r.screen.getSheets().isOpen(), "the list stays open, so another plugin can be tried");
        check (juce::roundToInt (r.value (id::ampCab)) == 0 && r.screen.getMessage().contains ("Cab is now off"), "Cab turns off, and the message says so");
        check (r.screen.getSheets().findButton ("Knobs for the DAW") != nullptr, "\"Knobs for the DAW\" shows once a plugin is loaded");
    }

    // The search box: a tap starts typing, the list follows the letters, Escape stops it.
    if (auto* search = r.screen.getSheets().findSearch())
    {
        // It keeps its place above the list: it is not inside the part that scrolls (2026-12-04).
        const auto place = r.screen.getLocalArea (search, search->box().toNearestInt());   // the shape the user sees
        auto* listed = r.screen.getSheets().findButton ("Split Mix Test Delay");
        auto* view = listed != nullptr ? listed->findParentComponentOfClass<juce::Viewport>() : nullptr;
        if (view != nullptr)
            view->setViewPosition (0, 10000);
        const auto listArea = view != nullptr ? r.screen.getLocalArea (view, view->getLocalBounds()) : juce::Rectangle<int>();
        check (search->findParentComponentOfClass<juce::Viewport>() == nullptr
               && r.screen.getLocalArea (search, search->box().toNearestInt()) == place
               && view != nullptr && ! listArea.intersects (place),
               "the search box stays in place above the plugin list when the list scrolls: box " + place.toString() + ", list " + listArea.toString());
        if (view != nullptr)
            view->setViewPosition (0, 0);

        r.tap (r.screen.getLocalPoint (search, search->box().getCentre()));
        check (search->isTyping() && r.host.typingTarget == search, "a tap on the search box starts typing, and the host sends it the keys");
        for (auto c : juce::String ("zzz"))
            search->keyPressed (juce::KeyPress (c, {}, c));
        r.screen.tick();
        check (search->getText() == "zzz" && r.screen.getSheets().findButton ("Split Mix Test Delay") == nullptr, "letters that match nothing empty the list");
        search->keyPressed (juce::KeyPress (juce::KeyPress::backspaceKey));
        search->keyPressed (juce::KeyPress (juce::KeyPress::backspaceKey));
        search->keyPressed (juce::KeyPress (juce::KeyPress::backspaceKey));
        for (auto c : juce::String ("delay"))
            search->keyPressed (juce::KeyPress (c, {}, c));
        r.screen.tick();
        check (r.screen.getSheets().findButton ("Split Mix Test Delay") != nullptr, "\"delay\" finds the plugin");
        search->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        check (! search->isTyping() && r.host.typingTarget == nullptr, "Escape stops the typing, and the keys go back to the DAW");
        // (A tap anywhere else stops it too. That comes through the desktop's mouse, which these
        // tests cannot send; it is checked by hand in Bitwig.)
    }
    else
    {
        check (false, "the plugins tab has a search box");
    }

    // Typing survives the end of the quick check that opening the tab starts (review finding 1):
    // the rows are filled again in place, and the box keeps its text and the keys.
    for (int i = 0; i < 200 && r.proc.getPluginList().isScanning(); ++i)
        pump (25);
    const int scansBefore = r.proc.getPluginList().getScanCount();
    r.tap (tabAt (0));
    r.tap (tabAt (1));
    check (r.proc.getPluginList().getScanCount() > scansBefore, "opening \"Your plugins\" starts a quick check");
    if (auto* search = r.screen.getSheets().findSearch())
    {
        r.tap (r.screen.getLocalPoint (search, search->box().getCentre()));
        for (auto c : juce::String ("del"))
            search->keyPressed (juce::KeyPress (c, {}, c));
        for (int i = 0; i < 200 && r.proc.getPluginList().isScanning(); ++i)
            pump (25);
        check (! r.proc.getPluginList().isScanning(), "the quick check ends");
        r.screen.tick();
        r.screen.tick();
        check (r.screen.getSheets().findSearch() == search, "the search box is the same one after the check");
        check (search->isTyping() && search->getText() == "del" && r.host.typingTarget == search, "and it keeps its text and the keys");
        check (r.screen.getSheets().findButton ("Split Mix Test Delay") != nullptr, "the rows are filled again for \"del\"");
        search->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    }
    else
    {
        check (false, "the plugins tab has a search box during the quick check");
    }

    // Knobs for the DAW.
    r.tapButton ("Knobs for the DAW");
    check (r.screen.getSheets().getKind() == Sheet::knobs, "\"Knobs for the DAW\" opens the knobs sheet");
    check (r.screen.getSheets().findButton ("Link knob 8") != nullptr, "it has eight knobs to link");
    r.tapButton ("Link knob 1");
    check (r.proc.getKnobInfo (splitmix::amp, 0).linking, "Link waits for a control to move in the plugin's window");
    r.tapButton ("Link knob 1");
    check (! r.proc.getKnobInfo (splitmix::amp, 0).linking, "a second tap cancels it");
    r.tapButton ("Done");

    // The panel: the maker, "Open plugin", no arrows.
    r.screen.tick();
    auto* open = r.part ("Open the amp plugin's own window");
    check (open != nullptr && open->isVisible(), "the panel has \"Open plugin\"");
    check (r.part ("Previous built-in amp") != nullptr && ! r.part ("Previous built-in amp")->isVisible(), "the arrows hide for the user's plugin");

    // A reverb plugin in the room: Size says "In plugin" and takes no touch.
    if (const auto d = [&]() -> std::optional<juce::PluginDescription>
        { for (const auto& e : r.proc.getPluginList().getEffects()) if (e.name == "Split Mix Test Delay") return e; return std::nullopt; }())
    {
        r.proc.loadPlugin (splitmix::room, *d);
        r.screen.tick();
        auto* size = dynamic_cast<Tile*> (r.part ("Room size"));
        r.set (id::roomSize, 50.0f);
        r.drag (sizeTile, sizeTile + Pt (0.0f, -60.0f));
        check (size != nullptr && size->isOff() && size->isLocked() && about (r.value (id::roomSize), 50.0f, 0.01f),
               "Size says \"In plugin\" and stays locked for the user's own room plugin");
    }

    // From a file: the host's file chooser hands over a capture.
    r.host.fileToGive = testSounds.getChildFile ("test-amp-crunch.nam");
    r.tap ({ nameX, ampPickY });
    r.tap (tabAt (2));
    r.screen.tick();
    r.tapButton ("Choose an amp capture file");
    check (r.host.askedFor == "Choose an amp capture file", "the file row asks the host for a file");
    waitUntil ([&r] { return ! r.proc.isReadingFile(); }, 20000);
    pump (50);
    r.screen.tick();
    r.screen.tick();
    check (r.proc.getSlotInfo (splitmix::amp).source == Source::file, "the capture plays in the Amp slot");
    check (juce::roundToInt (r.value (id::ampCab)) == 2, "leaving the user's plugin brings Cab back to what it was");
    check (r.screen.getSheets().findButton ("test-amp-crunch.nam") != nullptr, "the file tab shows the file in use");
    r.tapButton ("Done");

    // The cab file, from the cabinet sheet.
    r.host.fileToGive = testSounds.getChildFile ("test-cab-1x12.wav");
    r.screen.openSheet (Sheet::cabinet);
    r.tapButton ("Choose a cab file");
    waitUntil ([&r] { return ! r.proc.isReadingFile(); }, 20000);
    pump (50);
    r.screen.tick();
    r.screen.tick();
    check (juce::roundToInt (r.value (id::ampCab)) == 4, "a cab file becomes Cab \"File\"");
    check (r.screen.getSheets().findButton ("test-cab-1x12.wav") != nullptr, "the cabinet sheet lists the cab file");
    r.tapButton ("Done");

    // Remove: empty, and the switch opens the list.
    r.tap ({ nameX, ampPickY });
    r.tapButton ("Remove the amp");
    r.tapButton ("Done");
    r.screen.tick();
    check (r.proc.getSlotInfo (splitmix::amp).status == Status::empty, "Remove leaves the Amp slot empty");
    check (! r.screen.params().panelOn (ampLayer), "an empty slot acts as switched off");
    r.tap ({ switchX, ampRowY });
    check (r.screen.getSheets().getKind() == Sheet::chooseAmp, "the switch of an empty panel opens the list");
    r.tapButton ("Done");

    // Missing: a plugin this computer does not have.
    juce::PluginDescription gone;
    gone.name = "Gone Reverb";
    gone.manufacturerName = "Nobody";
    gone.pluginFormatName = "VST3";
    gone.fileOrIdentifier = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Gone Reverb.vst3").getFullPathName();
    r.proc.loadPlugin (splitmix::room, gone);
    r.screen.tick();
    check (r.proc.getSlotInfo (splitmix::room).status == Status::missing, "a missing plugin shows as missing");
    check (! r.screen.params().panelOn (roomLayer), "and its layer is silent, the rest plays on");

    // Settings: the knobs for both slots.
    r.tap (gear);
    check (r.screen.getSheets().findButton ("Amp plugin knobs") != nullptr && r.screen.getSheets().findButton ("Room plugin knobs") != nullptr,
           "the settings have the knobs for both plugins");
    r.tapButton ("Done");

    // A touch on a list that still glides after a flick only stops it (phase 3's finding 15).
    r.tap (gear);
    if (auto* sw = r.screen.getSheets().findButton ("Amp on outputs 5 and 6"))
    {
        auto* list = sw->findParentComponentOfClass<juce::Viewport>();
        r.showInSheet (*sw);
        const auto y = list->getViewPositionY();
        list->setViewPosition (0, y + 6);   // the list glides on
        r.tap (r.screen.getLocalPoint (sw, sw->box().getCentre()));
        check (! r.proc.isExtraOutputOn (1), "a tap that stops a gliding list presses nothing");
        juce::Thread::sleep (120);
        r.tap (r.screen.getLocalPoint (sw, sw->box().getCentre()));
        check (r.proc.isExtraOutputOn (1), "once the list rests, the same tap works");
    }
    r.tapButton ("Done");
}

//==============================================================================
// Phase 5 UI: presets sheet (save, inline rename, delete + undo toast), MIDI Learn rows & cancel,
// Settings groups (MIDI control, Plugin folders, About), About & Licenses, THIRD_PARTY.md guard.
void testPhase5Ui()
{
    std::cout << "\nPhase 5 UI: presets, MIDI learn, Settings, About and Licenses\n";
    Rig r;
    r.proc.clearAllMidiLinks();

    // 1. Presets sheet: Save as new, inline Rename (Return), Delete + tap undo toast.
    r.tap (presetName);
    check (r.screen.getSheets().getKind() == Sheet::presets, "Presets sheet opens");
    r.tapButton ("Save as new");
    r.screen.tick();
    check (r.proc.getCurrentPresetName() == "Default 2", "Save as new creates Default 2 (" + r.proc.getCurrentPresetName() + ")");

    r.tapButton ("Rename: Default 2");
    r.screen.tick();
    auto* box = r.screen.getSheets().findSearch();
    check (box != nullptr && box->isTyping(), "inline Rename opens SearchBox already typing");
    if (box != nullptr)
    {
        box->setText ("Warm Pad");
        box->type (juce::KeyPress (juce::KeyPress::returnKey));
        r.screen.tick();
    }
    check (r.proc.getCurrentPresetName() == "Warm Pad", "Return commits inline preset rename (" + r.proc.getCurrentPresetName() + ")");

    r.tapButton ("Delete: Warm Pad");
    r.screen.tick();
    check (r.screen.getMessage().contains ("Tap here to bring it back"), "Delete shows clickable undo toast (" + r.screen.getMessage() + ")");
    // Tap the toast at top center (480, 30) to bring Warm Pad back!
    r.tap (Pt (480.0f, 30.0f));
    r.screen.tick();
    bool broughtBack = false;
    for (const auto& p : r.proc.getPresets())
        if (p.own && p.name == "Warm Pad")
            broughtBack = true;
    check (broughtBack, "tapping Delete undo toast brings the deleted preset back");
    r.tapButton ("Done");

    // 2. MIDI Learn rows in Layer sheet (including Mute & Solo) and Tile sheet; closing sheet cancels Learn.
    r.tap ({ barX[1], barNameY });
    check (r.screen.getSheets().findButton ("Learn: Amp mute") != nullptr
           && r.screen.getSheets().findButton ("Learn: Amp solo") != nullptr,
           "layer sheet has Mute and Solo MIDI Learn rows");
    r.tapButton ("Learn: Amp mute");
    r.screen.tick();
    check (r.proc.getMidiLearningParam() == id::ampMute, "tapping Mute Learn arms MIDI learn");
    r.tapButton ("Done");
    check (r.proc.getMidiLearningParam().isEmpty(), "closing the layer sheet cancels MIDI learn");

    r.rightClick (driveTile);
    r.tapButton ("Learn");
    r.screen.tick();
    check (r.proc.getMidiLearningParam() == id::ampDrive, "tapping Learn in tile sheet arms MIDI learn");
    r.tapButton ("Done");
    check (r.proc.getMidiLearningParam().isEmpty(), "closing the tile sheet cancels MIDI learn");

    // 3. Settings groups: Plugin folders (add & remove), MIDI control (Clear), About button.
    const auto extraFolder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                 .getChildFile ("split-mix-ui-vst3-folder");
    extraFolder.createDirectory();
    r.host.folderToGive = extraFolder;
    r.tap (gear);
    r.screen.tick();
    if (auto* addBtn = r.screen.getSheets().findButton ("Add a folder"))
        r.showInSheet (*addBtn);
    r.tapButton ("Add a folder");
    r.screen.tick();
    check (r.proc.getPluginList().getUserFolders().contains (extraFolder.getFullPathName()),
           "Add a folder in Settings adds a custom VST3 folder");
    if (auto* remBtn = r.screen.getSheets().findButton ("Remove folder: " + extraFolder.getFullPathName()))
        r.showInSheet (*remBtn);
    r.tapButton ("Remove folder: " + extraFolder.getFullPathName());
    r.screen.tick();
    check (! r.proc.getPluginList().getUserFolders().contains (extraFolder.getFullPathName()),
           "Remove in Settings removes the custom VST3 folder");
    extraFolder.deleteRecursively();

    check (! r.host.settings.getLocalControl(), "Local control defaults to off in Settings");
    if (auto* lcBtn = r.screen.getSheets().findButton ("Allow local CLI and AI control"))
        r.showInSheet (*lcBtn);
    r.tapButton ("Allow local CLI and AI control");
    r.screen.tick();
    check (r.host.settings.getLocalControl(), "tapping Local control in Settings enables it");
    r.tapButton ("Allow local CLI and AI control");
    r.screen.tick();
    check (! r.host.settings.getLocalControl(), "tapping Local control again disables it");

    if (auto* aboutBtn = r.screen.getSheets().findButton ("About Split Mix"))
        r.showInSheet (*aboutBtn);
    r.tapButton ("About Split Mix");
    r.screen.tick();
    check (r.screen.getSheets().getKind() == Sheet::about, "About Split Mix in Settings opens About");

    // 4. About & Licenses buttons (recorded on TestHost, never launching a real browser).
    r.tapButton ("Support Split Mix");
    check (r.host.openedUrl == links::support, "Support Split Mix opens support link (" + r.host.openedUrl + ")");
    r.tapButton ("Check for updates");
    check (r.host.openedUrl == links::updates && r.screen.getMessage().contains ("never goes online"),
           "Check for updates opens releases link and shows note");
    r.tapButton ("Licenses and credits");
    r.screen.tick();
    check (r.screen.getSheets().getKind() == Sheet::licenses, "Licenses and credits opens Licenses sheet");
    r.tapButton ("Back to About");
    r.screen.tick();
    check (r.screen.getSheets().getKind() == Sheet::about, "Back to About returns to About sheet");
    r.tapButton ("Done");

    // 5. THIRD_PARTY.md completeness guard: every shipped part under "## In the plugin now" is in codeLicenses().
    const juce::File thirdParty (SPLIT_MIX_THIRD_PARTY);
    check (thirdParty.existsAsFile(), "THIRD_PARTY.md exists at " + thirdParty.getFullPathName());
    juce::StringArray lines;
    thirdParty.readLines (lines);
    bool inShipped = false;
    int shippedCount = 0;
    juce::String missingParts;
    const auto& lic = codeLicenses();
    for (const auto& line : lines)
    {
        if (line.startsWith ("## In the plugin now")) { inShipped = true; continue; }
        if (inShipped && line.startsWith ("## "))     break;
        if (! inShipped || ! line.startsWith ("| "))  continue;
        if (line.startsWith ("| Part |") || line.startsWith ("|---")) continue;
        const auto partName = line.fromFirstOccurrenceOf ("| ", false, false).upToFirstOccurrenceOf (" |", false, false).trim();
        if (partName.isEmpty())
            continue;
        ++shippedCount;
        bool found = false;
        for (const auto& e : lic)
            if (partName == e.name) { found = true; break; }
        if (! found)
            missingParts << partName << ", ";
    }
    check (shippedCount >= 20 && missingParts.isEmpty(),
           "Licenses sheet lists all " + juce::String (shippedCount) + " shipped parts from THIRD_PARTY.md"
           + (missingParts.isEmpty() ? juce::String() : " (missing: " + missingParts + ")"));
}

//==============================================================================
// Phase 5b UI: A/B Morph panel buttons, crossfader gestures, sheet, live morphed controls,
// and "with <other>" panel notes.
// The quick save: Option or Cmd with a click on the preset name (Alt or Ctrl on Windows and
// Linux) saves at once, with no sheet. It does what Save in the Presets sheet does.
void testQuickSave()
{
    std::cout << "\nThe quick save: a held key and a click on the preset name\n";
    Rig r;
    r.proc.loadPreset ("builtin:Default");
    r.screen.tick();

    // A plain click still opens the list.
    r.tap (presetName);
    check (r.screen.getSheets().getKind() == Sheet::presets, "a plain click on the preset name still opens Presets");
    r.tapButton ("Done");

    // On a built-in preset it keeps a new copy, as Save in the sheet does.
    const auto countBuiltIn = r.proc.getPresets().size();
    r.tapWith (presetName, juce::ModifierKeys::altModifier);
    const auto copy = r.proc.getCurrentPresetName();
    check (! r.screen.getSheets().isOpen(), "Option with a click on the preset name opens no sheet");
    check (r.proc.getPresets().size() == countBuiltIn + 1 && copy.startsWith ("Default "),
           "on a built-in preset it saves a new copy (" + copy + ")");
    check (r.screen.getMessage().startsWith ("Saved as \"" + copy + "\""), "the message names the copy (" + r.screen.getMessage() + ")");

    // On your own preset it saves over the same file and clears the Edited mark.
    r.drag ({ barX[0], trackY (0.7f) }, { barX[0], trackY (0.3f) });
    r.wait (120);
    r.screen.tick();
    check (r.proc.isCurrentPresetEdited(), "a moved bar marks the copy as edited");
    const auto level = r.value (id::cleanLevel);
    const auto countOwn = r.proc.getPresets().size();
    r.tapWith (presetName, juce::ModifierKeys::commandModifier);
    check (! r.screen.getSheets().isOpen() && r.proc.getCurrentPresetName() == copy && r.proc.getPresets().size() == countOwn,
           "Cmd with a click saves over your own preset and makes no new one");
    check (! r.proc.isCurrentPresetEdited() && r.screen.getMessage() == "Saved \"" + copy + "\".",
           "the Edited mark clears and the message says Saved (" + r.screen.getMessage() + ")");

    // The file holds the sound that was saved: step away and come back.
    r.proc.loadPreset ("builtin:Default");
    r.proc.loadPreset ("user:" + copy);
    r.screen.tick();
    check (about (r.value (id::cleanLevel), level, 0.2f), "the saved file holds the moved bar (" + juce::String (r.value (id::cleanLevel)) + ")");

    // In Help mode the click explains the preset and saves nothing.
    r.screen.setHelp (true);
    const auto countHelp = r.proc.getPresets().size();
    r.tapWith (presetName, juce::ModifierKeys::altModifier);
    check (r.proc.getPresets().size() == countHelp && r.screen.getMessage() == helpText ("preset"),
           "in Help mode the same click only explains the preset");
    r.screen.setHelp (false);
}

void testPhase5bUi()
{
    std::cout << "\nPhase 5b UI: A/B morph\n";
    Rig r;

    // 1. Setup different A and B settings.
    r.set (id::cleanLevel, 20.0f);
    r.set (id::ampModel, 0.0f);   // Tweed combo
    r.tap (sideB);
    check (r.proc.getHeardSide() == 1 && about (r.value (id::abMorph), 100.0f, 0.5f),
           "tapping B switches editSide to B and snaps A/B morph to 100%");

    r.set (id::cleanLevel, 80.0f);
    r.set (id::ampModel, 3.0f);   // British stack
    r.tap (sideA);
    check (r.proc.getHeardSide() == 0 && about (r.value (id::abMorph), 0.0f, 0.5f),
           "tapping A switches editSide back to A and snaps A/B morph to 0%");

    // 2. Drag crossfader to ~50%: ab_morph moves, Clean bar displays live 50% while APVTS stays at 20%!
    r.drag ({ 215.0f, 130.0f }, { 309.0f, 130.0f });
    r.screen.tick();
    check (about (r.value (id::abMorph), 50.0f, 4.0f),
           "dragging MorphFader to middle sets ab_morph near 50% (" + juce::String (r.value (id::abMorph), 1) + "%)");
    check (about (r.value (id::cleanLevel), 20.0f, 0.5f),
           "dragging MorphFader leaves APVTS clean_level on Side A untouched (" + juce::String (r.value (id::cleanLevel), 1) + "%)");
    check (about (r.screen.getBars().shownLevel (0), 0.50f, 0.04f),
           "at 50% morph Clean bar displays live morphed midpoint (" + juce::String (r.screen.getBars().shownLevel (0) * 100.0f, 1) + "%)");
    check (r.proc.getOtherSlotName (splitmix::amp) == splitmix::params::ampModelChoices()[3],
           "getOtherSlotName returns Side B amp name (" + r.proc.getOtherSlotName (splitmix::amp) + ")");

    // 3. Tapping active side A while mid-morph snaps back to A (0%) without flipping to B.
    r.tap (sideA);
    check (r.proc.getHeardSide() == 0 && about (r.value (id::abMorph), 0.0f, 0.5f),
           "tapping active A while mid-morph snaps morph to 0% and stays on A");

    // 4. Dragging all the way to B end syncs editSide to B on release.
    r.drag ({ 220.0f, 130.0f }, { 412.0f, 130.0f });
    r.screen.tick();
    check (about (r.value (id::abMorph), 100.0f, 0.5f) && r.proc.getHeardSide() == 1,
           "releasing MorphFader at right end syncs editSide to B");

    // 5. Option-click resets MorphFader to A (0%) and syncs editSide to A.
    r.target = r.screen.getComponentAt (morphTrack);
    r.downAt = morphTrack;
    r.target->mouseDown (r.event (morphTrack, false, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier)));
    r.target = nullptr;
    r.screen.tick();
    check (about (r.value (id::abMorph), 0.0f, 0.5f) && r.proc.getHeardSide() == 0,
           "Option-click on MorphFader resets to A");

    // 6. Wheel and keyboard keys step ab_morph.
    r.wheel (morphTrack, 1.0f);
    r.screen.tick();
    check (r.value (id::abMorph) > 10.0f, "mouse wheel moves MorphFader (" + juce::String (r.value (id::abMorph), 1) + "%)");
    r.screen.getMorphFader().keyPressed (juce::KeyPress (juce::KeyPress::homeKey));
    r.screen.tick();
    check (about (r.value (id::abMorph), 0.0f, 0.5f), "Home key returns MorphFader to A");
    r.screen.getMorphFader().keyPressed (juce::KeyPress (juce::KeyPress::endKey));
    r.screen.tick();
    check (about (r.value (id::abMorph), 100.0f, 0.5f) && r.proc.getHeardSide() == 1, "End key moves MorphFader to B");

    // 7. Right-click on MorphFader and tap on morph readout open its tile sheet (exact steps + MIDI learn).
    r.rightClick (morphTrack);
    check (r.screen.getSheets().getKind() == Sheet::tile, "right-clicking MorphFader opens its sheet");
    r.tapButton ("Done");
    r.tap (morphReadout);
    check (r.screen.getSheets().getKind() == Sheet::tile, "tapping morph value readout opens its sheet");
    r.tapButton ("Reset");
    r.screen.tick();
    check (about (r.value (id::abMorph), 0.0f, 0.5f) && r.proc.getHeardSide() == 0, "Reset in morph sheet returns to A");
    r.tapButton ("Done");

    // 8. Review regression (Finding 8): Shift mid-drag release never jumps, and double-click anywhere resets to A.
    r.tap (sideA);
    r.down ({ 220.0f, 130.0f });
    r.mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
    for (int i = 1; i <= 10; ++i)
        r.move ({ 220.0f + 8.0f * (float) i, 130.0f });
    const auto beforeRel = r.value (id::abMorph);
    r.mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    r.move ({ 302.0f, 130.0f });
    const auto afterRel = r.value (id::abMorph);
    r.up ({ 302.0f, 130.0f });
    check (beforeRel > 5.0f && std::abs (afterRel - beforeRel) < 3.0f,
           "releasing Shift mid-drag on MorphFader never jumps (" + juce::String (beforeRel, 1) + " -> " + juce::String (afterRel, 1) + ")");

    r.set (id::abMorph, 40.0f);
    r.quickTap ({ 350.0f, 130.0f });
    r.quickTap ({ 350.0f, 130.0f });
    r.screen.tick();
    check (about (r.value (id::abMorph), 0.0f, 0.5f) && r.proc.getHeardSide() == 0,
           "mouse double-click away from MorphFader handle resets to A");
}

void saveShots (const juce::File& folder)
{
    folder.createDirectory();
    std::cout << "\nPictures in " << folder.getFullPathName() << "\n";

    for (const bool dark : { false, true })
    {
        const juce::String theme (dark ? "dark" : "light");
        const auto setTheme = [dark] (Rig& r, Style style = Style::screen)
        {
            r.host.settings.setTheme (dark ? LocalSettings::Theme::dark : LocalSettings::Theme::light);
            r.host.settings.setStyle (style);
            r.screen.tick();
        };

        {
            // The main screen in the default style, while a made-up sound plays.
            Rig r;
            setTheme (r);
            r.playSound();
            savePicture (r.picture (0.75f), folder.getChildFile ("main-" + theme + "-075.png"));
            savePicture (r.picture (1.0f),  folder.getChildFile ("main-" + theme + "-100.png"));
            savePicture (r.picture (2.0f),  folder.getChildFile ("main-" + theme + "-200.png"));
            r.tap (display);
            r.playSound (8);
            savePicture (r.picture (1.0f),  folder.getChildFile ("display-blend-" + theme + ".png"));
        }
        {
            // Phase 5b: mid-morph (42%) between Tweed combo + Small room (A) and British stack + Large hall (B).
            Rig r;
            setTheme (r);
            r.set (id::cleanLevel, 70.0f);
            r.set (id::ampLevel, 60.0f);
            r.set (id::roomLevel, 35.0f);
            r.set (id::ampModel, 0.0f);
            r.set (id::roomModel, 0.0f);
            r.tap (sideB);
            r.set (id::cleanLevel, 25.0f);
            r.set (id::ampLevel, 88.0f);
            r.set (id::roomLevel, 60.0f);
            r.set (id::ampDrive, 12.0f);
            r.set (id::ampModel, 3.0f);
            r.set (id::roomModel, 1.0f);
            r.tap (sideA);
            r.set (id::abMorph, 42.0f);
            r.playSound();
            savePicture (r.picture (1.0f), folder.getChildFile ("morph-42-" + theme + ".png"));
        }
        {
            // The same in the second style, Soft.
            Rig r;
            setTheme (r, Style::soft);
            r.playSound();
            savePicture (r.picture (1.0f),  folder.getChildFile ("main-" + theme + "-100-soft.png"));
        }
        {
            // With no sound: the bars are pale, the logo's waves rest, the display is still.
            Rig r;
            setTheme (r);
            savePicture (r.picture (1.0f), folder.getChildFile ("silent-" + theme + ".png"));
        }
        {
            // The looks of a silent bar: muted, silenced by Solo, and switched off. A mono input.
            Rig r;
            setTheme (r);
            r.host.inChannels = 1;
            r.set (id::cleanMute, 1.0f);
            r.set (id::ampOn, 0.0f);
            r.set (id::roomFlip, 1.0f);
            r.set (id::roomPan, -30.0f);
            r.set (id::roomSendClean, 75.0f);
            r.set (id::roomFilter, 60.0f);
            r.playSound (40);
            r.host.outPeaks = { 1.3f, 0.9f };
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("states-muted-off-clip-mono-" + theme + ".png"));
        }
        {
            Rig r;
            setTheme (r);
            r.set (id::ampSolo, 1.0f);
            r.set (id::roomOn, 0.0f);
            r.set (id::ampFlip, 1.0f);
            r.set (id::ampStereo, 1.0f);
            r.set (id::ampDrive, 18.0f);
            r.set (id::ampFilter, -40.0f);
            r.set (id::ampTone, 60.0f);
            r.set (id::ampCab, 3.0f);
            r.set (id::input, 12.0f);
            r.set (id::output, -12.0f);
            r.set (id::levelMatch, 0.0f);
            r.playSound (40);
            savePicture (r.picture (1.0f), folder.getChildFile ("states-solo-room-off-" + theme + ".png"));
        }
        {
            Rig r;
            setTheme (r);
            r.set (id::bypass, 1.0f);
            r.playSound (40);
            savePicture (r.picture (1.0f), folder.getChildFile ("bypass-" + theme + ".png"));
        }
        {
            // Phase 5c: active Room send throws (Clean 65%, Amp 85%).
            Rig r;
            setTheme (r);
            r.set (id::roomSendClean, 65.0f);
            r.set (id::roomSendAmp, 85.0f);
            r.playSound (40);
            savePicture (r.picture (1.0f), folder.getChildFile ("room-throw-" + theme + ".png"));
        }
        {
            Rig r;
            setTheme (r);
            r.tap (help);
            r.tap (driveTile);
            savePicture (r.picture (1.0f), folder.getChildFile ("help-" + theme + ".png"));
        }
        {
            Rig r;
            setTheme (r);
            r.down ({ barX[1], trackY (0.8f) });
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("touch-bar-bubble-" + theme + ".png"));
            r.up ({ barX[1], trackY (0.8f) });
        }
        {
            Rig r;
            setTheme (r);
            r.tap ({ barX[1], barNameY });
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-layer-" + theme + ".png"));
            r.tapButton ("Done");
            r.rightClick (driveTile);
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-tile-" + theme + ".png"));
            r.tapButton ("Done");
            r.rightClick (cabTile);
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-cabinet-" + theme + ".png"));
            r.tapButton ("Done");
            r.tap ({ nameX, ampPickY });
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-amp-" + theme + ".png"));
            r.tapButton ("Done");
            r.tap ({ nameX, roomPickY });
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-room-" + theme + ".png"));
            r.tapButton ("Done");
            r.tap (gear);
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-settings-" + theme + ".png"));
        }
        {
            // The standalone app: the settings start with the sound and MIDI devices. No device is
            // opened here, so the rows say None. At 44.1 kHz the delay note shows the amp's delay.
            Rig r;
            setTheme (r);
            juce::AudioDeviceManager devices;
            r.host.devices = &devices;
            r.host.latency = 0.6;
            r.tap (gear);
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-settings-standalone-" + theme + ".png"));
            r.tapButton ("Done");
            r.host.devices = nullptr;
        }

        // Phase 4: the user's plugins and files.
        {
            Rig r;
            setTheme (r);
            scanTestPlugins (r.proc);
            const auto effects = r.proc.getPluginList().getEffects();
            if (! effects.empty())
            {
                const auto testDelay = effects.front();

                // Your plugin in the Amp slot, a room recording in the Room slot, with sound.
                r.proc.loadPlugin (splitmix::amp, testDelay);
                r.proc.loadFile (splitmix::room, testSounds.getChildFile ("test-room-hall.wav"));
                waitUntil ([&r] { return ! r.proc.isReadingFile(); }, 20000);
                pump (50);
                r.screen.tick();
                r.playSound();
                savePicture (r.picture (1.0f), folder.getChildFile ("slots-plugin-file-" + theme + ".png"));

                // The Change list: your plugins, with the one in use checked.
                r.tap ({ nameX, ampPickY });
                r.screen.tick();
                savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-plugins-" + theme + ".png"));
                if (auto* list = r.screen.getSheets().findButton ("Split Mix Test Delay"))
                    if (auto* view = list->findParentComponentOfClass<juce::Viewport>())
                        view->setViewPosition (0, 10000);
                savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-plugins-end-" + theme + ".png"));

                // While Look for plugins again checks them all (the hanging one takes 2 seconds).
                r.tapButton ("Look for plugins again");
                pump (300);
                r.screen.tick();
                savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-scanning-" + theme + ".png"));
                waitUntil ([&r] { return ! r.proc.getPluginList().isScanning(); }, 30000);
                r.screen.tick();
                r.tapButton ("Done");

                // The room's file tab.
                r.tap ({ nameX, roomPickY });
                r.screen.tick();
                savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-file-" + theme + ".png"));
                r.tapButton ("Done");

                // The knobs, with Gain linked and knob 2 waiting for a control.
                r.proc.startLinking (splitmix::amp, 0);
                if (auto* plugin = r.proc.getHostedSlot (splitmix::amp).getInstance())
                    for (auto* p : plugin->getParameters())
                        if (p->getName (20) == "Gain")
                        {
                            p->beginChangeGesture();
                            p->setValueNotifyingHost (0.62f);
                            p->endChangeGesture();
                        }
                waitUntil ([&r] { return r.proc.getKnobInfo (splitmix::amp, 0).linked; }, 3000);
                r.proc.startLinking (splitmix::amp, 1);
                r.screen.openSheet (Sheet::knobs, juce::String (ampLayer));
                r.screen.tick();
                savePicture (r.picture (1.0f), folder.getChildFile ("sheet-knobs-" + theme + ".png"));
                r.proc.cancelLinking (splitmix::amp);
                r.tapButton ("Done");

                // The cabinet sheet with a cab file.
                r.host.fileToGive = testSounds.getChildFile ("test-cab-1x12.wav");
                r.screen.openSheet (Sheet::cabinet);
                r.tapButton ("Choose a cab file");
                waitUntil ([&r] { return ! r.proc.isReadingFile(); }, 20000);
                pump (50);
                r.screen.tick();
                r.screen.tick();
                savePicture (r.picture (1.0f), folder.getChildFile ("sheet-cabinet-file-" + theme + ".png"));
                r.tapButton ("Done");

                // Settings: the knobs group at the end.
                r.tap (gear);
                if (auto* b = r.screen.getSheets().findButton ("Room plugin knobs"))
                    r.showInSheet (*b);
                savePicture (r.picture (1.0f), folder.getChildFile ("sheet-settings-knobs-" + theme + ".png"));
                r.tapButton ("Done");
            }
        }
        {
            // The other states: an empty Amp slot and a missing room plugin; then a capture file
            // in the Amp slot, and a plugin that did not load in the Room slot.
            Rig r;
            setTheme (r);
            r.proc.removeFromSlot (splitmix::amp);
            juce::PluginDescription gone;
            gone.name = "Gone Reverb";
            gone.manufacturerName = "Nobody";
            gone.pluginFormatName = "VST3";
            gone.fileOrIdentifier = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Gone Reverb.vst3").getFullPathName();
            r.proc.loadPlugin (splitmix::room, gone);
            r.screen.tick();
            r.playSound (40);
            savePicture (r.picture (1.0f), folder.getChildFile ("slots-empty-missing-" + theme + ".png"));

            r.proc.loadFile (splitmix::amp, testSounds.getChildFile ("test-amp-crunch.nam"));
            waitUntil ([&r] { return ! r.proc.isReadingFile(); }, 20000);
            pump (50);
            const auto effects = r.proc.getPluginList().getEffects();
            if (! effects.empty())
            {
                // A plugin that stopped the DAW the last time it loaded from a project.
                r.proc.loadPlugin (splitmix::room, effects.front());
                r.proc.getPluginList().getListFile().getSiblingFile ("Split Mix loading.txt").replaceWithText (effects.front().createIdentifierString());
                r.proc.getHostedSlot (splitmix::room).load (effects.front(), {}, {}, true);
            }
            while (r.proc.takeSlotMessage().isNotEmpty()) {}
            r.screen.tick();
            r.playSound (40);
            savePicture (r.picture (1.0f), folder.getChildFile ("slots-file-failed-" + theme + ".png"));
        }

        // Phase 5: Presets, inline rename, MIDI Learn rows, Settings (MIDI + folders + About), About, Licenses.
        {
            Rig r;
            setTheme (r);
            r.proc.clearAllMidiLinks();
            r.proc.loadPreset ("builtin:Default");
            r.set (id::cleanLevel, 72.0f);
            r.proc.savePresetAsNew();
            r.set (id::ampDrive, 4.0f);
            pump (60);
            r.screen.tick();
            r.playSound (40);

            // Presets sheet with user preset + Edited mark.
            r.screen.openSheet (Sheet::presets);
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-presets-" + theme + ".png"));

            // Inline rename open.
            r.tapButton ("Rename: Default 2");
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-presets-rename-" + theme + ".png"));
            r.tapButton ("Cancel rename");
            r.screen.tick();
            r.tapButton ("Done");

            // Layer sheet with Mute/Solo and active Learn.
            r.screen.openSheet (Sheet::layer, juce::String (ampLayer));
            r.screen.tick();
            r.tapButton ("Learn: Amp mute");
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-layer-midi-" + theme + ".png"));
            r.tapButton ("Done");

            // Tile sheet with Learn armed.
            r.screen.openSheet (Sheet::tile, id::ampDrive);
            r.screen.tick();
            r.tapButton ("Learn");
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-tile-learn-" + theme + ".png"));
            r.tapButton ("Done");

            // Settings scrolled to MIDI control, Plugin folders, About.
            r.screen.openSheet (Sheet::settings);
            r.screen.tick();
            if (auto* aboutBtn = r.screen.getSheets().findButton ("About Split Mix"))
                r.showInSheet (*aboutBtn);
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-settings-phase5-" + theme + ".png"));
            r.tapButton ("Done");

            // About & Licenses sheets.
            r.screen.openSheet (Sheet::about);
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-about-" + theme + ".png"));
            r.screen.openSheet (Sheet::licenses);
            r.screen.tick();
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-licenses-" + theme + ".png"));
            r.tapButton ("Done");
        }
    }
}

//==============================================================================
// How long the screen takes to draw, with the saved shadow pictures and without them, in each style.
void measureCost()
{
    for (const auto style : { Style::screen, Style::soft })
    {
        std::cout << "\nThe cost of drawing, " << (style == Style::screen ? "Screen" : "Soft") << " style (one full redraw of the screen, software drawing)\n";
        for (const float scale : { 1.0f, 2.0f, 4.0f })
        {
            Rig r;
            r.host.settings.setStyle (style);
            r.playSound (40);
            const auto time = [&r, scale] (int runs)
            {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < runs; ++i)
                    r.picture (scale);
                return (juce::Time::getMillisecondCounterHiRes() - start) / (double) runs;
            };

            const auto first = time (1);
            const auto reused = time (10);
            const auto images = r.screen.shadows().getNumImages();
            const auto megabytes = (double) r.screen.shadows().getBytes() / (1024.0 * 1024.0);
            r.screen.shadows().reuse = false;
            const auto everyTime = time (3);
            r.screen.shadows().reuse = true;

            // The small areas that move while sound plays or a finger drags: one meter, one bar, the display.
            const auto timeArea = [&r, scale] (juce::Rectangle<int> area)
            {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < 20; ++i)
                    r.screen.createComponentSnapshot (area, true, scale);
                return (juce::Time::getMillisecondCounterHiRes() - start) / 20.0;
            };
            const auto meter = timeArea (r.screen.getFader (false).getBounds());   // the In bar, with its meter
            const auto bar = timeArea (r.screen.getBars().bars[1]->getBounds());
            const auto band = timeArea (r.screen.getDisplay().getBounds());

            const auto size = juce::String (juce::roundToInt ((float) Screen::width * scale)) + " x " + juce::String (juce::roundToInt ((float) Screen::height * scale));
            std::cout << "  " << size << " pixels: one meter " << juce::String (meter, 2) << " ms, one bar " << juce::String (bar, 2)
                      << " ms, the display " << juce::String (band, 2) << " ms\n";
            std::cout << "  " << size << " pixels: first draw " << juce::String (first, 1) << " ms (makes " << images << " shadow pictures, "
                      << juce::String (megabytes, 1) << " MB), later draws " << juce::String (reused, 1)
                      << " ms each, without saved pictures " << juce::String (everyTime, 1) << " ms each\n";
        }
    }
}
} // namespace

//==============================================================================
int main (int argc, char* argv[])
{
    std::cout << std::unitbuf;   // each line shows at once, so a crash shows where it was
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::StringArray args (argv + 1, argc - 1);

    // The plugin list of these tests: a file of their own, and the test plugins (tests/plugins).
    const auto uiTestDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("split-mix-ui-tests");
    {
        splitmix::host::PluginList::Options o;
        o.listFile = uiTestDir.getChildFile ("plugins.xml");
        uiTestDir.deleteRecursively();
        o.helper = juce::File (SPLIT_MIX_TEST_SCANNER);
        o.vst3Folders.add (juce::File (SPLIT_MIX_TEST_DELAY_FOLDER));
        o.vst3Folders.add (juce::File (SPLIT_MIX_TEST_BAD_FOLDER));
        o.includeAU = false;
        o.timeoutMs = 2000;
        splitmix::host::PluginList::useOptionsForTests (o);
        splitmix::Presets::useOptionsForTests ({ uiTestDir.getChildFile ("presets"), true });
        splitmix::MidiMap::useFileForTests (uiTestDir.getChildFile ("midi.xml"));
    }

    testBars();
    testLiveBars();
    testTiles();
    testFilter();
    testFaders();
    testMeters();
    testDisplay();
    testPanelsAndHeader();
    testSheetsAndSettings();
    testHelp();
    testFirstStart();
    testRules();
    testOldProject();
    testExtraOutputs();
    testSlots();
    testPhase5Ui();
    testPhase5bUi();
    testQuickSave();

    // Phase 5c: Room send throw faders (direct drag, Shift fine drag, reset, sheet, dimming, A/B morph).
    {
        std::cout << "\nPhase 5c Room send throws\n";
        Rig r;
        check (about (r.value (id::roomSendClean), 0.0f, 0.1f) && about (r.value (id::roomSendAmp), 100.0f, 0.1f),
               "Room send starts at Clean 0%, Amp 100%");

        // Drag Clean throw bar to ~75%.
        r.drag ({ 165.0f, 476.0f }, { 265.0f, 476.0f });
        check (r.value (id::roomSendClean) > 65.0f && r.value (id::roomSendClean) < 88.0f,
               "dragging Clean throw bar moves room_send_clean (" + juce::String (r.value (id::roomSendClean), 1) + "%)");

        // Shift mid-drag on Clean throw never jumps.
        r.down ({ 228.0f, 476.0f });
        r.move ({ 240.0f, 476.0f });
        const float preShift = r.value (id::roomSendClean);
        r.mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
        r.move ({ 248.0f, 476.0f });
        const float postShift = r.value (id::roomSendClean);
        r.mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        r.move ({ 256.0f, 476.0f });
        const float afterRelease = r.value (id::roomSendClean);
        r.up ({ 256.0f, 476.0f });
        check (postShift >= preShift && (postShift - preShift) < 3.0f && afterRelease >= postShift && (afterRelease - postShift) < 10.0f,
               "Shift press and release mid-drag on Clean throw never jumps ("
               + juce::String (preShift, 1) + " -> " + juce::String (postShift, 1) + " -> " + juce::String (afterRelease, 1) + "%)");

        // Double-tap resets Clean throw to 0% and Amp throw to 100%.
        r.set (id::roomSendClean, 60.0f);
        r.quickTap (cleanSendTrack);
        r.quickTap (cleanSendTrack);
        check (about (r.value (id::roomSendClean), 0.0f, 0.5f), "double-tap resets Clean throw to 0%");

        r.set (id::roomSendAmp, 40.0f);
        r.quickTap (ampSendTrack);
        r.quickTap (ampSendTrack);
        check (about (r.value (id::roomSendAmp), 100.0f, 0.5f), "double-tap resets Amp throw to 100%");

        // Tapping value pill opens tile sheet with Reset and MIDI learn.
        r.tap (cleanSendPill);
        check (r.screen.getSheets().getKind() == Sheet::tile, "tapping Clean send value pill opens its control sheet");
        r.tapButton ("Done");
        r.tap (ampSendPill);
        check (r.screen.getSheets().getKind() == Sheet::tile, "tapping Amp send value pill opens its control sheet");
        r.tapButton ("Done");

        // Amp off dims only Amp throw; Clean throw stays active.
        r.set (id::ampOn, 0.0f);
        check (r.screen.getAmpSendFader().isQuiet() && ! r.screen.getCleanSendFader().isQuiet(),
               "Amp off dims Amp throw and keeps Clean throw active");
        r.tap (cleanSendTrack);
        check (r.value (id::roomSendClean) > 35.0f, "Clean throw still drags when Amp is off");

        // Room off dims both throws, yet keeps both throws, their pills, and Room tiles editable (dimmed, not locked).
        r.set (id::roomOn, 0.0f);
        check (r.screen.getAmpSendFader().isQuiet() && r.screen.getCleanSendFader().isQuiet(),
               "Room off dims both Clean and Amp throws");
        r.set (id::roomSendClean, 10.0f);
        r.tap (cleanSendTrack);
        check (r.value (id::roomSendClean) > 35.0f, "dimmed Clean throw stays editable when Room is off");
        r.set (id::roomSendAmp, 10.0f);
        r.tap (ampSendTrack);
        check (r.value (id::roomSendAmp) > 35.0f, "dimmed Amp throw stays editable when Room is off");
        r.tap (cleanSendPill);
        check (r.screen.getSheets().getKind() == Sheet::tile, "dimmed Clean send value pill still opens its sheet when Room is off");
        r.tapButton ("Done");
        r.set (id::roomSize, 50.0f);
        r.drag (sizeTile, { sizeTile.x, sizeTile.y - 55.0f });
        check (r.value (id::roomSize) > 65.0f, "dimmed Room Size tile stays editable when Room is off");
        r.set (id::ampOn, 1.0f);
        r.set (id::roomOn, 1.0f);

        // Mid-morph glides both throws live without rewriting APVTS.
        r.set (id::roomSendClean, 20.0f);
        r.set (id::roomSendAmp, 100.0f);
        r.tap (sideB);
        r.set (id::roomSendClean, 80.0f);
        r.set (id::roomSendAmp, 40.0f);
        r.tap (sideA);
        r.set (id::abMorph, 50.0f);
        check (about (r.screen.getCleanSendFader().shownReal(), 50.0f, 1.0f)
               && about (r.screen.getAmpSendFader().shownReal(), 70.0f, 1.0f)
               && about (r.value (id::roomSendClean), 20.0f, 0.2f),
               "mid-morph at 50% glides Clean (50%) and Amp (70%) throw display without touching APVTS");
    }

    // Review polish regressions (2026-12-04): Shift mid-drag zero jump, blind A/B flip,
    // Option-click reset, double-click Fader reset, reversed/Shift wheel, and light-theme clip contrast.
    {
        std::cout << "\nReview UI fixes\n";
        Rig r;
        const Pt cleanBar { barX[0], 400.0f };

        // 1. Pressing Shift mid-drag on a Tile must not jump the value backwards.
        r.set (id::ampDrive, 0.0f);
        r.down (driveTile);
        for (int i = 1; i <= 10; ++i)
            r.move (driveTile + Pt (0.0f, -6.0f * (float) i));
        const auto beforeShift = r.value (id::ampDrive);
        r.mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
        r.move (driveTile + Pt (0.0f, -64.0f));
        const auto afterShift = r.value (id::ampDrive);
        r.up (driveTile + Pt (0.0f, -64.0f));
        check (beforeShift > 5.0f && afterShift >= beforeShift && (afterShift - beforeShift) < 1.0f,
               "pressing Shift mid-drag on Drive never jumps backwards (" + juce::String (beforeShift, 2) + " -> " + juce::String (afterShift, 2) + ")");

        // 2. Pressing Shift mid-drag on Input Fader must not jump.
        r.set (id::input, 0.0f);
        r.down (inputTrack);
        for (int i = 1; i <= 10; ++i)
            r.move (inputTrack + Pt (0.0f, -6.0f * (float) i));
        const auto fBefore = r.value (id::input);
        r.mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
        r.move (inputTrack + Pt (0.0f, -64.0f));
        const auto fAfter = r.value (id::input);
        r.up (inputTrack + Pt (0.0f, -64.0f));
        check (fBefore > 2.0f && fAfter >= fBefore && (fAfter - fBefore) < 1.0f,
               "pressing Shift mid-drag on Input fader never jumps (" + juce::String (fBefore, 2) + " -> " + juce::String (fAfter, 2) + ")");

        // 3. Option-click quick reset on Tile, Fader, and MixBar + double-click reset on Fader.
        r.set (id::ampDrive, 12.0f);
        r.target = r.screen.getComponentAt (driveTile);
        r.downAt = driveTile;
        r.target->mouseDown (r.event (driveTile, false, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier)));
        r.target = nullptr;
        check (about (r.value (id::ampDrive), 0.0f, 0.01f), "Option-click resets a Tile to default");

        r.set (id::input, 9.0f);
        r.target = r.screen.getComponentAt (inputTrack);
        r.downAt = inputTrack;
        r.target->mouseDown (r.event (inputTrack, false, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier)));
        r.target = nullptr;
        check (about (r.value (id::input), 0.0f, 0.01f), "Option-click resets Input fader to default");

        r.set (id::input, 7.5f);
        r.quickTap (inputTrack);
        r.quickTap (inputTrack);
        check (about (r.value (id::input), 0.0f, 0.01f), "double-tap resets Input fader to default");

        r.set (id::cleanLevel, 25.0f);
        r.target = r.screen.getComponentAt (cleanBar);
        r.downAt = cleanBar;
        r.target->mouseDown (r.event (cleanBar, false, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier)));
        r.target = nullptr;
        check (about (r.value (id::cleanLevel), 70.0f, 0.5f), "Option-click resets Clean mix bar to default (70%)");

        // 4. Blind A/B flip: clicking A while A is heard switches to B, and clicking B while B is heard switches to A.
        check (r.proc.getHeardSide() == 0, "A/B starts on side A");
        r.tap (sideA);
        check (r.proc.getHeardSide() == 1, "clicking active A half flips to B");
        r.tap (sideB);
        check (r.proc.getHeardSide() == 0, "clicking active B half flips back to A");

        // 5. Light-theme clip readout uses high-contrast windowRed (#FF7A7F) on charcoal (#2B2E36).
        const auto& lightPal = palette (Style::screen, false);
        check (lightPal.windowRed == juce::Colour (0xffff7a7fu), "light Screen value window clip warning uses bright coral #FF7A7F");
    }

    if (const auto at = args.indexOf ("--shots"); at >= 0 && at + 1 < args.size())
        saveShots (juce::File::getCurrentWorkingDirectory().getChildFile (args[at + 1]));
    if (args.contains ("--cost"))
        measureCost();

    splitmix::Presets::clearTestOptions();
    splitmix::MidiMap::clearTestFile();
    uiTestDir.deleteRecursively();

    std::cout << "\n" << (checks - failures) << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
