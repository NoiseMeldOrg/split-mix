#pragma once

#include "AmpStage.h"
#include "EngineParams.h"
#include "External.h"
#include "LevelMatch.h"
#include "RoomStage.h"
#include "UserSounds.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <vector>

namespace splitmix
{
// Split Mix's sound: Clean, Amp and Room from one input, mixed by the bars.
//
//   in -> Input -+-- (wait for the amp and the room) ------------------------------------ Clean
//                +-- Filter low cut -> Drive -> amp -> Tone -> Cab -> Filter high cut -+- (wait for the room) -- Amp
//                       room feed: the amp before its bar (+ clean waited for the amp; clean alone if the amp is off)
//                       -> Distance -> room -> Tone -> Filter ---------------------------- Room
//   each layer -> Flip -> Width -> Pan -> bar, Mute, Solo -> sum -> Level match -> Output
//
// The amp is a built-in capture, the user's capture file or the user's plugin; the room is a
// recording (built in or the user's file) or the user's plugin (phase 4). Whatever delay the amp
// and the room add, the layers stay in time: Clean waits for both, the Amp layer for the room,
// and the DAW is told the total. A change of delay dips the output to zero for a moment.
//
// prepare() runs on the message thread with audio stopped. process() runs on the audio
// thread and never allocates, locks, or touches files.
class Engine
{
public:
    static constexpr int maxChunk = 1024;
    static constexpr double rampSeconds = 0.03;

    Engine();
    ~Engine();

    void prepare (double sampleRate, int numInputChannels, int numOutputChannels, const EngineParams& params);
    void release();

    // Schedules an audio-thread clear of delay lines, filters, and convolution tails on the
    // next block (safe to call from any thread). Keeps Level match's memory intact.
    void requestReset() noexcept { resetPending.store (true, std::memory_order_release); }

    // Current shaped room tail length in seconds (for DAW tail reporting).
    float getRoomTailSeconds() const noexcept { return roomStage.getTailSeconds(); }

    // in: numInputChannels pointers. out: numOutputChannels pointers. extra[k]: two pointers
    // for layer k's extra output, or nullptr when that output is off. In place is allowed.
    void process (const float* const* in, float* const* out,
                  const std::array<float* const*, numLayers>& extra,
                  int numSamples, const EngineParams& params) noexcept;

    // The total delay the layers are lined up to now: the amp's plus the room's. Changes on the
    // audio thread when a loaded plugin changes its delay; the plugin side tells the DAW.
    int getLatencySamples() const noexcept { return latencyNow.load (std::memory_order_relaxed); }
    int getBuiltInAmpLatency() const noexcept { return amp.getBuiltInLatency(); }
    int getCaptureLatencyForRate (double captureRate) const { return amp.getCaptureLatencyForRate (captureRate); }

    // The longest delay one slot may add and still be kept in time.
    static constexpr double maxSlotDelaySeconds = 1.0;

    // The user's own plugin in a slot (Layer::amp or Layer::room), or nullptr. Set once, before
    // prepare. The engine calls it on the audio thread while that slot's source is a plugin.
    void setExternal (int layer, ExternalProcessor*) noexcept;

    // The user's files and the measured curve of the user's amp plugin. Message thread. The
    // engine's worker makes them ready and hands them to the audio thread. A null file clears it.
    void setUserRoom (std::shared_ptr<const UserImpulse>);
    void setUserCab (std::shared_ptr<const UserImpulse>);
    void setUserCapture (std::shared_ptr<const UserCapture>);
    void setPluginCurve (AmpCurve);
    float getLevelMatchDb() const noexcept { return levelMatch.getLastGainDb(); }
    // For the tests only (it reads the audio thread's own number): how many seconds of sound Level
    // match's measurements hold now. 3 when settled, less after a change it has to catch up with.
    float getLevelMatchMeasuredSeconds() const noexcept { return levelMatch.measuredSeconds(); }
    // For the tests only: goes up when a new response, capture or level curve from the background
    // worker is taken into the sound, or a slot's source switches.
    int getSwapCount() const noexcept { return amp.getSwapCount() + roomStage.getSwapCount(); }

    // For the meters: the loudest sample of each channel since the last call, as plain gain.
    // The input is measured after the Input trim, the output after everything.
    // Called from the screen's timer. The audio thread only writes four atomics per block.
    std::array<float, 2> takePeaks (bool output) noexcept;

    // For the meter of each mix bar (2026-12-04): the loudest sample of each layer since the last
    // call, left and right, as the layer is heard in the mix: after its bar, Mute, Solo, Level
    // match and Output, and silent while bypassed. With a stereo output it is what the layer's
    // extra output carries. With a mono output it is the layer's share of the mono sum, and both
    // values are the same. The audio thread writes six atomics per block.
    std::array<std::array<float, 2>, numLayers> takeLayerPeaks() noexcept;

    // For the display across the top. The audio thread writes the newest samples of four lines
    // into a ring, with no lock: Clean, Amp and Room as each is heard in the mix (after its bar,
    // Mute, Solo, Level match and Output; silent while bypassed), and the output, all in mono.
    static constexpr int scopeLines = 4;
    static constexpr int scopeSize = 8192;    // a power of two; 170 ms at 48 kHz

    // Copies the newest `count` samples of each line into dest[line][0 .. count). Returns how many
    // samples were ever written, so the reader can tell how many are new since its last call.
    // The screen may catch a sample while it is written; on a scope that is at most one pixel.
    juce::uint32 readScope (const std::array<float*, scopeLines>& dest, int count) const noexcept;
    double getSampleRate() const noexcept { return rate; }

private:
    class IrWorker;

    void processChunk (const float* const* in, float* const* out,
                       const std::array<float* const*, numLayers>& extra,
                       int offset, int n, const EngineParams& params) noexcept;
    void shapeLayer (juce::AudioBuffer<float>& buf, int layer, int n, const EngineParams& params) noexcept;
    static std::array<float, numLayers> barTargets (const EngineParams&) noexcept;
    static std::array<float, numLayers> heardTargets (const EngineParams&) noexcept;
    static void notePeak (std::atomic<float>& slot, float value) noexcept;

    double rate = 48000.0;
    int numIn = 2, numOut = 2;
    bool prepared = false;

    // The user's files, set on the message thread and read by the worker (never by the audio thread).
    struct UserData
    {
        std::shared_ptr<const UserImpulse> room, cab;
        std::shared_ptr<const UserCapture> capture;
        AmpCurve pluginCurve;
        int roomVersion = 0, cabVersion = 0, captureVersion = 0, curveVersion = 0;
    };
    juce::CriticalSection userLock;
    UserData user;

    AmpStage amp;
    RoomStage roomStage;
    LevelMatch levelMatch;

    // What Level match cannot calculate. When any of it differs from the last chunk, the sound of
    // a layer changed (or is about to), and Level match catches up fast (LevelMatch::soundChanged).
    // The bars and Drive are not here: Level match calculates those, at once. (Drive is here for
    // an amp with no level curve, the user's plugin that could not be measured: `blindDrive`.)
    // Input is not here: the output follows it dB for dB. Distance is not here either: it only
    // moves the room in time.
    struct Unpredicted
    {
        Unpredicted() = default;
        Unpredicted (const EngineParams&, int swaps, bool ampCurveKnown) noexcept;
        bool operator== (const Unpredicted&) const noexcept;

        float blindDrive = 0;

        std::array<float, numLayers> pan {}, width {};
        float ampFilter = 0, ampTone = 0, roomSize = 0, roomTone = 0, roomFilter = 0, roomStretch = 0;
        int cab = 0, ampVoice = 0, roomVoice = 0, swaps = 0;
        Source ampSource = Source::builtIn, roomSource = Source::builtIn;
        bool cabFileLoaded = false, ampFlip = false, ampStereo = false, roomFlip = false, roomHearsClean = false, ampOn = true, roomOn = true;
        unsigned int soundStamp = 0;
    };
    Unpredicted lastUnpredicted;
    std::unique_ptr<IrWorker> worker;

    juce::AudioBuffer<float> input, dry, cleanBuf, cleanForRoom, ampBuf, roomBuf, mix;
    juce::AudioBuffer<float> inputLate;   // the trimmed input, as late as the layers: Level match's reference

    // Lining up: Clean has two taps (the amp's delay, for the room's feed; the amp's plus the
    // room's, for the Clean layer). The Amp layer waits for the room. Bypass's dry sound and the
    // Drive value Level match reads wait for the total. ampPad and roomPad delay a shorter A/B
    // side so both sides share the larger delay and switching never shifts timing.
    dsp::TapDelay cleanDelay, dryDelay, ampWait, driveWait, ampPad, roomPad;
    int alignAmp = 0, alignRoom = 0, activePadAmp = 0, activePadRoom = 0, maxSlotDelay = 0;
    juce::SmoothedValue<float> alignGain;
    std::atomic<int> latencyNow { 0 };
    std::atomic<bool> resetPending { false };
    bool wasAmpRunning = false, wasRoomRunning = false;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputGain, outputGain;
    juce::SmoothedValue<float> matchOn, driveDb, bypassMix, ampPanel, roomPanel, feedAmp, feedClean;
    std::array<juce::SmoothedValue<float>, numLayers> barGain, heardGain, flip, panL, panR, width;
    // Per sample: the amp's expected gain and its inverse, its expected correlation with the
    // clean sound and its inverse. Level match uses them so Drive is matched at once.
    std::vector<float> ampGain, ampUnscale, ampCorrelation, crossUnscale, roomGain, roomUnscale;
    float roomPower = -1.0f, roomEase = 0.0f;

    std::array<std::atomic<float>, 2> inputPeak { 0.0f, 0.0f }, outputPeak { 0.0f, 0.0f };
    std::array<std::array<std::atomic<float>, 2>, numLayers> layerPeak {};   // [layer][left, right], all 0

    // The display's ring: 128 KB, so it lives on the heap (an Engine may sit on a thread's stack).
    // Made once in the constructor, never while sound plays.
    static_assert (std::atomic<float>::is_always_lock_free, "the scope ring must never lock");
    using ScopeRing = std::array<std::array<std::atomic<float>, scopeSize>, scopeLines>;
    std::unique_ptr<ScopeRing> scope;
    std::atomic<juce::uint32> scopeWritten { 0 };
};
} // namespace splitmix
