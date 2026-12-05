#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Every DAW parameter of Split Mix.
//
// RULES (from AGENTS.md and the phase 1 log):
// - An id and a DAW name never change after phase 1. Saved automation depends on them.
// - The order never changes. It keeps the list tidy in every DAW, and the test checks it.
// - A new parameter goes at the end of the list, never in the middle.
// - A new parameter gets a version hint higher than every earlier one (firstVersion + 1, and so on).
//   Logic finds AU parameters by their place in a list sorted by version hint. A new parameter
//   with an old hint can land in the middle and shift the others.
// - getNumPrograms() stays 1. With more, the VST3 adds a "Program" parameter to this list.
// - A choice list never loses or reorders an item. A new item goes at the end.
//
// TWO PRE-1.0 EXCEPTIONS, made before any release (Michael's yes):
// 1. Phase 3b (2026-12-02): "Amp low cut" (amp_low_cut) became "Amp filter" (amp_filter), in the
//    same place, with a new range.
// 2. Phase 5 polish (2026-12-04): amp_cab, amp_model, and room_model are padded to 16 choice
//    entries (extra slots reserved for future built-in sounds) so adding sounds after 1.0 never
//    shifts VST3 or CLAP normalized step positions. The rules above hold for everything after 1.0.

namespace splitmix::params
{
// Version hint for every parameter made in phase 1. A parameter added later gets a higher number.
inline constexpr int firstVersion = 1;
// Version hint for the parameters added in phase 3b (Room filter).
inline constexpr int phase3bVersion = 2;
// Version hint for the parameters added in phase 5 (Room stretch).
inline constexpr int phase5Version = 3;
// Version hint for the parameters added in phase 5b (A/B morph).
inline constexpr int phase5bVersion = 4;
// Version hint for the parameters added in phase 5c (Room send throws).
inline constexpr int phase5cVersion = 5;

namespace id
{
    inline constexpr const char* cleanLevel   = "clean_level";
    inline constexpr const char* ampLevel     = "amp_level";
    inline constexpr const char* roomLevel    = "room_level";
    inline constexpr const char* cleanMute    = "clean_mute";
    inline constexpr const char* ampMute      = "amp_mute";
    inline constexpr const char* roomMute     = "room_mute";
    inline constexpr const char* cleanSolo    = "clean_solo";
    inline constexpr const char* ampSolo      = "amp_solo";
    inline constexpr const char* roomSolo     = "room_solo";
    inline constexpr const char* cleanPan     = "clean_pan";
    inline constexpr const char* ampPan       = "amp_pan";
    inline constexpr const char* roomPan      = "room_pan";
    inline constexpr const char* cleanWidth   = "clean_width";
    inline constexpr const char* ampWidth     = "amp_width";
    inline constexpr const char* roomWidth    = "room_width";
    inline constexpr const char* input        = "input";
    inline constexpr const char* output       = "output";
    inline constexpr const char* levelMatch   = "level_match";
    inline constexpr const char* bypass       = "bypass";
    inline constexpr const char* ampOn        = "amp_on";
    inline constexpr const char* roomOn       = "room_on";
    inline constexpr const char* ampFilter    = "amp_filter";
    inline constexpr const char* ampDrive     = "amp_drive";
    inline constexpr const char* ampTone      = "amp_tone";
    inline constexpr const char* ampCab       = "amp_cab";
    inline constexpr const char* ampFlip      = "amp_flip";
    inline constexpr const char* ampStereo    = "amp_stereo";
    inline constexpr const char* ampModel     = "amp_model";
    inline constexpr const char* roomSize     = "room_size";
    inline constexpr const char* roomDistance = "room_distance";
    inline constexpr const char* roomTone     = "room_tone";
    inline constexpr const char* roomFlip     = "room_flip";
    inline constexpr const char* roomModel    = "room_model";
    inline constexpr const char* roomHears    = "room_hears";
    inline constexpr const char* roomFilter   = "room_filter";   // phase 3b, at the end
    inline constexpr const char* roomStretch  = "room_stretch";  // phase 5, at the end
    inline constexpr const char* abMorph       = "ab_morph";        // phase 5b, at the end
    inline constexpr const char* roomSendClean = "room_send_clean"; // phase 5c, at the end
    inline constexpr const char* roomSendAmp   = "room_send_amp";   // phase 5c, at the end
    // amp_knob_1 to amp_knob_8 and room_knob_1 to room_knob_8 come from knobId().
}

inline constexpr int knobsPerSlot = 8;
inline constexpr int numBuiltInAmps = 6;
inline constexpr int numBuiltInRooms = 6;
inline constexpr int numCabChoices = 5;   // Off, 1x12, 2x12, 4x12, Your cab file
inline constexpr int choiceCapacity = 16; // fixed parameter choice count so future sounds never shift steps

// "amp_knob_3" for (amp, 3). Knob numbers start at 1.
juce::String knobId (bool amp, int number);

// Choice lists. Padded to choiceCapacity with reserved entries (hidden in the UI, clamped in the engine).
juce::StringArray cabChoices();       // Off, 1x12, 2x12, 4x12, Your cab file + reserved
juce::StringArray ampModelChoices();  // the six built-in amps + reserved
juce::StringArray roomModelChoices(); // the six built-in rooms + reserved
juce::StringArray roomHearsChoices(); // Amp, Amp and clean

// The Filter's corner frequency as the tile shows it ("110 Hz", "1.8 kHz"). The knob runs from -100 to +100.
juce::String filterHzText (float knob);

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// The parameter ids in their fixed order. Used by the test that guards the list.
juce::StringArray allIdsInOrder();
} // namespace splitmix::params
