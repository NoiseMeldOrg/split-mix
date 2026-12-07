#include "Help.h"

namespace splitmix::ui
{
namespace
{
struct Entry { const char* key; const char* text; };

// The same texts as `H` in design/mockup/kit.js. To change one, change the mockup first.
const Entry entries[] {
    { "nm",        "The Noise Meld logo. Tap it to switch between light and dark." },
    { "wm",        "Split Mix. Tap for the version, the licenses, updates and the support link." },
    { "preset",    "The preset. The arrows step to the next one. Tap the name for the list, and to save. To save at once, hold Option or Alt and click the name." },
    { "undo",      "Undo takes back your last change." },
    { "redo",      "Redo brings that change back." },
    { "ab",        "A and B hold two full settings, including different plugins. Tap A or B to jump between them and compare. B starts as a copy of A." },
    { "abm",       "A/B morph slides smoothly from A to B. Controls glide; different amps or rooms crossfade at equal power, and only run together while the fader is between the ends. Right click or hold for exact steps and MIDI learn." },
    { "help",      "Help. While it is on, tap or point at anything to read what it does. Tap it again to leave." },
    { "gear",      "Settings: window size, theme, style, extra outputs, MIDI and About." },
    { "byp",       "Bypass. Off lets the sound pass through unchanged. It stays in time, and it does not click." },
    { "input",     "Input trims the level of the whole plugin, before the sound splits three ways. Drag the handle up or down: it moves with your finger and never jumps. The glow is the level coming in, after Input: green is fine, yellow is loud, red is too hot. The line holds the loudest moment, and the number under the name shows it. The light stays red after a clip: tap the bar to clear it." },
    { "output",    "Output is the last volume, after Level match. Drag the handle up or down: it moves with your finger and never jumps. The glow is the level going out: green is fine, yellow is loud, red is too hot. The line holds the loudest moment, and the number under the name shows it. The light stays red after a clip: tap the bar to clear it." },
    { "lab_io",    "Tap for exact steps, a reset and MIDI learn." },
    { "band",      "The display. Scope shows the wave of each layer and, in white, the sound going out. Blend shows the last 8 seconds, split into the three layers. Tap to switch." },
    { "pwr_amp",   "Turns the amp off or on. With the amp off, the Amp throw dims and only the Clean throw feeds the room." },
    { "pwr_room",  "Turns the room off or on." },
    { "flip_amp",  "Flip turns the amp sound upside down. Try it when the blend with Clean sounds thin or hollow." },
    { "flip_room", "Flip turns the room sound upside down. Try it when the blend sounds thin or hollow." },
    { "name_amp",  "The amp. Tap to choose a built-in amp, your own plugin or a capture file, and mono or stereo." },
    { "name_room", "The room. Tap to choose a built-in room, your own reverb plugin or a room file." },
    { "step",      "Steps to the next built-in sound." },
    { "open",      "Opens the plugin's own window." },
    { "afilt",     "Filter. Turn it up to cut the lows before the amp, so the amp stays tight. Turn it down to cut the highs after the amp, to tame its fizz. The middle is off." },
    { "drive",     "Drive sets how hard the sound hits the amp. More gives more crunch. The clean sound does not change." },
    { "atone",     "Tone makes the amp layer darker or brighter." },
    { "cab",       "Cab is the speaker cabinet after the amp. Tap to step. Press and hold to load your own cab file." },
    { "size",      "Size sets how long the room rings." },
    { "dist",      "Distance moves the microphone away from the amp." },
    { "rtone",     "Tone makes the room layer darker or brighter." },
    { "stretch",   "Stretch plays the room recording slower or faster, from 50% to 200%. Slower makes it bigger and darker; faster makes it smaller and brighter." },
    { "rfilt",     "Filter. Turn it up to cut the lows of the room, or down to cut its highs. The middle is off." },
    { "send_clean", "How much of the clean sound feeds the room, before the Clean bar (pre-fader). Drag or tap to throw into the room. Double-click resets to 0%. Tap the value or right click for exact steps and MIDI learn." },
    { "send_amp",   "How much of the amp sound feeds the room, before the Amp bar (pre-fader). Drag or tap to throw into the room. Double-click resets to 100%. Tap the value or right click for exact steps and MIDI learn." },
    { "match",     "Level match keeps the mix as loud as the input while you move the bars, the amp and the room. The number shows what it adds. Switch it off, and Output takes over that gain, so the level does not jump. Switch it on, and Output gives it back." },
    { "bar_clean", "How much clean synth is in the mix. The handle is the level you set. The glow is how loud this layer is in the mix right now: it is brighter under the handle, and a line holds the loudest moment. Touch to set. Slide sideways across the bars to set all three." },
    { "bar_amp",   "How much amp is in the mix. The handle is the level you set. The glow is how loud this layer is in the mix right now: it is brighter under the handle, and a line holds the loudest moment. Touch to set. Slide sideways across the bars to set all three." },
    { "bar_room",  "How much room is in the mix. The handle is the level you set. The glow is how loud this layer is in the mix right now: it is brighter under the handle, and a line holds the loudest moment. Touch to set. Slide sideways across the bars to set all three." },
    { "mute",      "M is Mute. It takes this layer out of the mix. The layer keeps running, so the room still hears a muted amp." },
    { "solo",      "S is Solo. It plays only this layer, at its real level in the mix. You can solo more than one." },
    { "lab",       "Tap for exact steps, pan, width, reset and MIDI learn for this layer." },
};
} // namespace

juce::String helpText (const juce::String& key)
{
    for (const auto& e : entries)
        if (key == e.key)
            return e.text;
    return {};
}

juce::String helpIntro()
{
    return "Help is on. Tap or point at anything to read what it does. Tap ? again to leave.";
}

// The same text as HINT0 in design/mockup/kit.js.
juce::String firstStartHint()
{
    return "New here? Tap ? and point at anything to read what it does.";
}
} // namespace splitmix::ui
