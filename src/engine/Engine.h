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
//                       room feed: independent pre-fader throws (amp * roomSendAmp + clean * roomSendClean; amp throw is 0 when amp is off)
//                       -> Distance -> room -> Tone -> Filter ---------------------------- Room
//   each layer -> Flip -> Width -> Pan -> bar, Mute, Solo -> sum -> Level match -> Output
//
// Phase 5b (A/B crossfader): holds two AmpStages and two RoomStages (Side A = 0, Side B = 1) with
// per-side alignment pads (ampPad[0..1], roomPad[0..1]). When morph sits between 0 and 1 and A and B
// differ in a slot, both sides run in parallel, sample-aligned, and crossfade at equal power. At full A
// or full B (or when both sides share the exact same non-plugin sound), only one stage runs.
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
    float getRoomTailSeconds() const noexcept;
    float getRoomTailSeconds (int side) const noexcept;
    float getSmoothedMorph() const noexcept { return smoothedMorphAtomic.load (std::memory_order_relaxed); }

    // in: numInputChannels pointers. out: numOutputChannels pointers. extra[k]: two pointers
    // for layer k's extra output, or nullptr when that output is off. In place is allowed.
    void process (const float* const* in, float* const* out,
                  const std::array<float* const*, numLayers>& extra,
                  int numSamples, const EngineParams& params) noexcept;

    // The total delay the layers are lined up to now: the amp's plus the room's. Changes on the
    // audio thread when a loaded plugin changes its delay; the plugin side tells the DAW.
    int getLatencySamples() const noexcept { return latencyNow.load (std::memory_order_relaxed); }
    int getBuiltInAmpLatency() const noexcept { return amp[0].getBuiltInLatency(); }
    int getCaptureLatencyForRate (double captureRate) const { return amp[0].getCaptureLatencyForRate (captureRate); }

    // The longest delay one slot may add and still be kept in time.
    static constexpr double maxSlotDelaySeconds = 1.0;

    // The user's own plugin in a slot (Layer::amp or Layer::room), per A/B side (0 = A, 1 = B).
    void setExternal (int side, int layer, ExternalProcessor*) noexcept;
    void setExternal (int layer, ExternalProcessor* plugin) noexcept { setExternal (0, layer, plugin); }

    // The user's files and the measured curve of the user's amp plugin, per A/B side. Message thread.
    void setUserRoom (int side, std::shared_ptr<const UserImpulse>);
    void setUserCab (int side, std::shared_ptr<const UserImpulse>);
    void setUserCapture (int side, std::shared_ptr<const UserCapture>);
    void setPluginCurve (int side, AmpCurve);

    void setUserRoom (std::shared_ptr<const UserImpulse> f) { setUserRoom (0, std::move (f)); }
    void setUserCab (std::shared_ptr<const UserImpulse> f) { setUserCab (0, std::move (f)); }
    void setUserCapture (std::shared_ptr<const UserCapture> f) { setUserCapture (0, std::move (f)); }
    void setPluginCurve (AmpCurve c) { setPluginCurve (0, std::move (c)); }

    float getLevelMatchDb() const noexcept { return levelMatch.getLastGainDb(); }
    float getLevelMatchMeasuredSeconds() const noexcept { return levelMatch.measuredSeconds(); }
    int getSwapCount() const noexcept
    {
        return amp[0].getSwapCount() + amp[1].getSwapCount()
             + roomStage[0].getSwapCount() + roomStage[1].getSwapCount();
    }

    // For the tests: how many blocks processed Side B's amp or room stage (verifies zero extra CPU at ends).
    int getSideBProcessCount() const noexcept { return sideBProcessCount.load (std::memory_order_relaxed); }

    static SideEngineParams blendParams (const SideEngineParams& a, const SideEngineParams& b, float m) noexcept;

    std::array<float, 2> takePeaks (bool output) noexcept;
    std::array<std::array<float, 2>, numLayers> takeLayerPeaks() noexcept;

    // Non-destructive snapshot of the most recent block's peaks for local CLI/MCP metering.
    struct MetersSnapshot
    {
        std::array<float, 2> input { 0.0f, 0.0f };
        std::array<float, 2> output { 0.0f, 0.0f };
        std::array<std::array<float, 2>, numLayers> layer {};
        float levelMatchDb = 0.0f;
    };
    MetersSnapshot readMetersSnapshot() const noexcept;

    static constexpr int scopeLines = 4;
    static constexpr int scopeSize = 8192;    // a power of two; 170 ms at 48 kHz

    juce::uint32 readScope (const std::array<float*, scopeLines>& dest, int count) const noexcept;
    double getSampleRate() const noexcept { return rate; }

private:
    class IrWorker;

    void processChunk (const float* const* in, float* const* out,
                       const std::array<float* const*, numLayers>& extra,
                       int offset, int n, const EngineParams& params) noexcept;
    void shapeLayer (juce::AudioBuffer<float>& buf, int layer, int n, const SideEngineParams& params) noexcept;
    static std::array<float, numLayers> barTargets (const SideEngineParams&) noexcept;
    static std::array<float, numLayers> heardTargets (const SideEngineParams&) noexcept;
    static void notePeak (std::atomic<float>& slot, float value) noexcept;

    double rate = 48000.0;
    int numIn = 2, numOut = 2;
    bool prepared = false;

    // The user's files, per A/B side. Set on the message thread and read by the worker.
    struct UserData
    {
        std::shared_ptr<const UserImpulse> room, cab;
        std::shared_ptr<const UserCapture> capture;
        AmpCurve pluginCurve;
        int roomVersion = 0, cabVersion = 0, captureVersion = 0, curveVersion = 0;
    };
    juce::CriticalSection userLock;
    std::array<UserData, 2> user;

    std::array<AmpStage, 2> amp;
    std::array<RoomStage, 2> roomStage;
    LevelMatch levelMatch;

    struct Unpredicted
    {
        Unpredicted() = default;
        Unpredicted (const SideEngineParams& eff, const EngineParams& full, int swaps, bool ampCurveKnown, int morphBucket) noexcept;
        bool operator== (const Unpredicted&) const noexcept;

        float blindDrive = 0;
        std::array<float, numLayers> pan {}, width {};
        float ampFilter = 0, ampTone = 0, roomSize = 0, roomTone = 0, roomFilter = 0, roomStretch = 0;
        float roomSendClean = 0, roomSendAmp = 1;
        int cab = 0, ampVoice = 0, roomVoice = 0, swaps = 0, morphBucket = 0;
        Source ampSource = Source::builtIn, roomSource = Source::builtIn;
        bool cabFileLoaded = false, ampFlip = false, ampStereo = false, roomFlip = false, ampOn = true, roomOn = true;
        unsigned int soundStamp = 0;
    };
    Unpredicted lastUnpredicted;
    std::unique_ptr<IrWorker> worker;

    juce::AudioBuffer<float> input, dry, cleanBuf, cleanForRoom, ampBuf, ampBufB, roomBuf, roomBufB, mix;
    juce::AudioBuffer<float> inputLate;   // the trimmed input, as late as the layers: Level match's reference

    // Lining up: per-side ampPad[0..1] and roomPad[0..1] pad each side to the larger delay of A and B
    // BEFORE equal-power crossfading, so morphing never shifts timing or comb-filters.
    dsp::TapDelay cleanDelay, dryDelay, ampWait, driveWait;
    std::array<dsp::TapDelay, 2> ampPad, roomPad;
    int alignAmp = 0, alignRoom = 0, maxSlotDelay = 0;
    std::array<int, 2> activePadAmp { 0, 0 }, activePadRoom { 0, 0 };
    juce::SmoothedValue<float> alignGain;
    std::atomic<int> latencyNow { 0 };
    std::atomic<bool> resetPending { false };
    std::atomic<bool> hasSideBAtomic { false };
    std::atomic<int> sideBProcessCount { 0 };
    std::atomic<float> smoothedMorphAtomic { 0.0f };
    std::array<bool, 2> wasAmpRunning { false, false }, wasRoomRunning { false, false };
    std::array<int, 2> roomDrainRemaining { 0, 0 }, roomSilentSamples { 0, 0 };

    // Phase 5b: smoothed morph trajectory (30 ms ramp) and single-side handoff dip when B diverges at m=1.
    juce::SmoothedValue<float> morphSmooth;
    std::vector<float> morphBuf;
    int activeSingleAmp = 0, activeSingleRoom = 0;
    juce::SmoothedValue<float> ampHandGain, roomHandGain;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputGain, outputGain;
    juce::SmoothedValue<float> matchOn, driveDb, bypassMix, ampPanel, roomPanel, feedAmp, feedClean;
    std::array<juce::SmoothedValue<float>, numLayers> barGain, heardGain, flip, panL, panR, width;

    std::vector<float> ampGain, ampUnscale, ampCorrelation, crossUnscale, roomGain, roomUnscale;
    float roomPower = -1.0f, roomAttackEase = 0.0f;

    std::array<std::atomic<float>, 2> inputPeak { 0.0f, 0.0f }, outputPeak { 0.0f, 0.0f };
    std::array<std::array<std::atomic<float>, 2>, numLayers> layerPeak {};
    std::array<std::atomic<float>, 2> lastInputPeak { 0.0f, 0.0f }, lastOutputPeak { 0.0f, 0.0f };
    std::array<std::array<std::atomic<float>, 2>, numLayers> lastLayerPeak {};

    static_assert (std::atomic<float>::is_always_lock_free, "the scope ring must never lock");
    using ScopeRing = std::array<std::array<std::atomic<float>, scopeSize>, scopeLines>;
    std::unique_ptr<ScopeRing> scope;
    std::atomic<juce::uint32> scopeWritten { 0 };
};
} // namespace splitmix
