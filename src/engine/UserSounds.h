#pragma once

#include "AmpCurve.h"
#include "BuiltInSounds.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <memory>

// The user's own files in the slots: an amp capture (.nam), a room recording and a cab file
// (WAV or AIFF). Each is read and checked once, off the audio thread, and then never changes.
// The file's bytes are kept too, because the DAW project keeps its own copy (Michael's choice,
// 2026-12-02), so a project still works after the file moves or on another computer.

namespace splitmix
{
struct UserCapture
{
    juce::String name;          // the file's name, as the panel shows it
    juce::MemoryBlock json;     // the .nam file
    double rate = 48000.0;      // the rate the capture was made at
    AmpCurve curve;             // trim and level curve, measured like the built-in voices
};

struct UserImpulse
{
    juce::String name;
    juce::MemoryBlock file;     // the file as it was loaded
    BuiltInSounds::Ir ir;       // the sound, ready for the room or the cabinet
};

namespace user
{
    // Files bigger than this are refused. A room recording of 10 s in stereo at 96 kHz is 7.7 MB.
    inline constexpr size_t maxFileBytes = 64u * 1024u * 1024u;
    // Responses longer than this are cut (with a fade): a room at 12 s, a cabinet at 1 s.
    inline constexpr double maxRoomSeconds = 12.0, maxCabSeconds = 1.0;

    // Reads and checks an amp capture, and measures it through the default cabinet. Takes a
    // fraction of a second. Returns nullptr with a message for the user when it cannot be used:
    // not a capture, or a model type that would take memory or a lock while sound plays
    // (ConvNet, Slimmable), which Split Mix refuses.
    std::shared_ptr<const UserCapture> readCapture (const juce::MemoryBlock& file, const juce::String& name,
                                                    juce::String& error);

    // Reads a room recording (keeps two channels, measures how long it rings) or a cab file
    // (one channel, brought to the level of the built-in 2x12, so Cab does not jump).
    std::shared_ptr<const UserImpulse> readImpulse (const juce::MemoryBlock& file, const juce::String& name,
                                                    bool room, juce::String& error);

    // How long a room recording rings (RT60, seconds), from its decay.
    float measureRingSeconds (const juce::AudioBuffer<float>&, double rate);
} // namespace user
} // namespace splitmix
