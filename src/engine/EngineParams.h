#pragma once

#include <array>

// One block's worth of settings, in plain units. The processor fills it from the DAW
// parameters at the start of each block; the engine never touches the parameter tree.

namespace splitmix
{
enum Layer { clean = 0, amp = 1, room = 2, numLayers = 3 };

// What plays in the Amp or the Room slot. Phase 4.
enum class Source { builtIn = 0, plugin = 1, file = 2, nothing = 3 };

struct EngineParams
{
    std::array<float, numLayers> level { 0.7f, 0.6f, 0.35f };   // 0 to 1
    std::array<bool,  numLayers> mute  {};
    std::array<bool,  numLayers> solo  {};
    std::array<float, numLayers> pan   {};                        // -1 (left) to 1 (right)
    std::array<float, numLayers> width { 1.0f, 1.0f, 1.0f };     // 0 (mono) to 1.5

    float inputDb  = 0.0f;
    float outputDb = 0.0f;
    bool levelMatch = true;
    bool bypass = false;

    bool ampOn = true;
    bool roomOn = true;

    float ampFilter = 0.0f;     // the Filter knob, -100 (high cut) to +100 (low cut); see FilterMap.h
    float driveDb = 0.0f;
    float ampTone = 0.0f;       // -1 (dark) to 1 (bright)
    int cab = 2;                // 0 Off, 1 1x12, 2 2x12, 3 4x12, 4 your cab file (Off until phase 4)
    bool ampFlip = false;
    bool ampStereo = false;
    int ampVoice = 0;           // built-in amp choice, 0 to 5

    float roomSize = 0.5f;      // 0 to 1
    float roomDistanceMs = 9.0f;
    float roomTone = 0.0f;      // -1 to 1
    bool roomFlip = false;
    int roomVoice = 0;          // built-in room choice, 0 to 5
    float roomFilter = 0.0f;    // the Room's Filter knob, -100 to +100
    float roomStretch = 1.0f;   // 0.5 (half length, octave up) to 2.0 (double length, octave down)
    bool roomHearsClean = false;

    // Phase 4: the user's own plugins and files. A slot with nothing playing (empty, missing, or a
    // plugin that did not load) comes with ampOn or roomOn false, so it acts as switched off.
    Source ampSource = Source::builtIn;
    Source roomSource = Source::builtIn;
    bool cabFileLoaded = false; // Cab choice 4 ("Your cab file") has a file to play
    int ampPluginLatency = 0;   // samples the user's own amp plugin delays its sound
    int roomPluginLatency = 0;  // the same for the room plugin
    // Phase 5 (A and B): the larger delay of the two sides for each slot, so switching A and B
    // keeps the total latency and layer alignment constant.
    int ampAlign = 0;
    int roomAlign = 0;

    // Changes whenever the user's own sound changes in a way the settings above do not show:
    // another plugin or file in a slot, a setting inside the user's plugin, A or B. Level match
    // then catches up fast (LevelMatch::soundChanged). Any other value than the last one counts.
    unsigned int soundStamp = 0;
};
} // namespace splitmix
