#include "Help.h"

namespace splitmix::ui
{
namespace
{
struct Entry { const char* key; const char* text; };

const Entry entries[] {
    { "nm",        "The Noise Meld logo. Tap it to switch between light and dark." },
    { "wm",        "Split Mix. Tap for the version, the licenses, updates and the support link." },
    { "preset",    "The preset. The arrows step to the next one. Tap the name for the list, and to save." },
    { "undo",      "Undo takes back your last change." },
    { "redo",      "Redo brings that change back." },
    { "ab",        "A and B hold two settings. Tap to jump between them and compare. B starts as a copy of A." },
    { "help",      "Help. While it is on, tap or point at anything to read what it does. Tap it again to leave." },
    { "gear",      "Settings: window size, theme, extra outputs, MIDI and About." },
    { "byp",       "Bypass. Off lets the sound pass through unchanged. It stays in time, and it does not click." },
    { "input",     "Input trims the level of the whole plugin, before the sound splits three ways. Level match never changes it." },
    { "output",    "Output is the last volume, after Level match." },
    { "inm",       "The level coming in, after Input. It shows one bar for a mono sound and two for stereo. The light turns red when the level is too hot. Tap the meter to clear it." },
    { "outm",      "The level going out. The light turns red when the level is too hot. Tap the meter to clear it." },
    { "pwr_amp",   "Turns the amp off or on. With the amp off, the room hears the clean sound." },
    { "pwr_room",  "Turns the room off or on." },
    { "flip_amp",  "Flip turns the amp sound upside down. Try it when the blend with Clean sounds thin or hollow." },
    { "flip_room", "Flip turns the room sound upside down. Try it when the blend sounds thin or hollow." },
    { "name_amp",  "The amp. Tap to choose a built-in amp, your own plugin or a capture file, and mono or stereo." },
    { "name_room", "The room. Tap to choose a built-in room, your own reverb plugin or a room file." },
    { "step",      "Steps to the next built-in sound." },
    { "open",      "Opens the plugin's own window." },
    { "lowcut",    "Low cut removes the bass before the amp. The amp stays tight, and the Clean layer carries the low end." },
    { "drive",     "Drive sets how hard the sound hits the amp. More gives more crunch. The clean sound does not change." },
    { "atone",     "Tone makes the amp layer darker or brighter." },
    { "cab",       "Cab is the speaker cabinet after the amp. Tap to step. Press and hold to load your own cab file." },
    { "size",      "Size sets how long the room rings." },
    { "dist",      "Distance moves the microphone away from the amp." },
    { "rtone",     "Tone makes the room layer darker or brighter." },
    { "feed",      "What the room hears. It hears the amp before the Amp bar (pre-fader). Tap to add the clean sound." },
    { "match",     "Level match keeps the mix as loud as the input while you move the bars and the amp controls. The number shows what it adds." },
    { "bar_clean", "How much clean synth is in the mix. Touch to set. Slide sideways across the bars to set all three." },
    { "bar_amp",   "How much amp is in the mix. Touch to set. Slide sideways across the bars to set all three." },
    { "bar_room",  "How much room is in the mix. Touch to set. Slide sideways across the bars to set all three." },
    { "mute",      "Mute takes this layer out of the mix. The layer keeps running, so the room still hears a muted amp." },
    { "solo",      "Solo plays only this layer, at its real level in the mix. You can solo more than one." },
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
} // namespace splitmix::ui
