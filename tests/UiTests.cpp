// Tests for Split Mix's screen. Run by ctest on every build.
//
// The screen is built with no window, and the tests send it touches the way a finger or a
// mouse would, at places on the 960 by 628 layout. Each check prints PASS or FAIL.
//
// With "--shots <folder>", the program also saves pictures of the screen: every sheet,
// both themes, and the sizes 75%, 100% and 200%. With "--cost", it times the drawing.

#include "PluginProcessor.h"
#include "Parameters.h"
#include "ui/Help.h"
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
// Stands in for the plugin window: fake meters, and settings in a file of its own.
struct TestHost final : Host
{
    explicit TestHost (SplitMixProcessor& p)
        : proc (p), file (juce::File::createTempFile (".settings")), settings (file) {}
    ~TestHost() override { file.deleteFile(); }

    std::array<float, 2> takePeaks (bool output) override { return output ? outPeaks : inPeaks; }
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

    SplitMixProcessor& proc;
    juce::File file;
    LocalSettings settings;
    std::array<float, 2> inPeaks { 0.126f, 0.126f }, outPeaks { 0.126f, 0.126f };   // -18 dB, as in the mockup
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

    std::array<int, 3> levels() { return { juce::roundToInt (value (id::cleanLevel)), juce::roundToInt (value (id::ampLevel)), juce::roundToInt (value (id::roomLevel)) }; }
    bool levelsAre (int c, int a, int r) { const auto l = levels(); return l[0] == c && l[1] == a && l[2] == r; }
    juce::String levelsText() { const auto l = levels(); return juce::String (l[0]) + ", " + juce::String (l[1]) + ", " + juce::String (l[2]); }

    // A touch. Places are on the 960 by 628 layout.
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
            tap (screen.getLocalPoint (b, b->box().getCentre()));
        else
            check (false, "the sheet has a button named " + name);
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

// Places on the layout (design/mockup/built/1-plugin.html).
constexpr float barX[] { 555.0f, 655.0f, 755.0f };   // the middle of each bar
constexpr float trackTop = 195.0f, trackHeight = 320.0f;
float trackY (float level) { return trackTop + (1.0f - level) * trackHeight; }
const Pt inputTile { 76.0f, 155.0f }, outputTile { 884.0f, 155.0f };
const Pt driveTile { 270.0f, 232.5f }, cabTile { 426.0f, 232.5f }, sizeTile { 205.0f, 540.5f };

//==============================================================================
void testBars()
{
    std::cout << "\nMix bars\n";
    {
        Rig r;
        check (r.levelsAre (70, 60, 35), "the bars start at 70, 60 and 35: " + r.levelsText());

        // Only the track takes a touch. The name, the number, the icon and the gaps do nothing.
        r.tap ({ barX[1], 157.0f });    // the icon above the Amp track
        r.tap ({ barX[1], 176.0f });    // just under the icon, more than 12 points above the track
        r.tap ({ 606.0f, 300.0f });     // the gap between Clean and Amp
        r.tap ({ 504.0f, 300.0f });     // left of the Clean bar
        r.tap ({ barX[1], 569.0f });    // 2 points above Mute
        r.tap ({ 655.0f, 593.0f });     // the gap between Mute and Solo
        r.tap ({ barX[2], 527.0f });    // between the Room bar and its name
        check (r.levelsAre (70, 60, 35), "taps on the icon, the gaps and around the buttons change no level: " + r.levelsText());

        r.tap ({ barX[1], 538.0f });    // the name "Amp"
        check (r.levelsAre (70, 60, 35) && r.screen.getSheets().getKind() == Sheet::layer, "a tap on a bar's name opens its sheet and changes no level");
        r.tapButton ("Done");
        r.tap ({ barX[1], 557.0f });    // the number under the name
        check (r.levelsAre (70, 60, 35), "a tap on a bar's number changes no level");
        r.tapButton ("Done");
        check (! r.screen.getSheets().isOpen(), "Done closes the sheet");
    }
    {
        Rig r;
        r.tap ({ barX[0], trackY (0.25f) });
        check (about (r.value (id::cleanLevel), 25.0f), "a touch on a track sets that bar: Clean " + juce::String (r.value (id::cleanLevel), 1));
        r.tap ({ barX[2], 186.0f });   // 9 points above the Room track: still its touch zone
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
        r.wheel ({ barX[0], 157.0f }, 0.1f);
        const auto before = r.value (id::cleanLevel);
        r.wheel ({ barX[0], 150.0f }, 0.1f);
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
        // Mute and Solo.
        Rig r;
        r.tap ({ 529.0f, 593.0f });
        check (r.value (id::cleanMute) > 0.5f, "Mute under Clean mutes Clean");
        r.tap ({ 681.0f, 593.0f });
        check (r.value (id::ampSolo) > 0.5f, "Solo under Amp solos Amp");
        r.tap ({ 781.0f, 593.0f });
        check (r.value (id::roomSolo) > 0.5f && r.value (id::ampSolo) > 0.5f, "more than one layer can be soloed");
        r.tap ({ 529.0f, 593.0f });
        r.tap ({ 729.0f, 593.0f });
        check (r.value (id::cleanMute) < 0.5f && r.value (id::roomMute) > 0.5f, "a second tap takes Mute off again");
        check (r.levelsAre (70, 60, 35), "Mute and Solo change no level");
    }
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

    r.wheel (inputTile, 0.1f);
    check (r.value (id::input) > 0.5f, "the scroll wheel moves Input: " + juce::String (r.value (id::input), 1));

    // Cab moves one step per tap: 2x12, 4x12, Off, 1x12.
    juce::String steps;
    for (int i = 0; i < 4; ++i)
    {
        r.tap (cabTile);
        steps << juce::roundToInt (r.value (id::ampCab));
    }
    check (steps == "3012", "Cab moves one step per tap, and never lands on the cab file: " + steps);

    // Press and hold opens the tile's sheet.
    r.down (sizeTile);
    r.wait (Tile::holdMs + 150);
    check (r.screen.getSheets().getKind() == Sheet::tile, "press and hold on Size opens its sheet");
    r.up (sizeTile);
    check (about (r.value (id::roomSize), 50.0f, 0.01f), "press and hold changes no value");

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

    r.rightClick (outputTile);
    check (r.screen.getSheets().getKind() == Sheet::tile, "a right click on Output opens its sheet");
    r.tapButton ("A little less");
    check (about (r.value (id::output), -0.5f, 0.01f), "minus takes Output down by 0.5 dB: " + juce::String (r.value (id::output), 1));
    r.tap ({ 60.0f, 400.0f });   // the dark veil beside the sheet
    check (! r.screen.getSheets().isOpen(), "a tap beside a sheet closes it");

    // A tile of a panel that is off takes no touch.
    r.set (id::roomOn, 0.0f);
    r.drag (sizeTile, sizeTile + Pt (0.0f, -60.0f));
    check (about (r.value (id::roomSize), 50.0f, 0.01f), "with the Room off, its tiles do nothing");
}

//==============================================================================
void testPanelsAndHeader()
{
    std::cout << "\nPanels and header\n";
    Rig r;

    r.tap ({ 438.0f, 93.0f });
    check (r.value (id::ampOn) < 0.5f, "the Amp switch turns the amp off");
    check (r.screen.getMessage().contains ("room now hears the clean sound"), "and a message says what the room hears now");
    r.tap ({ 438.0f, 93.0f });
    r.tap ({ 438.0f, 401.0f });
    check (r.value (id::ampOn) > 0.5f && r.value (id::roomOn) < 0.5f, "the Room switch turns the room off");
    r.tap ({ 438.0f, 401.0f });

    r.tap ({ 378.0f, 93.0f });
    r.tap ({ 378.0f, 401.0f });
    check (r.value (id::ampFlip) > 0.5f && r.value (id::roomFlip) > 0.5f, "the two Flip buttons flip the amp and the room");

    r.tap ({ 443.0f, 137.0f });
    check (juce::roundToInt (r.value (id::ampModel)) == 1, "the right arrow steps to the next built-in amp");
    r.tap ({ 175.0f, 137.0f });
    r.tap ({ 175.0f, 137.0f });
    check (juce::roundToInt (r.value (id::ampModel)) == 5, "the left arrow steps back, and round to the last one");
    r.tap ({ 443.0f, 445.0f });
    check (juce::roundToInt (r.value (id::roomModel)) == 1, "the right arrow in the Room panel steps to the next room");

    r.tap ({ 309.0f, 137.0f });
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

    r.tap ({ 309.0f, 445.0f });
    check (r.screen.getSheets().getKind() == Sheet::chooseRoom, "a tap on the room's name opens the list");
    r.set (id::roomOn, 0.0f);
    r.tapButton ("Large hall");
    check (juce::roundToInt (r.value (id::roomModel)) == 4 && r.value (id::roomOn) > 0.5f, "a room chosen from the list plays, even if the Room was off");
    r.tapButton ("Done");

    r.tap ({ 309.0f, 348.0f });
    check (juce::roundToInt (r.value (id::roomHears)) == 1, "the button between the panels adds the clean sound to the room");
    r.tap ({ 309.0f, 348.0f });
    check (juce::roundToInt (r.value (id::roomHears)) == 0, "a second tap takes it out again");
    r.set (id::ampOn, 0.0f);
    r.tap ({ 309.0f, 348.0f });
    check (juce::roundToInt (r.value (id::roomHears)) == 0 && r.screen.getMessage().contains ("amp is off"), "with the amp off, it only says why");
    r.set (id::ampOn, 1.0f);

    r.tap ({ 720.0f, 95.0f });
    check (r.value (id::levelMatch) < 0.5f, "a tap on Level match turns it off");
    r.tap ({ 780.0f, 95.0f });
    check (r.value (id::levelMatch) > 0.5f, "a tap on its switch turns it on again");

    r.tap ({ 914.0f, 34.0f });
    check (r.value (id::bypass) > 0.5f && r.screen.getMessage().startsWith ("Bypassed"), "the Bypass button bypasses, and a message says so");
    r.tap ({ 914.0f, 34.0f });
    check (r.value (id::bypass) < 0.5f, "a second tap turns Split Mix on again");

    // The logo switches between light and dark.
    check (! r.screen.pal().dark, "the screen starts light");
    r.tap ({ 46.0f, 34.0f });
    check (r.screen.pal().dark && r.host.settings.getTheme() == LocalSettings::Theme::dark, "a tap on the Noise Meld logo switches to dark, and the setting is kept");
    r.tap ({ 46.0f, 34.0f });
    check (! r.screen.pal().dark, "a second tap switches back to light");

    // Drawn, but not working until presets, undo and A and B are built.
    const auto before = r.proc.getState().copyState().toXmlString();
    for (const Pt p : { Pt (150.0f, 34.0f), Pt (274.0f, 34.0f), Pt (400.0f, 34.0f), Pt (530.0f, 34.0f), Pt (604.0f, 34.0f), Pt (654.0f, 34.0f), Pt (709.0f, 34.0f), Pt (755.0f, 34.0f) })
        r.tap (p);
    check (before == r.proc.getState().copyState().toXmlString() && ! r.screen.getSheets().isOpen(), "the name, the preset bar, Undo, Redo, A and B do nothing yet");

    // Meters.
    r.host.inPeaks = { 1.2f, 0.5f };
    r.screen.tick();
    check (r.screen.getMeter (false).isClipped() && ! r.screen.getMeter (true).isClipped(), "a level over full scale lights the In clip light, and only that one");
    r.host.inPeaks = { 0.1f, 0.1f };
    r.screen.tick();
    check (r.screen.getMeter (false).isClipped(), "the clip light stays on after the level falls");
    r.tap ({ 76.0f, 450.0f });
    check (! r.screen.getMeter (false).isClipped(), "a tap anywhere on the meter clears it");
}

//==============================================================================
void testSheetsAndSettings()
{
    std::cout << "\nSheets and settings\n";
    Rig r;

    r.tap ({ barX[1], 538.0f });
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

    r.tap ({ 862.0f, 34.0f });
    check (r.screen.getSheets().getKind() == Sheet::settings, "the gear opens the settings");

    const auto pick = [&r] (int segment, float fromLeft)
    {
        if (auto* s = r.screen.getSheets().findSegmented (segment))
            r.tap (r.screen.getLocalPoint (s, Pt (s->box().getX() + s->box().getWidth() * fromLeft, s->box().getCentreY())));
    };

    pick (0, 0.9f);
    check (about (r.host.scale, 2.0f, 0.001f), "Window size: the last choice asks for 200%");
    pick (0, 0.1f);
    check (about (r.host.scale, 0.75f, 0.001f), "Window size: the first choice asks for 75%");

    pick (1, 0.5f);
    check (r.screen.pal().dark, "Theme: Dark makes the screen dark");
    pick (1, 0.9f);
    check (r.host.settings.getTheme() == LocalSettings::Theme::system, "Theme: Follow the computer is kept as the setting");
    pick (1, 0.1f);
    check (! r.screen.pal().dark, "Theme: Light makes the screen light");

    pick (2, 0.75f);
    check (juce::roundToInt (r.value (id::roomHears)) == 1, "The room hears: the second choice adds the clean sound");

    check (! r.proc.isExtraOutputOn (0) && ! r.proc.isExtraOutputOn (1) && ! r.proc.isExtraOutputOn (2), "the extra outputs start off");
    r.tapButton ("Amp on outputs 5 and 6");
    check (! r.proc.isExtraOutputOn (0) && r.proc.isExtraOutputOn (1) && ! r.proc.isExtraOutputOn (2), "the Amp switch turns on the Amp output only");
    r.tapButton ("Done");

    // Only the sizes that fit on the screen are offered.
    r.host.scales = { 0.75f, 1.0f };
    r.host.scale = 1.0f;
    r.tap ({ 862.0f, 34.0f });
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
            return moved;
        };

        Rig f;
        f.tap ({ 862.0f, 34.0f });
        auto* size = f.screen.getSheets().findSegmented (0);
        auto* theme = f.screen.getSheets().findSegmented (1);
        const auto moved = scrollWithFinger (f, f.screen.getLocalPoint (size, Pt (size->box().getRight() - 40.0f, size->box().getCentreY())), 60);
        check (moved > 30 && about (f.host.scale, 1.0f, 0.001f), "a finger that lands on Window size and scrolls the settings by " + juce::String (moved) + " points leaves the size alone");
        scrollWithFinger (f, f.screen.getLocalPoint (theme, theme->box().getCentre()), 40);
        check (! f.screen.pal().dark, "a finger that lands on Dark and scrolls leaves the theme alone");
        if (auto* sw = f.screen.getSheets().findButton ("Amp on outputs 5 and 6"))
        {
            scrollWithFinger (f, f.screen.getLocalPoint (sw, sw->box().getCentre()), -40);
            check (! f.proc.isExtraOutputOn (1), "a finger that lands on an extra output switch and scrolls leaves the switch alone");
            f.tapButton ("Amp on outputs 5 and 6");
            check (f.proc.isExtraOutputOn (1), "a plain tap on that switch still works after the scroll");
        }
        f.tapButton ("Done");

        f.tap ({ 309.0f, 137.0f });   // the amp list: six rows, five show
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
void testHelp()
{
    std::cout << "\nHelp mode\n";
    Rig r;
    const auto before = r.proc.getState().copyState().toXmlString();

    r.tap ({ 810.0f, 34.0f });
    check (r.screen.isHelpOn() && r.screen.getMessage() == helpIntro(), "a tap on ? turns Help on and says how it works");

    struct Spot { Pt at; const char* key; };
    const Spot spots[] {
        { { 46.0f, 34.0f }, "nm" }, { { 150.0f, 34.0f }, "wm" }, { { 400.0f, 34.0f }, "preset" }, { { 604.0f, 34.0f }, "undo" },
        { { 654.0f, 34.0f }, "redo" }, { { 732.0f, 34.0f }, "ab" }, { { 862.0f, 34.0f }, "gear" }, { { 914.0f, 34.0f }, "byp" },
        { inputTile, "input" }, { { 76.0f, 400.0f }, "inm" }, { outputTile, "output" }, { { 884.0f, 400.0f }, "outm" },
        { { 438.0f, 93.0f }, "pwr_amp" }, { { 438.0f, 401.0f }, "pwr_room" }, { { 378.0f, 93.0f }, "flip_amp" }, { { 378.0f, 401.0f }, "flip_room" },
        { { 309.0f, 137.0f }, "name_amp" }, { { 309.0f, 445.0f }, "name_room" }, { { 175.0f, 137.0f }, "step" }, { { 443.0f, 445.0f }, "step" },
        { { 192.0f, 232.5f }, "lowcut" }, { driveTile, "drive" }, { { 348.0f, 232.5f }, "atone" }, { cabTile, "cab" },
        { sizeTile, "size" }, { { 309.0f, 540.5f }, "dist" }, { { 413.0f, 540.5f }, "rtone" }, { { 309.0f, 348.0f }, "feed" },
        { { 720.0f, 95.0f }, "match" }, { { barX[0], 300.0f }, "bar_clean" }, { { barX[1], 150.0f }, "bar_amp" }, { { barX[2], 300.0f }, "bar_room" },
        { { 529.0f, 593.0f }, "mute" }, { { 681.0f, 593.0f }, "solo" }, { { barX[2], 548.0f }, "lab" } };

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
    r.wheel ({ barX[1], 300.0f }, 0.2f);
    check (before == r.proc.getState().copyState().toXmlString() && ! r.screen.getSheets().isOpen(), "in Help mode nothing changes, and no sheet opens");

    r.tap ({ 300.0f, 620.0f });
    check (r.screen.getMessage() == helpIntro(), "a tap on nothing shows how Help works again");

    r.tap ({ 810.0f, 34.0f });
    check (! r.screen.isHelpOn() && r.screen.getMessage().isEmpty(), "a second tap on ? leaves Help");
    r.tap ({ 529.0f, 593.0f });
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
        juce::String tooSmall, grabbers;
        int count = 0;
        const std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
        {
            for (auto* child : c.getChildren())
            {
                if (auto* w = dynamic_cast<Widget*> (child))
                {
                    if (! w->isVisible())
                        continue;
                    ++count;
                    if (w->touchArea().getHeight() < 43.99f)
                        tooSmall << (w->getTitle().isNotEmpty() ? w->getTitle() : w->helpKey) << " (" << juce::String (w->touchArea().getHeight(), 1) << "), ";
                    if (w->getMouseClickGrabsKeyboardFocus())
                        grabbers << w->getTitle() << ", ";
                }
                walk (*child);
            }
        };
        walk (r.screen);
        check (tooSmall.isEmpty(), where + ": all " + juce::String (count) + " controls are at least 44 points tall" + (tooSmall.isEmpty() ? juce::String() : ". Too small: " + tooSmall));
        check (grabbers.isEmpty(), where + ": no control takes keyboard focus from a click" + (grabbers.isEmpty() ? juce::String() : ": " + grabbers));
    };

    audit ("main screen");
    r.tap ({ barX[0], 538.0f });   audit ("layer sheet");      r.tapButton ("Done");
    r.rightClick (driveTile);      audit ("tile sheet");       r.tapButton ("Done");
    r.rightClick (cabTile);        audit ("cabinet sheet");    r.tapButton ("Done");
    r.tap ({ 309.0f, 137.0f });    audit ("amp list");         r.tapButton ("Done");
    r.tap ({ 862.0f, 34.0f });     audit ("settings sheet");   r.tapButton ("Done");

    // The screen takes the keyboard when the window gets it, and uses no key, so every key goes on to the DAW.
    check (r.screen.getWantsKeyboardFocus() && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey))
               && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::returnKey))
               && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::tabKey)),
           "the screen itself uses no key: the space bar goes on to the DAW");
    // While a sheet is open, the screen takes the Tab key and sends it into the sheet.
    r.tap ({ 862.0f, 34.0f });
    check (r.screen.keyPressed (juce::KeyPress (juce::KeyPress::tabKey)) && ! r.screen.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)),
           "with a sheet open, the Tab key goes to the sheet, not to the controls under it");
    r.tapButton ("Done");

    // The words on the screen.
    check (decibelText (0.0f) == "0.0 dB" && decibelText (3.3f) == "+3.3 dB" && decibelText (-6.0f) == juce::String::fromUTF8 ("\xe2\x88\x92") + "6.0 dB" && decibelText (-90.0f) == "Silent",
           "level text: 0.0 dB, +3.3 dB, a real minus sign, Silent");
    check (valueText (control (id::roomDistance), 9.0f) == "3.1 m, 9 ms", "Distance shows metres and milliseconds: " + valueText (control (id::roomDistance), 9.0f));
    check (valueText (control (id::ampLowCut), 20.0f) == "Off" && valueText (control (id::ampLowCut), 123.0f) == "125 Hz", "Low cut shows Off, then Hz");
    check (valueText (control (id::ampTone), -30.0f) == "Dark 30" && valueText (control (id::ampTone), 0.0f) == "Flat", "Tone shows Dark, Flat or Bright");
    check (valueText (control (id::cleanPan), -20.0f) == "Left 20" && valueText (control (id::cleanWidth), 0.0f) == "Mono", "Pan and Width read in words");
}

//==============================================================================
// The extra output switches, through the real audio path.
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

void saveShots (const juce::File& folder)
{
    folder.createDirectory();
    std::cout << "\nPictures in " << folder.getFullPathName() << "\n";

    for (const bool dark : { false, true })
    {
        const juce::String theme (dark ? "dark" : "light");
        const auto setTheme = [dark] (Rig& r)
        {
            r.host.settings.setTheme (dark ? LocalSettings::Theme::dark : LocalSettings::Theme::light);
            r.screen.tick();
        };

        {
            Rig r;
            setTheme (r);
            savePicture (r.picture (0.75f), folder.getChildFile ("main-" + theme + "-075.png"));
            savePicture (r.picture (1.0f),  folder.getChildFile ("main-" + theme + "-100.png"));
            savePicture (r.picture (2.0f),  folder.getChildFile ("main-" + theme + "-200.png"));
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
            r.set (id::roomHears, 1.0f);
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
            r.set (id::ampLowCut, 180.0f);
            r.set (id::ampTone, 60.0f);
            r.set (id::ampCab, 3.0f);
            r.set (id::input, 12.0f);
            r.set (id::output, -12.0f);
            r.set (id::levelMatch, 0.0f);
            savePicture (r.picture (1.0f), folder.getChildFile ("states-solo-room-off-" + theme + ".png"));
        }
        {
            Rig r;
            setTheme (r);
            r.set (id::bypass, 1.0f);
            savePicture (r.picture (1.0f), folder.getChildFile ("bypass-" + theme + ".png"));
        }
        {
            Rig r;
            setTheme (r);
            r.tap ({ 810.0f, 34.0f });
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
            r.tap ({ barX[1], 538.0f });
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-layer-" + theme + ".png"));
            r.tapButton ("Done");
            r.rightClick (driveTile);
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-tile-" + theme + ".png"));
            r.tapButton ("Done");
            r.rightClick (cabTile);
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-cabinet-" + theme + ".png"));
            r.tapButton ("Done");
            r.tap ({ 309.0f, 137.0f });
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-amp-" + theme + ".png"));
            r.tapButton ("Done");
            r.tap ({ 309.0f, 445.0f });
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-choose-room-" + theme + ".png"));
            r.tapButton ("Done");
            r.tap ({ 862.0f, 34.0f });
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
            r.tap ({ 862.0f, 34.0f });
            savePicture (r.picture (1.0f), folder.getChildFile ("sheet-settings-standalone-" + theme + ".png"));
            r.tapButton ("Done");
            r.host.devices = nullptr;
        }
    }
}

//==============================================================================
// How long the screen takes to draw, with the saved shadow pictures and without them.
void measureCost()
{
    std::cout << "\nThe cost of the shadows (one full redraw of the screen, software drawing)\n";
    for (const float scale : { 1.0f, 2.0f, 4.0f })
    {
        Rig r;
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

        // The small areas that move while sound plays or a finger drags: one meter, one bar.
        const auto timeArea = [&r, scale] (juce::Rectangle<int> area)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; ++i)
                r.screen.createComponentSnapshot (area, true, scale);
            return (juce::Time::getMillisecondCounterHiRes() - start) / 20.0;
        };
        const auto meter = timeArea (r.screen.getMeter (false).getBounds());
        const auto bar = timeArea (r.screen.getBars().bars[1]->getBounds());

        std::cout << "  " << juce::roundToInt (960.0f * scale) << " x " << juce::roundToInt (628.0f * scale) << " pixels: one meter "
                  << juce::String (meter, 2) << " ms, one bar " << juce::String (bar, 2) << " ms\n";
        std::cout << "  " << juce::roundToInt (960.0f * scale) << " x " << juce::roundToInt (628.0f * scale) << " pixels: first draw "
                  << juce::String (first, 1) << " ms (makes " << images << " shadow pictures, " << juce::String (megabytes, 1) << " MB), later draws " << juce::String (reused, 1)
                  << " ms each, without saved pictures " << juce::String (everyTime, 1) << " ms each\n";
    }
}
} // namespace

//==============================================================================
int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::StringArray args (argv + 1, argc - 1);

    testBars();
    testTiles();
    testPanelsAndHeader();
    testSheetsAndSettings();
    testHelp();
    testRules();
    testExtraOutputs();

    if (const auto at = args.indexOf ("--shots"); at >= 0 && at + 1 < args.size())
        saveShots (juce::File::getCurrentWorkingDirectory().getChildFile (args[at + 1]));
    if (args.contains ("--cost"))
        measureCost();

    std::cout << "\n" << (checks - failures) << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
