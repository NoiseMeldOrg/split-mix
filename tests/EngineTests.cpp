// Tests for Split Mix's sound engine. Run by ctest on every build.
//
// Each check prints PASS or FAIL with the numbers it saw. The program fails if any check fails.

#include "engine/Engine.h"
#include "engine/FilterMap.h"
#include "StateReader.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <new>
#include <random>
#include <thread>
#include <vector>

//==============================================================================
// Counts memory allocations made on the thread that is "playing sound".
namespace
{
thread_local bool countingAllocations = false;
std::atomic<int> allocationsWhilePlaying { 0 };
} // namespace

void* operator new (std::size_t size)
{
    if (countingAllocations)
        allocationsWhilePlaying.fetch_add (1);
    if (auto* p = std::malloc (size == 0 ? 1 : size))
        return p;
    throw std::bad_alloc();
}

void* operator new[] (std::size_t size) { return operator new (size); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
using splitmix::Engine;
using splitmix::EngineParams;
using splitmix::SideEngineParams;

int failures = 0;
int checks = 0;

void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok)
        ++failures;
    std::cout << (ok ? "PASS  " : "FAIL  ") << what << "\n";
}

struct Signal
{
    std::vector<float> l, r;
    explicit Signal (int n) : l ((size_t) n), r ((size_t) n) {}
    int size() const { return (int) l.size(); }
};

Signal pinkNoise (int n, float rmsDb, unsigned seed = 7)
{
    Signal s (n);
    std::mt19937 rng (seed);
    std::normal_distribution<float> normal (0.0f, 1.0f);
    float b0 = 0, b1 = 0, b2 = 0, c0 = 0, c1 = 0, c2 = 0;
    for (int i = 0; i < n; ++i)
    {
        auto w = normal (rng);
        b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
        s.l[(size_t) i] = b0 + b1 + b2 + w * 0.1848f;
        w = normal (rng);
        c0 = 0.99765f * c0 + w * 0.0990460f; c1 = 0.96300f * c1 + w * 0.2965164f; c2 = 0.57000f * c2 + w * 1.0526913f;
        s.r[(size_t) i] = c0 + c1 + c2 + w * 0.1848f;
    }
    double p = 0;
    for (int i = 0; i < n; ++i) p += 0.5 * ((double) s.l[(size_t) i] * s.l[(size_t) i] + (double) s.r[(size_t) i] * s.r[(size_t) i]);
    const auto g = (float) (std::pow (10.0, rmsDb / 20.0) / std::sqrt (p / n));
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] *= g; s.r[(size_t) i] *= g; }
    return s;
}

struct Render
{
    Signal main;
    std::array<Signal, 3> extra { Signal (0), Signal (0), Signal (0) };
};

// Runs a signal through the engine in DAW-sized blocks. `change` may edit the settings
// before each block (block index, params).
template <typename Change>
Render run (Engine& e, const Signal& in, EngineParams p, int block, bool withExtras, Change change, int numOut = 2)
{
    Render r { Signal (in.size()) };
    if (withExtras)
        for (auto& x : r.extra) x = Signal (in.size());

    for (int pos = 0, index = 0; pos < in.size(); pos += block, ++index)
    {
        const auto n = std::min (block, in.size() - pos);
        change (index, p);
        const float* ins[] { in.l.data() + pos, in.r.data() + pos };
        float* outs[] { r.main.l.data() + pos, r.main.r.data() + pos };
        float* ex[3][2];
        std::array<float* const*, 3> extra {};
        for (int k = 0; k < 3; ++k)
        {
            if (! withExtras) continue;
            ex[k][0] = r.extra[(size_t) k].l.data() + pos;
            ex[k][1] = r.extra[(size_t) k].r.data() + pos;
            extra[(size_t) k] = ex[k];
        }
        e.process (ins, outs, extra, n, p);
        if (numOut == 1)
            std::copy (r.main.l.begin() + pos, r.main.l.begin() + pos + n, r.main.r.begin() + pos);
    }
    return r;
}

Render run (Engine& e, const Signal& in, EngineParams p, int block = 512, bool withExtras = false)
{
    return run (e, in, p, block, withExtras, [] (int, EngineParams&) {});
}

double rmsDb (const Signal& s, int from, int to)
{
    double p = 0;
    for (int i = from; i < to; ++i)
        p += 0.5 * ((double) s.l[(size_t) i] * s.l[(size_t) i] + (double) s.r[(size_t) i] * s.r[(size_t) i]);
    return 10.0 * std::log10 (p / (to - from) + 1.0e-30);
}

// K-weighted level, the way Level match itself listens.
double loudnessDb (const Signal& s, int from, int to, double rate)
{
    splitmix::dsp::KWeighting kl, kr;
    kl.prepare (rate);
    kr.prepare (rate);
    double p = 0;
    for (int i = 0; i < to; ++i)
    {
        const auto l = kl.processSample (s.l[(size_t) i]);
        const auto r = kr.processSample (s.r[(size_t) i]);
        if (i >= from) p += 0.5 * ((double) l * l + (double) r * r);
    }
    return 10.0 * std::log10 (p / (to - from) + 1.0e-30);
}

// Punchy, stop-start sound: four short saw notes a second, each as loud as chance makes it
// (24 dB apart at most). Into a pushed amp this is what makes a level control pump.
Signal stopStartHits (double rate, int seconds)
{
    Signal hits ((int) rate * seconds);
    std::mt19937 rng (5);
    std::uniform_real_distribution<float> loud (0.05f, 0.8f);
    for (int start = 0; start < hits.size(); start += (int) (rate * 0.25))
    {
        const auto a = loud (rng);
        const auto f = 55.0f * (1 + (start / (int) (rate * 0.25)) % 4);
        for (int i = 0; i < (int) (rate * 0.2) && start + i < hits.size(); ++i)
        {
            const auto v = a * std::exp (-(float) i / (float) (0.04 * rate)) * (std::fmod (f * (float) i / (float) rate, 1.0f) * 2.0f - 1.0f);
            hits.l[(size_t) (start + i)] = hits.r[(size_t) (start + i)] = v;
        }
    }
    return hits;
}

// The user's own amp plugin, for the tests: a gain that the test can change.
struct GainPlugin : splitmix::ExternalProcessor
{
    float gain = 1.0f;

    bool process (juce::AudioBuffer<float>& io, int n, bool, int) noexcept override
    {
        io.applyGain (0, n, gain);
        return true;
    }
};

EngineParams onlyClean()
{
    EngineParams p;
    p.level = { 1.0f, 0.0f, 0.0f };
    p.levelMatch = false;
    return p;
}

//==============================================================================
void testLatency()
{
    for (auto rate : { 48000.0, 44100.0, 96000.0 })
    {
        Engine e;
        e.prepare (rate, 2, 2, EngineParams{});
        const auto latency = e.getLatencySamples();
        if (rate == 48000.0)
            check (latency == 0, "no delay at 48 kHz (got " + juce::String (latency) + ")");
        else
            check (latency > 0 && latency < (int) (0.002 * rate), "rate conversion delay at " + juce::String (rate) + " Hz is small and reported (" + juce::String (latency) + " samples)");
    }
}

void testBypassNull (double rate)
{
    Engine e;
    EngineParams p;
    p.bypass = true;
    e.prepare (rate, 2, 2, p);
    const auto in = pinkNoise ((int) rate, -18.0f);
    const auto out = run (e, in, p);
    const auto d = e.getLatencySamples();

    float worst = 0;
    for (int i = d; i < in.size(); ++i)
        worst = std::max ({ worst, std::abs (out.main.l[(size_t) i] - in.l[(size_t) (i - d)]),
                            std::abs (out.main.r[(size_t) i] - in.r[(size_t) (i - d)]) });
    check (worst < 1.0e-6f, "bypass passes the sound unchanged, in time, at " + juce::String (rate) + " Hz (worst error " + juce::String (worst) + ")");
}

void testCleanNull (double rate)
{
    Engine e;
    const auto p = onlyClean();
    e.prepare (rate, 2, 2, p);
    const auto in = pinkNoise ((int) rate, -18.0f);
    const auto out = run (e, in, p);
    const auto d = e.getLatencySamples();

    float worst = 0;
    for (int i = (int) (0.1 * rate); i < in.size(); ++i)
        worst = std::max ({ worst, std::abs (out.main.l[(size_t) i] - in.l[(size_t) (i - d)]),
                            std::abs (out.main.r[(size_t) i] - in.r[(size_t) (i - d)]) });
    check (worst < 1.0e-5f, "Clean alone at 100% is the input, in time, at " + juce::String (rate) + " Hz (worst error " + juce::String (worst) + ")");
}

// A click through Clean and Amp must arrive at the same moment from both.
void testClickAlignment (double rate)
{
    const auto onset = [&] (const EngineParams& p)
    {
        Engine e;
        e.prepare (rate, 2, 2, p);
        Signal in ((int) rate);
        const int at = (int) (0.5 * rate);
        in.l[(size_t) at] = in.r[(size_t) at] = 0.5f;
        auto out = run (e, in, p);
        float peak = 0;
        for (auto v : out.main.l) peak = std::max (peak, std::abs (v));
        for (int i = at - 200; i < in.size(); ++i)
            if (std::abs (out.main.l[(size_t) i]) > 0.25f * peak)
                return i - at;
        return -9999;
    };

    auto clean = onlyClean();
    auto ampOnly = onlyClean();
    ampOnly.level = { 0.0f, 1.0f, 0.0f };
    ampOnly.cab = 0;
    ampOnly.driveDb = 12.0f;

    const auto c = onset (clean);
    const auto a = onset (ampOnly);
    check (std::abs (c - a) <= 2, "a click through Clean and Amp lines up at " + juce::String (rate) + " Hz (clean at "
                                       + juce::String (c) + ", amp at " + juce::String (a) + " samples)");
}

void testLevelMatch (double rate)
{
    const int seconds = 6;
    const auto in = pinkNoise ((int) rate * seconds, -20.0f, 11);
    const auto tailFrom = (int) (rate * (seconds - 1));
    const auto inLoud = loudnessDb (in, tailFrom, in.size(), rate);

    struct Case { const char* name; std::array<float, 3> level; float drive; float tone; int cab; float size; };
    const Case cases[] {
        { "default bars", { 0.7f, 0.6f, 0.35f }, 0.0f, 0.0f, 2, 0.5f },
        { "amp up, Drive +12", { 0.3f, 1.0f, 0.2f }, 12.0f, 0.0f, 2, 0.5f },
        { "clean only", { 1.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 2, 0.5f },
        { "room up, dark tones, 4x12", { 0.2f, 0.4f, 1.0f }, -6.0f, -0.8f, 3, 1.0f },
        { "Drive +24, no cab", { 0.5f, 0.9f, 0.3f }, 24.0f, 0.5f, 0, 0.2f },
    };

    for (const auto& c : cases)
    {
        Engine e;
        EngineParams p;
        p.level = c.level;
        p.driveDb = c.drive;
        p.ampTone = c.tone;
        p.cab = c.cab;
        p.roomSize = c.size;
        e.prepare (rate, 2, 2, p);
        const auto out = run (e, in, p);
        const auto diff = loudnessDb (out.main, tailFrom, in.size(), rate) - inLoud;
        check (std::abs (diff) < 1.0, juce::String ("Level match, ") + c.name + ": output within 1 dB of input (" + juce::String (diff, 2) + " dB)");
    }

    // Moving the bars and Drive while it plays: the level must stay within about 1 dB.
    {
        Engine e;
        EngineParams p;
        e.prepare (rate, 2, 2, p);
        const auto long_in = pinkNoise ((int) rate * 8, -20.0f, 12);
        const auto blocksPerSecond = (int) rate / 512;
        const auto out = run (e, long_in, p, 512, false, [&] (int index, EngineParams& q)
        {
            // From 2 s, the bars and Drive start to move, the way a hand moves them.
            const auto t = (double) index / blocksPerSecond;
            const auto m = juce::jlimit (0.0, 1.0, t - 2.0);
            const auto u = t - 2.0;
            q.level[0] = (float) (0.7 + m * 0.25 * std::sin (u * 1.3));
            q.level[1] = (float) (0.6 + m * 0.35 * std::sin (u * 0.7));
            q.level[2] = (float) (0.35 + m * 0.3 * std::sin (u * 0.9));
            q.driveDb = (float) (m * 9.0 * std::sin (u * 0.5));
        });
        // Compare each half second of output with the same half second of input.
        double worst = 0;
        juce::String each;
        for (int h = 4; h < 16; ++h)
        {
            const auto from = (int) (rate * h / 2), to = (int) (rate * (h + 1) / 2);
            const auto d = loudnessDb (out.main, from, to, rate) - loudnessDb (long_in, from, to, rate);
            worst = std::max (worst, std::abs (d));
            each << juce::String (d, 1) << " ";
        }
        check (worst < 1.0, "Level match while bars and Drive move: every half second within 1 dB (worst " + juce::String (worst, 2) + " dB; " + each.trim() + ")");
    }

    // A punchy, stop-start signal into a pushed amp: Level match's gain must hold steady.
    {
        Engine e;
        EngineParams p;
        p.level = { 0.4f, 0.9f, 0.3f };
        p.driveDb = 18.0f;
        p.ampVoice = 1;   // the crunch voice, which squeezes hard
        e.prepare (rate, 2, 2, p);

        const auto hits = stopStartHits (rate, 10);

        float lo = 1000, hi = -1000;
        const auto hitOut = run (e, hits, p, 512, false, [&] (int index, EngineParams&)
        {
            if (index * 512 > (int) rate * 5)   // after start-up: pumping is a wobble with the music
            {
                lo = std::min (lo, e.getLevelMatchDb());
                hi = std::max (hi, e.getLevelMatchDb());
            }
        });
        std::cout << "      hits: input " << loudnessDb (hits, (int) rate * 4, hits.size(), rate) << " dB, output "
                  << loudnessDb (hitOut.main, (int) rate * 4, hits.size(), rate) << " dB\n";
        // The 3 s measurements leave 1.5 to 1.8 dB of slow drift on this sound, depending on the
        // stretch looked at. Pumping is another size: 0.25 s measurements moved the gain 7 dB here.
        check (hi - lo < 2.0 && lo > -39.0f && hi < 23.0f, "Level match does not pump with stop-start hits into a pushed amp (its gain stays between "
                                   + juce::String (lo, 2) + " and " + juce::String (hi, 2) + " dB)");
    }

    // Input and Output move the result dB for dB; Solo drops it.
    {
        const auto levelWith = [&] (auto edit)
        {
            Engine e;
            EngineParams p;
            edit (p);
            e.prepare (rate, 2, 2, p);
            const auto out = run (e, in, p);
            return loudnessDb (out.main, tailFrom, in.size(), rate);
        };

        const auto base = levelWith ([] (EngineParams&) {});
        const auto inputUp = levelWith ([] (EngineParams& p) { p.inputDb = 6.0f; });
        const auto outputDown = levelWith ([] (EngineParams& p) { p.outputDb = -6.0f; });
        const auto soloAmp = levelWith ([] (EngineParams& p) { p.solo[1] = true; });

        check (std::abs ((inputUp - base) - 6.0) < 0.5, "Input +6 dB raises the output 6 dB (" + juce::String (inputUp - base, 2) + ")");
        check (std::abs ((outputDown - base) + 6.0) < 0.1, "Output -6 dB lowers the output 6 dB (" + juce::String (outputDown - base, 2) + ")");
        check (soloAmp < base - 0.5, "Solo on the amp drops the level, Level match holds still (" + juce::String (soloAmp - base, 2) + " dB)");
    }
}

// A sudden or hand-speed change, compared window by window with a run that had the final
// settings from the start. Any difference is Level match lagging or overshooting.
void testLevelMatchSteps (double rate)
{
    const auto in = pinkNoise ((int) rate * 8, -20.0f, 21);
    const auto changeAt = (int) rate * 5;
    const auto window = (int) (0.025 * rate);

    struct Step { const char* name; int voice; float driveFrom, driveTo; float ampFrom, ampTo; double rampSeconds; double tolerance; };
    const Step steps[] {
        // "About 1 dB" (the PRD): 1.5 dB by hand. A sudden 24 dB jump gets 2 dB for its first
        // moments, as the room still rings with the old sound. Before the level curve, these missed by up to 10 dB.
        { "crunch, Drive 0 to +24 at once",    1,  0.0f, 24.0f, 0.6f, 0.6f, 0.0, 2.0 },
        { "crunch, Drive +24 to 0 at once",    1, 24.0f,  0.0f, 0.6f, 0.6f, 0.0, 2.0 },
        { "crunch, Drive 0 to +24 by hand",    1,  0.0f, 24.0f, 0.6f, 0.6f, 0.5, 1.5 },
        { "crunch, Drive +24 to 0 by hand",    1, 24.0f,  0.0f, 0.6f, 0.6f, 0.5, 1.5 },
        { "clean, Drive 0 to +24 at once",     0,  0.0f, 24.0f, 0.6f, 0.6f, 0.0, 2.0 },
        { "clean, Drive +24 to 0 at once",     0, 24.0f,  0.0f, 0.6f, 0.6f, 0.0, 2.0 },
        { "clean, Drive +24 to 0 by hand",     0, 24.0f,  0.0f, 0.6f, 0.6f, 0.5, 1.5 },
        { "Amp bar 20% to 100% at once",       0,  0.0f,  0.0f, 0.2f, 1.0f, 0.0, 1.0 },
    };

    for (const auto& st : steps)
    {
        const auto settings = [&] (float drive, float ampBar)
        {
            EngineParams p;
            p.ampVoice = st.voice;
            p.driveDb = drive;
            p.level = { 0.7f, ampBar, 0.35f };
            return p;
        };

        Engine settledEngine;
        const auto finalParams = settings (st.driveTo, st.ampTo);
        settledEngine.prepare (rate, 2, 2, finalParams);
        const auto settled = run (settledEngine, in, finalParams);

        Engine e;
        const auto startParams = settings (st.driveFrom, st.ampFrom);
        e.prepare (rate, 2, 2, startParams);
        const auto stepped = run (e, in, startParams, 256, false, [&] (int index, EngineParams& q)
        {
            const auto t = (double) (index * 256 - changeAt) / rate;
            const auto m = t < 0 ? 0.0 : (st.rampSeconds <= 0 ? 1.0 : juce::jlimit (0.0, 1.0, t / st.rampSeconds));
            q.driveDb = (float) (st.driveFrom + m * (st.driveTo - st.driveFrom));
            q.level[1] = (float) (st.ampFrom + m * (st.ampTo - st.ampFrom));
        });

        const auto settleEnd = changeAt + (int) ((st.rampSeconds + 2.5) * rate);
        double worst = 0;
        double worstAt = 0;
        for (int from = changeAt + (int) (st.rampSeconds * rate); from + window <= settleEnd; from += window)
        {
            const auto d = std::abs (rmsDb (stepped.main, from, from + window) - rmsDb (settled.main, from, from + window));
            if (d > worst) { worst = d; worstAt = (double) (from - changeAt) / rate; }
        }
        check (worst < st.tolerance, juce::String ("Level match, ") + st.name + ": every 25 ms within " + juce::String (st.tolerance, 1)
                                         + " dB of the settled sound (worst " + juce::String (worst, 2) + " dB, "
                                         + juce::String (worstAt, 3) + " s after the change)");
    }
}

// A change that Level match cannot calculate (a Tone, a Cab, a Filter, the room's Size, a setting
// inside the user's own plugin). The level must be right again after about a second of sound.
// With only the slow measurements it took 4 to 8 seconds, and Michael heard that (2026-12-04).
void testLevelMatchCatchUp (double rate)
{
    const int block = 256;
    const auto at = [&] (double seconds) { return (int) (seconds * rate) / block; };   // the block that holds this time
    const auto pace = [&] { std::this_thread::sleep_for (std::chrono::duration<double> ((double) block / rate)); };
    // How many seconds of sound Level match's measurements hold: 3 when settled, and they start
    // again from nothing at a change it catches up with.
    const auto settledSpan = [] (float seconds) { return std::abs (seconds - splitmix::LevelMatch::timeConstantSeconds) < 0.01f; };
    const auto spanIs = [] (float seconds, double about) { return std::abs ((double) seconds - about) < 0.2; };

    // A run against a run that had the final settings from the start, in 50 ms windows. Both hear
    // the same sound through the same settings, so any difference is Level match's gain.
    struct Miss { double first = 0, rightAfter = 0; };
    const auto compare = [&] (const Signal& stepped, const Signal& settled, double changeSeconds, double untilSeconds)
    {
        Miss m;
        const auto window = (int) (0.05 * rate);
        const auto changeAt = (int) (changeSeconds * rate);
        for (int from = changeAt; from + window <= (int) (untilSeconds * rate); from += window)
        {
            const auto d = std::abs (rmsDb (stepped, from, from + window) - rmsDb (settled, from, from + window));
            const auto t = (double) (from - changeAt) / rate;
            if (t < 0.3) m.first = std::max (m.first, d);            // how wrong the old gain is for the new sound
            if (d >= 1.0) m.rightAfter = t + 0.05;                  // the end of the last window that is 1 dB off
        }
        return m;
    };

    // Every run changes at 3.5 s: the measurements hold their full 3 s of sound by then.
    const double changeAt = 3.5, lookUntil = 7.0;
    const auto runSeconds = 7.3;

    // 1. The controls. `worker` marks the ones that need a new response from the background
    //    thread. The test waits for it at a DAW's speed (one block of time per block of sound),
    //    as long as it takes on this computer, and then measures from the moment it is taken in.
    //    The convolution's own thread then needs a moment more, so 0.3 s more run at that speed.
    {
        const auto in = pinkNoise ((int) (rate * runSeconds), -20.0f, 31);

        struct Case { const char* name; std::array<float, 3> level; bool worker; std::function<void (EngineParams&)> start, change; };
        const auto nothing = [] (EngineParams&) {};
        const Case cases[] {
            { "Amp Filter to +100 (low cut)",  { 0.2f, 1.0f, 0.1f }, false, nothing, [] (EngineParams& p) { p.ampFilter = 100.0f; } },
            { "Amp Filter to -100 (high cut)", { 0.2f, 1.0f, 0.1f }, false, nothing, [] (EngineParams& p) { p.ampFilter = -100.0f; } },
            { "Amp Tone to dark",              { 0.2f, 1.0f, 0.1f }, false, nothing, [] (EngineParams& p) { p.ampTone = -1.0f; } },
            { "Cab 2x12 to Off",               { 0.2f, 1.0f, 0.1f }, false, nothing, [] (EngineParams& p) { p.cab = 0; } },   // Off needs no response
            { "Cab Off to 4x12",               { 0.2f, 1.0f, 0.1f }, true,  [] (EngineParams& p) { p.cab = 0; }, [] (EngineParams& p) { p.cab = 3; } },
            { "another amp, Drive +12",        { 0.2f, 1.0f, 0.1f }, true,  [] (EngineParams& p) { p.driveDb = 12.0f; }, [] (EngineParams& p) { p.ampVoice = 3; } },
            { "Amp Pan to the right",          { 0.2f, 1.0f, 0.1f }, false, nothing, [] (EngineParams& p) { p.pan[1] = 1.0f; } },
            { "Room Size 20% to 100%",         { 0.1f, 0.1f, 1.0f }, true,  [] (EngineParams& p) { p.roomSize = 0.2f; }, [] (EngineParams& p) { p.roomSize = 1.0f; } },
            { "Room Size 100% to 20%",         { 0.1f, 0.1f, 1.0f }, true,  [] (EngineParams& p) { p.roomSize = 1.0f; }, [] (EngineParams& p) { p.roomSize = 0.2f; } },
            { "Room Stretch 100% to 200%",     { 0.1f, 0.1f, 1.0f }, true,  nothing, [] (EngineParams& p) { p.roomStretch = 2.0f; } },
            { "Room Filter to +100 (low cut)", { 0.1f, 0.1f, 1.0f }, false, nothing, [] (EngineParams& p) { p.roomFilter = 100.0f; } },
            { "another room",                  { 0.1f, 0.1f, 1.0f }, true,  nothing, [] (EngineParams& p) { p.roomVoice = 4; } },
            { "the room hears the clean sound", { 0.1f, 0.1f, 1.0f }, false, [] (EngineParams& p) { p.driveDb = 12.0f; }, [] (EngineParams& p) { p.roomSendClean = 1.0f; } },
        };

        for (const auto& c : cases)
        {
            EngineParams startParams;
            startParams.level = c.level;
            c.start (startParams);
            auto finalParams = startParams;
            c.change (finalParams);

            Engine settledEngine;
            settledEngine.prepare (rate, 2, 2, finalParams);
            const auto settled = run (settledEngine, in, finalParams, block, false, [] (int, EngineParams&) {});

            Engine e;
            e.prepare (rate, 2, 2, startParams);
            float before = 0, during = 0;
            int swapsBefore = 0;
            int from = c.worker ? -1 : at (changeAt);   // the block where the new sound starts
            const auto stepped = run (e, in, startParams, block, false, [&] (int index, EngineParams& q)
            {
                if (index == at (changeAt))
                {
                    before = e.getLevelMatchMeasuredSeconds();
                    swapsBefore = e.getSwapCount();
                    c.change (q);
                }
                if (c.worker && index > at (changeAt))
                {
                    if (from < 0 && e.getSwapCount() != swapsBefore)
                        from = index - 1;                    // the block before this one took the response in
                    if (from < 0 || index < from + at (0.3))
                        pace();
                }
                if (from >= 0 && index == from + at (0.5))
                    during = e.getLevelMatchMeasuredSeconds();
            });
            const auto after = e.getLevelMatchMeasuredSeconds();
            const auto fromSeconds = (double) juce::jmax (0, from) * block / rate;

            const auto m = compare (stepped.main, settled.main, fromSeconds, lookUntil);
            check (from >= 0 && fromSeconds < changeAt + 1.0 && m.rightAfter <= 1.0,
                   juce::String ("Level match catches up, ") + c.name + ": within 1 dB after " + juce::String (m.rightAfter, 2)
                       + " s (the old gain was " + juce::String (m.first, 1) + " dB off"
                       + (c.worker ? ", the response came " + juce::String (fromSeconds - changeAt, 2) + " s after the control moved)" : juce::String (")")));
            check (settledSpan (before) && spanIs (during, 0.5) && settledSpan (after),
                   juce::String ("  its measurements hold 3 s of sound, start again at the change, and hold 3 s at the end (")
                       + juce::String (before, 2) + ", " + juce::String (during, 2) + " after 0.5 s, " + juce::String (after, 2) + " s)");
        }
    }

    // 2. A setting inside the user's own plugin: the processor tells the engine with `soundStamp`.
    //    Without it Level match must not hurry: a fast move with no reason is pumping.
    {
        const auto in = pinkNoise ((int) (rate * runSeconds), -20.0f, 33);
        const auto pluginRun = [&] (float gainFrom, float gainTo, bool told)
        {
            GainPlugin plugin;
            plugin.gain = gainFrom;
            Engine e;
            e.setExternal (splitmix::amp, &plugin);
            EngineParams p;
            p.level = { 0.2f, 1.0f, 0.1f };
            p.ampSource = splitmix::Source::plugin;
            e.prepare (rate, 2, 2, p);
            return run (e, in, p, block, false, [&] (int index, EngineParams& q)
            {
                if (index == at (changeAt))
                {
                    plugin.gain = gainTo;
                    if (told) ++q.soundStamp;
                }
            });
        };

        for (const auto to : { 0.25f, 4.0f })
        {
            const auto settled = pluginRun (to, to, false);
            const auto told = compare (pluginRun (1.0f, to, true).main, settled.main, changeAt, lookUntil);
            const auto notTold = compare (pluginRun (1.0f, to, false).main, settled.main, changeAt, lookUntil);
            const auto name = juce::String (to < 1.0f ? "12 dB down" : "12 dB up");
            check (told.rightAfter <= 1.25, "Level match catches up, the user's amp plugin " + name + ": within 1 dB after "
                                                + juce::String (told.rightAfter, 2) + " s (the old gain was " + juce::String (told.first, 1) + " dB off)");
            check (notTold.rightAfter > 3.0, "  the same change with no word from the processor is followed slowly (still 1 dB off after "
                                                 + juce::String (notTold.rightAfter, 2) + " s, where this test stops looking)");
        }
    }

    // 3. Its gain glides: no step where a block starts, also when one block moves it by decibels.
    //    A held low note shows a step as a jump in its curve (its second difference).
    {
        const int bigBlock = 1024;
        Signal note ((int) (rate * 5.0));
        for (int i = 0; i < note.size(); ++i)
            note.l[(size_t) i] = note.r[(size_t) i] = 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * 100.0 * i / rate);

        GainPlugin plugin;
        Engine e;
        e.setExternal (splitmix::amp, &plugin);
        EngineParams p;
        p.level = { 0.0f, 1.0f, 0.0f };
        p.ampSource = splitmix::Source::plugin;
        p.roomOn = false;
        e.prepare (rate, 2, 2, p);
        const auto changeBlock = (int) (changeAt * rate) / bigBlock;
        float gainBefore = 0, gainSoonAfter = 0;
        const auto out = run (e, note, p, bigBlock, false, [&] (int index, EngineParams& q)
        {
            if (index == changeBlock) { gainBefore = e.getLevelMatchDb(); plugin.gain = 4.0f; ++q.soundStamp; }
            if (index == changeBlock + 4) gainSoonAfter = e.getLevelMatchDb();
        });

        // Skip the block of the change (the plugin's own jump is in it) and look at the catch-up.
        double worst = 0, smooth = 0;
        const auto curve = [&] (int i) { return std::abs ((double) out.main.l[(size_t) i] - 2.0 * out.main.l[(size_t) (i - 1)] + out.main.l[(size_t) (i - 2)]); };
        for (int i = (changeBlock + 2) * bigBlock; i < (int) ((changeAt + 1.0) * rate); ++i)
            worst = std::max (worst, curve (i));
        for (int i = (int) (rate * 2.0); i < (int) (rate * 3.0); ++i)
            smooth = std::max (smooth, curve (i));
        check (gainSoonAfter < gainBefore - 3.0f && worst < 3.0 * smooth,
               "Level match's gain glides in a catch-up: it moved " + juce::String (gainBefore - gainSoonAfter, 1) + " dB in four blocks of 1024, and a held note's curve bends "
                   + juce::String (worst / juce::jmax (1.0e-12, smooth), 2) + " times as much as with a still gain (a 1 dB step would be about 100 times)");
    }

    // 4. A change made in silence is caught up with when the sound comes back.
    {
        const double silenceFrom = 3.5, soundAgain = 5.0;
        auto in = pinkNoise ((int) (rate * 8.8), -20.0f, 35);
        for (int i = (int) (rate * silenceFrom); i < (int) (rate * soundAgain); ++i)
            in.l[(size_t) i] = in.r[(size_t) i] = 0.0f;

        EngineParams startParams;
        startParams.level = { 0.2f, 1.0f, 0.1f };
        auto finalParams = startParams;
        finalParams.ampFilter = 100.0f;

        Engine settledEngine;
        settledEngine.prepare (rate, 2, 2, finalParams);
        const auto settled = run (settledEngine, in, finalParams, block, false, [] (int, EngineParams&) {});

        Engine e;
        e.prepare (rate, 2, 2, startParams);
        float during = 0;
        const auto stepped = run (e, in, startParams, block, false, [&] (int index, EngineParams& q)
        {
            if (index == at (4.25)) q.ampFilter = 100.0f;
            if (index == at (soundAgain + 0.5)) during = e.getLevelMatchMeasuredSeconds();
        });

        const auto m = compare (stepped.main, settled.main, soundAgain, 8.5);
        check (m.rightAfter <= 1.0 && spanIs (during, 0.5), "Level match catches up with a change made in silence: within 1 dB "
                                                              + juce::String (m.rightAfter, 2) + " s after the sound comes back (the old gain was "
                                                              + juce::String (m.first, 1) + " dB off)");
    }

    // 5. A control that never rests (an LFO on the Filter) is a part of the sound. After 4 s
    //    Level match stops the chase, and it catches up once when the control has rested.
    {
        const double lfoFrom = 3.5, lfoUntil = 9.5;
        const auto in = pinkNoise ((int) (rate * 14.0), -20.0f, 37);
        Engine e;
        EngineParams p;
        p.level = { 0.2f, 1.0f, 0.1f };
        e.prepare (rate, 2, 2, p);

        const double looks[] { lfoFrom + 0.5, lfoFrom + 4.5, lfoFrom + 5.9, lfoUntil + 0.7, lfoUntil + 1.5 };
        float seen[5] {};
        float loChase = 1000, hiChase = -1000, loAfter = 1000, hiAfter = -1000;
        run (e, in, p, block, false, [&] (int index, EngineParams& q)
        {
            const auto t = (double) index * block / rate;
            if (t >= lfoFrom && t < lfoUntil)
                q.ampFilter = (float) (60.0 * std::sin (juce::MathConstants<double>::twoPi * (t - lfoFrom)));
            for (size_t k = 0; k < 5; ++k)
                if (index == at (looks[k]))
                    seen[k] = e.getLevelMatchMeasuredSeconds();
            const auto g = e.getLevelMatchDb();
            if (t > lfoFrom + 1.0 && t < lfoFrom + 4.0)   { loChase = std::min (loChase, g); hiChase = std::max (hiChase, g); }
            if (t > lfoFrom + 5.0 && t < lfoUntil)        { loAfter = std::min (loAfter, g); hiAfter = std::max (hiAfter, g); }
        });
        const auto atEnd = e.getLevelMatchMeasuredSeconds();

        check (seen[0] < 0.05f && spanIs (seen[1], 0.5) && spanIs (seen[2], 1.9), "Level match chases an LFO on the Filter for 4 s only (its measurements hold "
                   + juce::String (seen[0], 2) + " s of sound 0.5 s into the LFO, " + juce::String (seen[1], 2) + " s at 4.5 s, " + juce::String (seen[2], 2) + " s at 5.9 s)");
        check (hiAfter - loAfter < 0.5f * (hiChase - loChase), "  after that its gain moves less than half as much with the LFO (" + juce::String (hiAfter - loAfter, 2)
                                                                   + " dB against " + juce::String (hiChase - loChase, 2) + " dB)");
        check (spanIs (seen[3], 2.7) && spanIs (seen[4], 0.5) && settledSpan (atEnd), "  when the LFO stops it catches up once, a second later (its measurements hold "
                   + juce::String (seen[3], 2) + " s 0.7 s after the stop, " + juce::String (seen[4], 2) + " s after 1.5 s, " + juce::String (atEnd, 2) + " s at the end)");
    }

    // 6. The price: a catch-up with punchy, stop-start sound in a pushed amp. Here the gain moves
    //    with the hits for a moment. It must stay small, also when nothing changed in the sound.
    //    (A first design, measurements that only moved faster for a second, 0.3 s in place of
    //    3 s, moved it 5 dB here and needed longer to be right.)
    {
        const auto hits = stopStartHits (rate, 12);
        const auto gainRange = [&] (bool falseAlarm)
        {
            Engine e;
            EngineParams p;
            p.level = { 0.4f, 0.9f, 0.3f };
            p.driveDb = 18.0f;
            p.ampVoice = 1;
            e.prepare (rate, 2, 2, p);
            float lo = 1000, hi = -1000;
            run (e, hits, p, block, false, [&] (int index, EngineParams& q)
            {
                if (falseAlarm && index == at (6.0)) ++q.soundStamp;
                if (index > at (6.0)) { lo = std::min (lo, e.getLevelMatchDb()); hi = std::max (hi, e.getLevelMatchDb()); }
            });
            return hi - lo;
        };

        const auto calm = gainRange (false);
        const auto alarmed = gainRange (true);
        check (alarmed < 4.5f, "a catch-up with nothing to catch, on stop-start hits in a pushed amp, moves the gain " + juce::String (alarmed, 2)
                                   + " dB (" + juce::String (calm, 2) + " dB with no catch-up)");
    }
}

void testMuteSoloAndPanels()
{
    const double rate = 48000.0;
    const auto in = pinkNoise ((int) rate, -20.0f);
    const auto tail = (int) (0.5 * rate);

    const auto extras = [&] (auto edit)
    {
        Engine e;
        EngineParams p;
        p.levelMatch = false;
        edit (p);
        e.prepare (rate, 2, 2, p);
        auto r = run (e, in, p, 512, true);
        return std::array<double, 3> { rmsDb (r.extra[0], tail, in.size()), rmsDb (r.extra[1], tail, in.size()), rmsDb (r.extra[2], tail, in.size()) };
    };

    const auto silent = [] (double db) { return db < -120.0; };

    auto x = extras ([] (EngineParams& p) { p.mute[1] = true; });
    check (silent (x[1]) && ! silent (x[2]), "Mute on the amp silences it, and the room still hears the amp");

    x = extras ([] (EngineParams& p) { p.solo[2] = true; });
    check (silent (x[0]) && silent (x[1]) && ! silent (x[2]), "Solo on the room: only the room plays");

    x = extras ([] (EngineParams& p) { p.solo[0] = true; p.solo[2] = true; });
    check (! silent (x[0]) && silent (x[1]) && ! silent (x[2]), "Two solos: both soloed layers play");

    x = extras ([] (EngineParams& p) { p.solo[0] = true; p.mute[0] = true; });
    check (silent (x[0]), "Mute wins over Solo");

    x = extras ([] (EngineParams& p) { p.ampOn = false; });
    check (silent (x[1]) && silent (x[2]), "Amp off with Clean send at 0%: both amp and room are silent");

    x = extras ([] (EngineParams& p) { p.ampOn = false; p.roomSendClean = 1.0f; });
    check (silent (x[1]) && ! silent (x[2]), "Amp off with Clean send at 100%: amp is silent and room hears clean");

    x = extras ([] (EngineParams& p) { p.roomOn = false; });
    check (silent (x[2]) && ! silent (x[1]), "Room off: the room is silent");
}

void testExtrasSumToMain()
{
    const double rate = 48000.0;
    Engine e;
    EngineParams p;
    p.pan = { -0.5f, 0.3f, 0.0f };
    p.width = { 1.0f, 1.2f, 0.4f };
    p.ampStereo = true;
    e.prepare (rate, 2, 2, p);
    const auto in = pinkNoise ((int) rate, -20.0f);
    const auto r = run (e, in, p, 512, true);

    float worst = 0;
    for (int i = 0; i < in.size(); ++i)
    {
        const auto l = r.extra[0].l[(size_t) i] + r.extra[1].l[(size_t) i] + r.extra[2].l[(size_t) i];
        const auto rr = r.extra[0].r[(size_t) i] + r.extra[1].r[(size_t) i] + r.extra[2].r[(size_t) i];
        worst = std::max ({ worst, std::abs (l - r.main.l[(size_t) i]), std::abs (rr - r.main.r[(size_t) i]) });
    }
    check (worst < 1.0e-5f, "the extra outputs add up to the main mix (worst error " + juce::String (worst) + ")");
}

void testMono()
{
    const double rate = 48000.0;
    Engine e;
    auto p = onlyClean();
    p.pan[0] = -1.0f;      // on a mono output Pan and Width do nothing
    p.width[0] = 0.3f;
    e.prepare (rate, 1, 1, p);
    auto in = pinkNoise ((int) rate, -18.0f);
    in.r = in.l;
    const auto out = run (e, in, p, 512, false, [] (int, EngineParams&) {}, 1);

    float worst = 0;
    for (int i = (int) (0.1 * rate); i < in.size(); ++i)
        worst = std::max (worst, std::abs (out.main.l[(size_t) i] - in.l[(size_t) i]));
    check (worst < 1.0e-5f, "mono in, mono out: Clean alone is the input, and Pan and Width do nothing (worst error " + juce::String (worst) + ")");
}

void testStateNumbers()
{
    double v = 0;
    check (splitmix::parseStateNumber ("0.7", v) && std::abs (v - 0.7) < 1e-12, "a saved \"0.7\" reads as 0.7");
    check (splitmix::parseStateNumber ("0,7", v) && std::abs (v - 0.7) < 1e-12, "a saved \"0,7\" reads as 0.7");
    check (splitmix::parseStateNumber ("-3,25", v) && std::abs (v + 3.25) < 1e-12, "a saved \"-3,25\" reads as -3.25");
    check (splitmix::parseStateNumber ("9,999e-7", v) && std::abs (v - 9.999e-7) < 1e-15, "a saved \"9,999e-7\" reads right");
    check (! splitmix::parseStateNumber ("abc", v) && ! splitmix::parseStateNumber ("1.2,3", v)
               && ! splitmix::parseStateNumber ("nan", v) && ! splitmix::parseStateNumber ("", v),
           "text that is not a plain number is refused");

    juce::ValueTree tree ("SplitMix");
    juce::ValueTree a ("PARAM"); a.setProperty ("id", "clean_level", nullptr); a.setProperty ("value", "70,5", nullptr);
    juce::ValueTree b ("PARAM"); b.setProperty ("id", "amp_level", nullptr); b.setProperty ("value", "oops", nullptr);
    tree.appendChild (a, nullptr);
    tree.appendChild (b, nullptr);
    splitmix::cleanStateNumbers (tree);
    check ((double) tree.getChild (0).getProperty ("value") == 70.5 && ! tree.getChild (1).hasProperty ("value"),
           "a saved state with a decimal comma loads, and a broken value falls back to its default");
}

// Odd sample rates (a validator tries 1 kHz to 768 kHz): the output must stay finite.
void testOddRates()
{
    for (auto rate : { 1234.57, 8000.0, 22050.0, 192000.0, 384000.0 })
    {
        Engine e;
        EngineParams p;
        p.ampFilter = 80.0f;
        p.roomFilter = -80.0f;
        e.prepare (rate, 2, 2, p);
        const auto in = pinkNoise (juce::jmax (4096, (int) (rate * 0.5)), -12.0f);
        const auto out = run (e, in, p, 333);
        bool finite = true;
        for (int i = 0; i < in.size(); ++i)
            finite = finite && std::isfinite (out.main.l[(size_t) i]) && std::isfinite (out.main.r[(size_t) i]);
        check (finite, "the output stays finite at " + juce::String (rate) + " Hz");
    }
}

void testNoAllocationWhilePlaying()
{
    for (auto rate : { 48000.0, 44100.0 })
    {
        Engine e;
        EngineParams p;
        e.prepare (rate, 2, 2, p);
        const auto in = pinkNoise ((int) (rate * 3), -18.0f);

        Render r { Signal (in.size()) };
        for (auto& x : r.extra) x = Signal (in.size());

        allocationsWhilePlaying = 0;
        const int block = 256;
        for (int pos = 0, index = 0; pos + block <= in.size(); pos += block, ++index)
        {
            // Change everything that could make the engine load or build something.
            p.ampVoice = (index / 40) % 6;
            p.roomVoice = (index / 50) % 6;
            p.roomSize = (float) ((index % 30) / 30.0);
            p.cab = (index / 35) % 5;
            p.ampStereo = (index / 45) % 2 == 1;
            p.ampFlip = (index / 20) % 2 == 1;
            p.bypass = (index / 70) % 3 == 2;
            p.ampOn = (index / 90) % 4 != 3;
            p.ampFilter = (float) ((index % 50) * 4 - 100);
            p.roomFilter = -p.ampFilter;
            p.soundStamp = (unsigned int) (index / 25);

            const float* ins[] { in.l.data() + pos, in.r.data() + pos };
            float* outs[] { r.main.l.data() + pos, r.main.r.data() + pos };
            float* ex[3][2];
            std::array<float* const*, 3> extra {};
            for (int k = 0; k < 3; ++k)
            {
                ex[k][0] = r.extra[(size_t) k].l.data() + pos;
                ex[k][1] = r.extra[(size_t) k].r.data() + pos;
                extra[(size_t) k] = ex[k];
            }

            countingAllocations = true;
            e.process (ins, outs, extra, block, p);
            countingAllocations = false;

            // Give the worker time to deliver new impulse responses, as a real audio callback would.
            std::this_thread::sleep_for (std::chrono::milliseconds (2));
        }

        check (allocationsWhilePlaying.load() == 0, "no memory taken while sound plays, with every setting changing, at "
                                                       + juce::String (rate) + " Hz (" + juce::String (allocationsWhilePlaying.load()) + " allocations)");

        bool finite = true;
        for (auto v : r.main.l) finite = finite && std::isfinite (v);
        check (finite, "the output stays finite while every setting changes");
    }
}
//==============================================================================
// Phase 3b: the Filter.

// The level of a band of a signal: low (below `hz`) or high (above it), through a steep pair of filters.
double bandDb (const Signal& s, double rate, float hz, bool low, int from)
{
    using Coefs = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto c = low ? Coefs::makeLowPass (rate, hz, 0.707f) : Coefs::makeHighPass (rate, hz, 0.707f);
    std::array<splitmix::dsp::Biquad, 4> f;
    for (auto& b : f) b.setCoefficients (c);
    double p = 0;
    for (int i = 0; i < s.size(); ++i)
    {
        auto l = s.l[(size_t) i], r = s.r[(size_t) i];
        l = f[1].processSample (f[0].processSample (l));
        r = f[3].processSample (f[2].processSample (r));
        if (i >= from) p += 0.5 * ((double) l * l + (double) r * r);
    }
    return 10.0 * std::log10 (p / (s.size() - from) + 1.0e-30);
}

// The Filter knob's mapping: the middle is flat, up is a low cut, down is a high cut.
void testFilterMap()
{
    using namespace splitmix::filter;
    check (side (0.0f) == 0 && side (3.9f) == 0 && side (-3.9f) == 0, "the middle of the Filter (within 4 of 0) is flat");
    check (std::abs (lowCutHz (100.0f) - 500.0f) < 0.5f && std::abs (lowCutHz (4.0f) - 20.0f) < 0.5f, "up runs the low cut from 20 to 500 Hz");
    check (std::abs (highCutHz (-100.0f) - 1000.0f) < 1.0f && std::abs (highCutHz (-4.0f) - 20000.0f) < 1.0f, "down runs the high cut from 20 kHz to 1 kHz");
    check (std::abs (fromLowCutHz (lowCutHz (57.0f)) - 57.0f) < 0.01f && std::abs (fromHighCutHz (highCutHz (-31.0f)) + 31.0f) < 0.01f,
           "a frequency typed into a DAW goes back to the same knob setting");
}

// One layer alone through the engine, with its Filter at `knob`.
Render filtered (int layer, float knob, const Signal& in, double rate)
{
    Engine e;
    EngineParams p;
    p.level = { 0.0f, 0.0f, 0.0f };
    p.level[(size_t) layer] = 1.0f;
    p.levelMatch = false;
    (layer == splitmix::amp ? p.ampFilter : p.roomFilter) = knob;
    e.prepare (rate, 2, 2, p);
    return run (e, in, p);
}

void testFilter (double rate)
{
    const auto in = pinkNoise ((int) (rate * 3), -18.0f);
    const int from = (int) (rate * 1.0);
    const juce::String at = " (" + juce::String (rate) + " Hz)";

    for (auto layer : { (int) splitmix::amp, (int) splitmix::room })
    {
        const juce::String name = layer == splitmix::amp ? "Amp" : "Room";
        const auto flat = filtered (layer, 0.0f, in, rate);
        const auto nearlyFlat = filtered (layer, 3.0f, in, rate);
        const auto lowCut = filtered (layer, 100.0f, in, rate);
        const auto highCut = filtered (layer, -100.0f, in, rate);

        bool same = true;
        for (int i = 0; i < in.size(); ++i)
            same = same && juce::exactlyEqual (flat.main.l[(size_t) i], nearlyFlat.main.l[(size_t) i])
                        && juce::exactlyEqual (flat.main.r[(size_t) i], nearlyFlat.main.r[(size_t) i]);
        check (same, name + " Filter near the middle changes nothing at all" + at);

        const auto lowDrop = bandDb (flat.main, rate, 120.0f, true, from) - bandDb (lowCut.main, rate, 120.0f, true, from);
        const auto highKeep = bandDb (flat.main, rate, 4000.0f, false, from) - bandDb (lowCut.main, rate, 4000.0f, false, from);
        check (lowDrop > 10.0 && std::abs (highKeep) < 1.5, name + " Filter up cuts the lows by " + juce::String (lowDrop, 1)
               + " dB and leaves the highs (" + juce::String (highKeep, 2) + " dB)" + at);

        const auto highDrop = bandDb (flat.main, rate, 6000.0f, false, from) - bandDb (highCut.main, rate, 6000.0f, false, from);
        const auto lowKeep = bandDb (flat.main, rate, 120.0f, true, from) - bandDb (highCut.main, rate, 120.0f, true, from);
        check (highDrop > 15.0 && std::abs (lowKeep) < 1.5, name + " Filter down cuts the highs by " + juce::String (highDrop, 1)
               + " dB and leaves the lows (" + juce::String (lowKeep, 2) + " dB)" + at);
    }
}

// The cut glides and mixes in and out: a sweep through the middle and back never clicks.
void testFilterNoClick()
{
    const double rate = 48000.0;
    splitmix::dsp::CutFilter low, high;
    low.prepare (rate, 1, splitmix::dsp::CutFilter::Type::lowCut);
    high.prepare (rate, 1, splitmix::dsp::CutFilter::Type::highCut);

    const int n = (int) rate * 4, block = 64;
    juce::AudioBuffer<float> buf (1, block);
    float last = 0.0f, worstJump = 0.0f, inputJump = 0.0f, prevIn = 0.0f;
    for (int pos = 0; pos < n; pos += block)
    {
        // The knob swings from full high cut to full low cut and back, twice, in steps of one block.
        const auto t = (float) pos / (float) n;
        const auto knob = 100.0f * std::sin (t * 4.0f * juce::MathConstants<float>::pi);
        for (int i = 0; i < block; ++i)
        {
            const auto x = 0.25f * std::sin (2.0f * juce::MathConstants<float>::pi * 300.0f * (float) (pos + i) / (float) rate);
            inputJump = std::max (inputJump, std::abs (x - prevIn));
            prevIn = x;
            buf.setSample (0, i, x);
        }
        low.process (buf, 1, block, splitmix::filter::lowCutHz (knob), splitmix::filter::side (knob) > 0);
        high.process (buf, 1, block, splitmix::filter::highCutHz (knob), splitmix::filter::side (knob) < 0);
        for (int i = 0; i < block; ++i)
        {
            const auto y = buf.getSample (0, i);
            if (pos + i > 0) worstJump = std::max (worstJump, std::abs (y - last));
            last = y;
        }
    }
    check (worstJump < 1.5f * inputJump, "the Filter swept through the middle and back never clicks (largest step "
                                         + juce::String (worstJump, 4) + ", the sine's own " + juce::String (inputJump, 4) + ")");
}

// The levels for the bars, and the feed of the display.
void testLayerPeaksAndScope()
{
    const double rate = 48000.0;
    Engine e;
    EngineParams p;
    e.prepare (rate, 2, 2, p);
    const auto in = pinkNoise ((int) rate, -18.0f);
    const auto out = run (e, in, p);

    const auto peaks = e.takeLayerPeaks();
    check (peaks[0][0] > 0.01f && peaks[0][1] > 0.01f && peaks[1][0] > 0.001f && peaks[1][1] > 0.001f && peaks[2][0] > 0.0001f && peaks[2][1] > 0.0001f,
           "each layer reports its level in the mix, left and right, for its bar's meter ("
           + juce::String (peaks[0][0], 3) + ", " + juce::String (peaks[1][0], 3) + ", " + juce::String (peaks[2][0], 4) + ")");
    const auto again = e.takeLayerPeaks();
    bool allZero = true;
    for (const auto& layer : again)
        allZero = allZero && juce::exactlyEqual (layer[0], 0.0f) && juce::exactlyEqual (layer[1], 0.0f);
    check (allZero, "a layer's level starts again from 0 once it is taken");

    const int count = 1024;
    std::array<std::vector<float>, Engine::scopeLines> lines;
    std::array<float*, Engine::scopeLines> dest {};
    for (int k = 0; k < Engine::scopeLines; ++k) { lines[(size_t) k].assign ((size_t) count, 0.0f); dest[(size_t) k] = lines[(size_t) k].data(); }
    const auto written = e.readScope (dest, count);
    check (written == (juce::uint32) in.size(), "the display knows how many samples were written (" + juce::String ((int) written) + ")");

    float worstOut = 0.0f, worstSum = 0.0f;
    for (int i = 0; i < count; ++i)
    {
        const auto at = (size_t) (in.size() - count + i);
        const auto mono = 0.5f * (out.main.l[at] + out.main.r[at]);
        worstOut = std::max (worstOut, std::abs (lines[3][(size_t) i] - mono));
        worstSum = std::max (worstSum, std::abs (lines[0][(size_t) i] + lines[1][(size_t) i] + lines[2][(size_t) i] - lines[3][(size_t) i]));
    }
    check (worstOut < 1.0e-6f, "the display's output line is the sound that goes out, in mono");
    check (worstSum < 1.0e-4f, "the three layers on the display add up to the output (" + juce::String (worstSum, 7) + ")");

    // Switched off, the amp's level falls to nothing.
    p.ampOn = false;
    run (e, pinkNoise ((int) (rate * 0.2), -18.0f, 3), p);
    e.takeLayerPeaks();
    run (e, pinkNoise ((int) (rate * 0.1), -18.0f, 4), p);
    check (juce::exactlyEqual (e.takeLayerPeaks()[1][0], 0.0f), "a switched-off amp shows no level on its bar");

    // A bar's meter shows its layer as it is heard in the mix: after its bar, Mute, Solo, Level
    // match and Output, on the scale of the Out meter.
    {
        Engine c;
        auto q = onlyClean();
        q.outputDb = -6.0f;
        c.prepare (rate, 2, 2, q);
        run (c, pinkNoise ((int) (rate * 0.3), -18.0f, 5), q);
        c.takeLayerPeaks();
        c.takePeaks (true);
        run (c, pinkNoise ((int) (rate * 0.3), -18.0f, 6), q);
        const auto layer = c.takeLayerPeaks();
        const auto outPeaks = c.takePeaks (true);
        check (std::abs (layer[0][0] - outPeaks[0]) < 1.0e-6f && std::abs (layer[0][1] - outPeaks[1]) < 1.0e-6f && juce::exactlyEqual (layer[1][0], 0.0f),
               "with only Clean in the mix, the Clean bar's meter reads what the Out meter reads, left and right ("
               + juce::String (layer[0][0], 4) + " and " + juce::String (outPeaks[0], 4) + ")");

        q.level[0] = 0.5f;
        run (c, pinkNoise ((int) (rate * 0.2), -18.0f, 7), q);
        c.takeLayerPeaks();
        const auto sameNoise = pinkNoise ((int) (rate * 0.3), -18.0f, 6);
        run (c, sameNoise, q);
        const auto half = c.takeLayerPeaks();
        check (std::abs (half[0][0] - 0.5f * layer[0][0]) < 0.02f * layer[0][0], "a bar at 50% halves its meter's level: " + juce::String (half[0][0] / layer[0][0], 3));

        q.mute[0] = true;
        run (c, pinkNoise ((int) (rate * 0.2), -18.0f, 8), q);
        c.takeLayerPeaks();
        run (c, pinkNoise ((int) (rate * 0.1), -18.0f, 9), q);
        check (juce::exactlyEqual (c.takeLayerPeaks()[0][0], 0.0f), "a muted layer shows no level on its bar");

        q.mute[0] = false;
        q.bypass = true;
        run (c, pinkNoise ((int) (rate * 0.2), -18.0f, 10), q);
        c.takeLayerPeaks();
        run (c, pinkNoise ((int) (rate * 0.1), -18.0f, 11), q);
        const auto bypassed = c.takeLayerPeaks();
        check (juce::exactlyEqual (bypassed[0][0], 0.0f) && juce::exactlyEqual (bypassed[0][1], 0.0f), "while bypassed, no bar shows a level");
    }
    {
        // A mono output: one column, so both values are the same.
        Engine m;
        EngineParams q;
        m.prepare (rate, 1, 1, q);
        run (m, pinkNoise ((int) (rate * 0.3), -18.0f, 12), q, 512, false, [] (int, EngineParams&) {}, 1);
        const auto mono = m.takeLayerPeaks();
        check (mono[0][0] > 0.01f && juce::exactlyEqual (mono[0][0], mono[0][1]) && juce::exactlyEqual (mono[1][0], mono[1][1]),
               "with a mono output a layer reports one level for both columns");

        // That level is the layer's share of the mono sum: with only Room in the mix, what goes out.
        EngineParams onlyRoom;
        onlyRoom.level = { 0.0f, 0.0f, 1.0f };
        onlyRoom.levelMatch = false;
        run (m, pinkNoise ((int) (rate * 0.3), -18.0f, 13), onlyRoom, 512, false, [] (int, EngineParams&) {}, 1);
        m.takeLayerPeaks();
        m.takePeaks (true);
        run (m, pinkNoise ((int) (rate * 0.3), -18.0f, 14), onlyRoom, 512, false, [] (int, EngineParams&) {}, 1);
        const auto room = m.takeLayerPeaks();
        const auto outPeaks = m.takePeaks (true);
        check (room[2][0] > 0.001f && std::abs (room[2][0] - outPeaks[0]) < 1.0e-6f,
               "and that level is the layer's share of the mono sound that goes out (" + juce::String (room[2][0], 4) + " and " + juce::String (outPeaks[0], 4) + ")");
    }
}

// Room stretch: 200% doubles the ring and lowers it; 50% halves it; 12 s cap holds.
void testRoomStretch()
{
    const double rate = 48000.0;
    auto makeEchoRoom = [&] (double seconds, double echoAt)
    {
        auto u = std::make_shared<splitmix::UserImpulse>();
        u->name = "echo.wav";
        u->ir.sampleRate = rate;
        u->ir.rt60Seconds = (float) seconds;
        u->ir.buffer.setSize (2, (int) (seconds * rate), false, true, false);
        const int tap = (int) (echoAt * rate);
        for (int ch = 0; ch < 2; ++ch)
        {
            u->ir.buffer.setSample (ch, 0, 0.25f);
            u->ir.buffer.setSample (ch, tap, 1.0f);
        }
        return u;
    };

    // 1. 12 s cap on shapeRoom: a 10 s IR stretched 2x is cut to 6 s of source.
    {
        const auto longRoom = makeEchoRoom (10.0, 0.5);
        const auto shaped = splitmix::RoomStage::shapeRoom (longRoom->ir, 1.0f, 2.0f);
        check (shaped.getNumSamples() <= (int) (6.0 * rate) + 16,
               "stretch 200% caps source length so stretched room stays within 12 s (" + juce::String (shaped.getNumSamples()) + " samples)");
    }

    // 2. Echo timing at 100%, 200% and 50%.
    const auto echoRoom = makeEchoRoom (1.0, 0.15);
    auto echoSample = [&] (float stretch)
    {
        Engine e;
        e.setUserRoom (echoRoom);
        EngineParams p;
        p.level = { 0.0f, 0.0f, 1.0f };
        p.ampOn = false;
        p.roomSendClean = 1.0f;
        p.roomSource = splitmix::Source::file;
        p.roomDistanceMs = 0.0f;
        p.roomSize = 1.0f;
        p.roomStretch = stretch;
        p.levelMatch = false;
        e.prepare (rate, 2, 2, p);

        Signal in (48000);
        in.l[1000] = 1.0f;
        in.r[1000] = 1.0f;
        const auto out = run (e, in, p);

        int peakAt = 1000;
        float best = 0.0f;
        for (int i = 1500; i < (int) out.main.l.size(); ++i)
        {
            const auto a = std::abs (out.main.l[(size_t) i]);
            if (a > best) { best = a; peakAt = i; }
        }
        return peakAt - 1000;
    };

    const int at100 = echoSample (1.0f);
    const int at200 = echoSample (2.0f);
    const int at50  = echoSample (0.5f);
    check (std::abs (at100 - 7200) <= 64, "stretch 100% keeps echo at 150 ms (" + juce::String (at100) + " samples)");
    check (std::abs (at200 - 14400) <= 128, "stretch 200% doubles echo time to 300 ms (" + juce::String (at200) + " samples)");
    check (std::abs (at50  - 3600) <= 64, "stretch 50% halves echo time to 75 ms (" + juce::String (at50) + " samples)");
}

// Engine pads: when ampAlign > ownAmp (A/B with different plugin delays), Clean, Amp and Room
// still land together at the padded time, and a pad-only change dips cleanly.
void testPadAlignment()
{
    const double rate = 48000.0;
    Engine e;
    EngineParams p;
    p.level = { 1.0f, 1.0f, 0.0f };
    p.roomOn = false;
    p.levelMatch = false;
    p.ampSource = splitmix::Source::builtIn;
    p.cab = 0;
    p.ampAlign = 256;
    e.prepare (rate, 2, 2, p);
    check (e.getLatencySamples() == 256, "engine reports padded ampAlign latency (" + juce::String (e.getLatencySamples()) + ")");

    Signal in (8192);
    in.l[2000] = 1.0f;
    in.r[2000] = 1.0f;
    const auto out = run (e, in, p, 512, true);
    int peakClean = 0, peakAmp = 0;
    float bestC = 0.0f, bestA = 0.0f;
    for (int i = 0; i < (int) out.extra[0].l.size(); ++i)
    {
        if (std::abs (out.extra[0].l[(size_t) i]) > bestC) { bestC = std::abs (out.extra[0].l[(size_t) i]); peakClean = i; }
        if (std::abs (out.extra[1].l[(size_t) i]) > bestA) { bestA = std::abs (out.extra[1].l[(size_t) i]); peakAmp = i; }
    }
    check (peakClean == 2256 && std::abs (peakAmp - 2256) <= 4,
           "padded Clean (" + juce::String (peakClean) + ") and Amp (" + juce::String (peakAmp) + ") land together at 2256");
}

// Review regressions (2026-12-04): NaN/Inf/spike recovery, DC blocker, 96 kHz anti-aliasing,
// 44.1 & 96 kHz Clean+Amp parallel alignment, 96 kHz room level parity, and requestReset() tail clear.
void testReviewDspFixes()
{
    // 1. NaN, +Inf, and 1e30 spike recovery
    for (float bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1.0e30f })
    {
        Engine e;
        EngineParams p;
        e.prepare (48000.0, 2, 2, p);
        auto in = pinkNoise (48000 * 3, -18.0f, 11);
        const auto clean = run (e, in, p);

        e.prepare (48000.0, 2, 2, p);
        in.l[24000] = bad;
        in.r[24000] = bad;
        const auto out = run (e, in, p);

        int nonFinite = 0;
        for (int i = 0; i < out.main.size(); ++i)
            if (! std::isfinite (out.main.l[(size_t) i]) || ! std::isfinite (out.main.r[(size_t) i]))
                ++nonFinite;
        const auto dbDiff = std::abs (rmsDb (out.main, 96000, 144000) - rmsDb (clean.main, 96000, 144000));
        check (nonFinite == 0 && dbDiff < 0.5,
               "bad input sample stays finite (" + juce::String (nonFinite) + " bad) and recovers (" + juce::String (dbDiff, 2) + " dB diff)");
    }

    // 2. 5 Hz DC blocker after amp capture (Cab Off, Drive +24, and silence)
    {
        Engine e;
        EngineParams p;
        p.level = { 0.0f, 1.0f, 0.0f };
        p.roomOn = false;
        p.levelMatch = false;
        p.cab = 0;
        p.driveDb = 24.0f;
        e.prepare (48000.0, 2, 2, p);
        Signal silence (48000);
        const auto out = run (e, silence, p);
        double mean = 0.0;
        for (int i = 24000; i < 48000; ++i)
            mean += out.main.l[(size_t) i];
        mean /= 24000.0;
        const auto dcDb = 20.0 * std::log10 (std::abs (mean) + 1.0e-12);
        check (dcDb < -80.0, "amp DC offset on silence with Cab Off is blocked (" + juce::String (dcDb, 1) + " dBFS)");
    }

    // 3. 96 kHz ultrasonic anti-aliasing: a 40 kHz sine must not fold into the audible band
    {
        Engine e;
        EngineParams p;
        p.level = { 0.0f, 1.0f, 0.0f };
        p.roomOn = false;
        p.levelMatch = false;
        p.cab = 0;
        e.prepare (96000.0, 2, 2, p);
        Signal in (96000);   // 1 second so the 5 Hz DC blocker settles past the model's startup bias
        for (int i = 0; i < in.size(); ++i)
            in.l[(size_t) i] = in.r[(size_t) i] = (float) (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 40000.0 * (double) i / 96000.0));
        const auto out = run (e, in, p);
        const auto levelDb = rmsDb (out.main, 48000, 96000);
        check (levelDb < -85.0, "96 kHz 40 kHz ultrasonic tone is rejected before 48 kHz amp (" + juce::String (levelDb, 1) + " dBFS)");
    }

    // 4. Clean + Amp exact peak alignment at 44.1 kHz and 96 kHz (amp capture itself has ~1 sample @ 48 kHz = 2 @ 96 kHz)
    for (double rate : { 44100.0, 96000.0 })
    {
        Engine e;
        EngineParams p;
        p.level = { 1.0f, 1.0f, 0.0f };
        p.roomOn = false;
        p.levelMatch = false;
        p.cab = 0;
        e.prepare (rate, 2, 2, p);
        Signal in (8192);
        in.l[2000] = in.r[2000] = 0.5f;
        const auto out = run (e, in, p, 512, true);
        int peakC = 0, peakA = 0;
        float bestC = 0.0f, bestA = 0.0f;
        for (int i = 0; i < in.size(); ++i)
        {
            if (std::abs (out.extra[0].l[(size_t) i]) > bestC) { bestC = std::abs (out.extra[0].l[(size_t) i]); peakC = i; }
            if (std::abs (out.extra[1].l[(size_t) i]) > bestA) { bestA = std::abs (out.extra[1].l[(size_t) i]); peakA = i; }
        }
        const int maxOffset = rate > 50000.0 ? 2 : 1;
        check (std::abs (peakC - peakA) <= maxOffset,
               "Clean (" + juce::String (peakC) + ") and Amp (" + juce::String (peakA) + ") peaks align at " + juce::String ((int) rate) + " Hz");
    }

    // 5. Room level parity at 48 kHz vs 96 kHz (band-limited audible multi-tone chord so
    //    both sample rates carry identical physical spectrum and narrow room modes average out)
    {
        const auto roomLevel = [] (double rate)
        {
            Engine e;
            EngineParams p;
            p.level = { 0.0f, 0.0f, 1.0f };
            p.ampOn = false;
            p.roomSendClean = 1.0f;
            p.levelMatch = false;
            p.roomSize = 1.0f;
            e.prepare (rate, 2, 2, p);
            Signal in ((int) rate * 2);
            const double freqs[] { 113.0, 179.0, 263.0, 389.0, 541.0, 733.0, 997.0, 1361.0, 1847.0, 2503.0, 3407.0, 4603.0 };
            for (int i = 0; i < in.size(); ++i)
            {
                double s = 0.0;
                for (double f : freqs)
                    s += std::sin (2.0 * juce::MathConstants<double>::pi * f * (double) i / rate);
                in.l[(size_t) i] = in.r[(size_t) i] = (float) (0.06 * s);
            }
            const auto out = run (e, in, p);
            return rmsDb (out.main, (int) rate, (int) rate * 2);
        };
        const auto l48 = roomLevel (48000.0);
        const auto l96 = roomLevel (96000.0);
        check (std::abs (l96 - l48) < 0.5,
               "room level matches at 48 kHz (" + juce::String (l48, 2) + " dB) and 96 kHz (" + juce::String (l96, 2) + " dB)");
    }

    // 6. requestReset() clears room tail immediately without wiping Level match memory
    {
        Engine e;
        EngineParams p;
        p.level = { 0.0f, 0.0f, 1.0f };
        p.ampOn = false;
        p.roomSendClean = 1.0f;
        p.roomVoice = 1;
        p.roomSize = 1.0f;
        p.levelMatch = false;
        e.prepare (48000.0, 2, 2, p);
        check (e.getRoomTailSeconds() > 1.0f, "hall room reports real tail duration (" + juce::String (e.getRoomTailSeconds(), 2) + " s)");

        const auto burst = pinkNoise (24000, -12.0f, 19);
        run (e, burst, p);
        e.requestReset();
        Signal silence (4096);
        const auto after = run (e, silence, p);
        float peak = 0.0f;
        for (int i = 0; i < after.main.size(); ++i)
            peak = std::max ({ peak, std::abs (after.main.l[(size_t) i]), std::abs (after.main.r[(size_t) i]) });
        const auto peakDb = 20.0 * std::log10 (peak + 1.0e-12);
        check (peakDb < -100.0, "requestReset() clears room tail completely (" + juce::String (peakDb, 1) + " dBFS)");
    }
}
//==============================================================================
// Phase 5b: A/B crossfader (continuous parameter morph, log2 stretch, equal-power dual-slot
// crossfade, single-instance fast path, latency alignment, CPU gating, Level match stability,
// zero audio-thread allocations).
void testAbMorph()
{
    std::cout << "\nPhase 5b: A/B morph\n";
    const double rate = 48000.0;

    // 1. Continuous parameter blending + log2 Stretch interpolation.
    {
        SideEngineParams a, b;
        a.level = { 0.2f, 0.4f, 0.1f };
        b.level = { 0.8f, 0.6f, 0.9f };
        a.driveDb = 0.0f;  b.driveDb = 12.0f;
        a.roomStretch = 0.5f;  b.roomStretch = 2.0f;
        const auto mid = Engine::blendParams (a, b, 0.5f);
        check (std::abs (mid.level[0] - 0.5f) < 1e-4f && std::abs (mid.driveDb - 6.0f) < 1e-4f,
               "blendParams linearly blends levels and Drive at 50%");
        check (std::abs (mid.roomStretch - 1.0f) < 1e-4f,
               "blendParams interpolates Stretch in log2 space (50%..200% -> 100%, got "
               + juce::String (mid.roomStretch * 100.0f, 2) + "%)");
    }

    // 2. Identical non-plugin slots at 50%: single-instance fast path (zero Side B CPU, zero +3 dB bump).
    {
        Engine e;
        EngineParams p;
        p.hasSideB = true;
        p.morph = 0.0f;
        p.level = { 0.0f, 1.0f, 0.0f };
        p.roomOn = false;
        p.levelMatch = false;
        p.ampVoice = 0;
        p.sideB = static_cast<const SideEngineParams&> (p);
        e.prepare (rate, 2, 2, p);

        const auto in = pinkNoise (24000, -18.0f, 31);
        const auto atA = run (e, in, p);
        const auto rmsA = rmsDb (atA.main, 4000, 24000);
        const auto countAtA = e.getSideBProcessCount();

        p.morph = 0.5f;
        const auto atMid = run (e, in, p);
        const auto rmsMid = rmsDb (atMid.main, 4000, 24000);
        const auto countAtMid = e.getSideBProcessCount();

        check (countAtA == 0 && countAtMid == 0,
               "identical built-in amps never run Side B (" + juce::String ((int) countAtA) + ", " + juce::String ((int) countAtMid) + ")");
        check (std::abs (rmsMid - rmsA) < 0.25,
               "identical built-in amps at 50% have zero +3 dB bump (" + juce::String (rmsMid - rmsA, 2) + " dB)");
    }

    // 3. Different amps: Side B runs ONLY while 0 < morph <= 1, stops again at morph == 0.
    {
        Engine e;
        EngineParams p;
        p.hasSideB = true;
        p.morph = 0.0f;
        p.level = { 0.0f, 1.0f, 0.0f };
        p.roomOn = false;
        p.levelMatch = false;
        p.ampVoice = 0;
        p.sideB = static_cast<const SideEngineParams&> (p);
        p.sideB.ampVoice = 3;   // British stack on B
        e.prepare (rate, 2, 2, p);

        const auto block = pinkNoise (4096, -18.0f, 37);
        run (e, block, p);
        const auto c0 = e.getSideBProcessCount();

        p.morph = 0.5f;
        run (e, block, p);
        const auto cMid = e.getSideBProcessCount();

        p.morph = 0.0f;
        run (e, pinkNoise (8192, -18.0f, 39), p);   // let 30 ms morph smoother settle back to 0
        const auto cAfterSettle = e.getSideBProcessCount();
        run (e, block, p);
        const auto cRest = e.getSideBProcessCount();

        check (c0 == 0, "different amps at 0% never run Side B (" + juce::String ((int) c0) + ")");
        check (cMid > 0, "different amps at 50% run Side B (" + juce::String ((int) cMid) + ")");
        check (cRest == cAfterSettle, "returning to 0% stops Side B again (" + juce::String ((int) cAfterSettle) + " -> " + juce::String ((int) cRest) + ")");
    }

    // 4. Dual-slot latency alignment with different external delays (64 vs 256 samples): both impulses land at 256.
    {
        struct DelayStub final : splitmix::ExternalProcessor
        {
            explicit DelayStub (int d, float g) : delay (d), gain (g) { buf.assign ((size_t) juce::jmax (1, d + 1), 0.0f); }
            bool process (juce::AudioBuffer<float>& io, int n, bool, int) noexcept override
            {
                for (int i = 0; i < n; ++i)
                {
                    const float x = io.getSample (0, i);
                    float y = x;
                    if (delay > 0)
                    {
                        const int r = (w - delay + (int) buf.size()) % (int) buf.size();
                        y = buf[(size_t) r];
                        buf[(size_t) w] = x;
                        w = (w + 1) % (int) buf.size();
                    }
                    io.setSample (0, i, y * gain);
                    io.setSample (1, i, y * gain);
                }
                return true;
            }
            int delay;
            float gain;
            std::vector<float> buf;
            int w = 0;
        };

        DelayStub stubA (64, 1.0f), stubB (256, 1.0f);
        Engine e;
        e.setExternal (0, splitmix::amp, &stubA);
        e.setExternal (1, splitmix::amp, &stubB);

        EngineParams p;
        p.hasSideB = true;
        p.morph = 0.5f;
        p.level = { 0.0f, 1.0f, 0.0f };
        p.roomOn = false;
        p.levelMatch = false;
        p.cab = 0;
        p.ampSource = splitmix::Source::plugin;
        p.ampPluginLatency = 64;
        p.sideB = static_cast<const SideEngineParams&> (p);
        p.sideB.ampPluginLatency = 256;
        p.ampAlign = 256;
        e.prepare (rate, 2, 2, p);

        check (e.getLatencySamples() == 256, "dual-slot morph reports max latency (256, got " + juce::String (e.getLatencySamples()) + ")");

        Signal click (4096);
        click.l[1000] = click.r[1000] = 0.8f;
        const auto out = run (e, click, p);
        int peakIdx = 0;
        float peakVal = 0.0f;
        int secondaryPeaks = 0;
        for (int i = 0; i < out.main.size(); ++i)
        {
            const float a = std::abs (out.main.l[(size_t) i]);
            if (a > peakVal) { peakVal = a; peakIdx = i; }
        }
        for (int i = 0; i < out.main.size(); ++i)
            if (std::abs (i - peakIdx) > 4 && std::abs (out.main.l[(size_t) i]) > peakVal * 0.2f)
                ++secondaryPeaks;
        check (std::abs (peakIdx - 1256) <= 1 && secondaryPeaks == 0,
               "64-sample and 256-sample amp plugins align to one crisp peak at 1256 (peak at "
               + juce::String (peakIdx) + ", echoes " + juce::String (secondaryPeaks) + ")");
    }

    // 5. Level match across an 8-bar (4 s) morph sweep between different built-in amps & rooms.
    {
        Engine e;
        EngineParams p;
        p.hasSideB = true;
        p.morph = 0.0f;
        p.level = { 0.70f, 0.60f, 0.35f };
        p.ampVoice = 0;   // Tweed combo
        p.roomVoice = 0;  // Small room
        p.driveDb = 0.0f;
        p.sideB = static_cast<const SideEngineParams&> (p);
        p.sideB.level = { 0.25f, 0.85f, 0.55f };
        p.sideB.ampVoice = 3;   // British stack
        p.sideB.roomVoice = 1;  // Large hall
        p.sideB.driveDb = 12.0f;
        p.levelMatch = true;
        e.prepare (rate, 2, 2, p);

        const auto warmup = pinkNoise ((int) (rate * 2.0), -18.0f, 41);
        run (e, warmup, p);

        const int total = (int) (rate * 4.0);
        const auto in = pinkNoise (total, -18.0f, 43);
        const auto inDb = rmsDb (in, 0, total);
        Signal out (total);
        const int block = 256;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            p.morph = (float) pos / (float) total;
            const float* inPtrs[] { in.l.data() + pos, in.r.data() + pos };
            float* outPtrs[] { out.l.data() + pos, out.r.data() + pos };
            std::array<float* const*, splitmix::numLayers> extras { nullptr, nullptr, nullptr };
            e.process (inPtrs, outPtrs, extras, n, p);
        }
        double worstDiff = 0.0;
        const int win = (int) (rate * 0.5);
        for (int pos = 0; pos + win <= total; pos += win)
            worstDiff = std::max (worstDiff, std::abs (rmsDb (out, pos, pos + win) - inDb));
        check (worstDiff < 2.0,
               "Level match stays steady across 4 s morph between different amps & rooms (worst 0.5 s window "
               + juce::String (worstDiff, 2) + " dB)");
    }

    // 6. Zero audio-thread allocations while morph sweeps 0 -> 1 -> 0 across different amps & rooms.
    {
        Engine e;
        EngineParams p;
        p.hasSideB = true;
        p.morph = 0.0f;
        p.ampVoice = 0;
        p.roomVoice = 0;
        p.sideB = static_cast<const SideEngineParams&> (p);
        p.sideB.ampVoice = 3;
        p.sideB.roomVoice = 2;
        e.prepare (rate, 2, 2, p);

        const int total = (int) rate;
        const auto in = pinkNoise (total, -18.0f, 47);
        Signal out (total);
        const int block = 256;
        const auto before = allocationsWhilePlaying.load();
        countingAllocations = true;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            const float t = (float) pos / (float) total;
            p.morph = t < 0.5f ? t * 2.0f : (1.0f - t) * 2.0f;
            const float* inPtrs[] { in.l.data() + pos, in.r.data() + pos };
            float* outPtrs[] { out.l.data() + pos, out.r.data() + pos };
            std::array<float* const*, splitmix::numLayers> extras { nullptr, nullptr, nullptr };
            e.process (inPtrs, outPtrs, extras, n, p);
        }
        countingAllocations = false;
        const auto taken = allocationsWhilePlaying.load() - before;
        check (taken == 0, "zero audio-thread allocations while sweeping morph across different amps & rooms ("
                           + juce::String (taken) + " allocations)");
    }

    // 7. Review regression (Findings 1 & 2):
    //    (a) Same built-in ampVoice with different cabs at prepareToPlay: Side B is NOT silent at 100%.
    //    (b) Idle Side B switching from voice 0 (trim 5.44) to voice 5 (trim 0.10) updates activeTrim properly.
    {
        Engine e;
        EngineParams p;
        p.hasSideB = true;
        p.morph = 1.0f;
        p.level = { 0.0f, 1.0f, 0.0f };
        p.roomOn = false;
        p.levelMatch = false;
        p.ampVoice = 0;
        p.cab = 1;
        p.sideB = static_cast<const SideEngineParams&> (p);
        p.sideB.cab = 3;   // different cab on B, same built-in ampVoice
        e.prepare (rate, 2, 2, p);

        const auto in = pinkNoise (16000, -18.0f, 51);
        const auto atB = run (e, in, p);
        const auto rmsB = rmsDb (atB.main, 4000, 16000);
        check (rmsB > -45.0, "same built-in amp with different cabs on B is audible at 100% (" + juce::String (rmsB, 1) + " dBFS)");

        // Reference level of voice 5 alone (no morph).
        Engine ref;
        EngineParams refP;
        refP.level = { 0.0f, 1.0f, 0.0f };
        refP.roomOn = false;
        refP.levelMatch = false;
        refP.ampVoice = 5;
        refP.cab = 2;
        ref.prepare (rate, 2, 2, refP);
        const auto refOut = run (ref, in, refP);
        const auto refDb = rmsDb (refOut.main, 4000, 16000);

        // Start with identical voice 0 + cab 2 on A and B (so amp[1] skips loading in prepare),
        // then switch Side B to voice 5 while idle at m = 0, let IrWorker build + pollMailboxes take it,
        // then morph to B (m = 1) and verify output matches refDb within 2 dB (no silence, no +35 dB trim error).
        Engine e2;
        EngineParams p2;
        p2.hasSideB = true;
        p2.morph = 0.0f;
        p2.level = { 0.0f, 1.0f, 0.0f };
        p2.roomOn = false;
        p2.levelMatch = false;
        p2.ampVoice = 0;
        p2.cab = 2;
        p2.sideB = static_cast<const SideEngineParams&> (p2);
        e2.prepare (rate, 2, 2, p2);

        p2.sideB.ampVoice = 5;
        const auto swapsBefore = e2.getSwapCount();
        for (int iter = 0; iter < 50 && e2.getSwapCount() == swapsBefore; ++iter)
        {
            run (e2, pinkNoise (1024, -18.0f, 53u + (unsigned) iter), p2);
            std::this_thread::sleep_for (std::chrono::milliseconds (25));
        }
        p2.morph = 1.0f;
        run (e2, pinkNoise (8192, -18.0f, 59), p2);   // settle 30 ms morph ramp
        const auto bOut = run (e2, in, p2);
        const auto bDb = rmsDb (bOut.main, 4000, 16000);
        check (std::abs (bDb - refDb) < 2.0,
               "idle Side B voice swap (0 -> 5) loads and updates trim accurately ("
               + juce::String (bDb, 1) + " vs " + juce::String (refDb, 1) + " dBFS)");
    }

    // 8. Room tail drain across 100% A/B transitions (A = built-in Stairwell, B = hosted reverb):
    //    (a) Visiting 100% B briefly does NOT wipe A's ringing Stairwell convolution tail; returning to A hears it fade back in.
    //    (b) Visiting 0% A drains B's hosted reverb tail to silence and parks B (no frozen burst on later return, zero idle CPU).
    {
        struct DecayReverbStub final : splitmix::ExternalProcessor
        {
            explicit DecayReverbStub (double sr, float rt60)
                : decay (std::exp (-6.907755f / (float) (sr * rt60))),
                  inGain (std::sqrt (1.0f - decay * decay)) {}
            bool process (juce::AudioBuffer<float>& io, int n, bool, int) noexcept override
            {
                for (int i = 0; i < n; ++i)
                {
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        state[ch] = io.getSample (ch, i) * inGain + state[ch] * decay;
                        io.setSample (ch, i, state[ch]);
                    }
                }
                return true;
            }
            float decay = 0.0f, inGain = 1.0f;
            float state[2] { 0.0f, 0.0f };
        };

        auto burst = pinkNoise ((int) (0.05 * rate), -6.0f, 71);

        // (a) Hit a 50 ms burst on A (0%, Stairwell), switch straight to B (100%, hosted reverb):
        //     A's Stairwell tail MUST spill over audibly on B (after the 30 ms morph ramp).
        {
            Engine e;
            DecayReverbStub extRoom (rate, 0.4f);
            e.setExternal (1, splitmix::room, &extRoom);

            EngineParams p;
            p.hasSideB = true;
            p.morph = 0.0f;
            p.level = { 0.0f, 0.0f, 1.0f };
            p.ampOn = false;
            p.roomOn = true;
            p.roomSendClean = 1.0f;
            p.roomSendAmp = 0.0f;
            p.roomVoice = 5;   // Stairwell (long built-in room) on Side A
            p.roomSize = 1.0f;
            p.levelMatch = false;
            p.sideB = static_cast<const SideEngineParams&> (p);
            p.sideB.roomSource = splitmix::Source::plugin;
            e.prepare (rate, 2, 2, p);

            run (e, burst, p);
            p.morph = 1.0f;
            const auto spillOnB = run (e, Signal ((int) (0.25 * rate)), p);
            const auto spillADb = rmsDb (spillOnB.main, 2048, (int) (0.25 * rate));
            check (spillADb > -50.0,
                   "switching A -> B lets A's Stairwell tail spill over on B (" + juce::String (spillADb, 1) + " dBFS)");
        }

        // (b) Hit a burst on B (100%, hosted reverb), switch straight to A (0%, Stairwell):
        //     B's hosted reverb tail MUST spill over audibly on A, then drain and park at 0% CPU
        //     with no frozen reverb burst on later return to B.
        {
            Engine e;
            DecayReverbStub extRoom (rate, 0.35f);
            e.setExternal (1, splitmix::room, &extRoom);

            EngineParams p;
            p.hasSideB = true;
            p.morph = 1.0f;
            p.level = { 0.0f, 0.0f, 1.0f };
            p.ampOn = false;
            p.roomOn = true;
            p.roomSendClean = 1.0f;
            p.roomSendAmp = 0.0f;
            p.roomVoice = 5;
            p.roomSize = 1.0f;
            p.levelMatch = false;
            p.sideB = static_cast<const SideEngineParams&> (p);
            p.sideB.roomSource = splitmix::Source::plugin;
            e.prepare (rate, 2, 2, p);

            run (e, burst, p);
            p.morph = 0.0f;
            const auto spillOnA = run (e, Signal ((int) (0.25 * rate)), p);
            const auto spillBDb = rmsDb (spillOnA.main, 2048, (int) (0.25 * rate));
            check (spillBDb > -45.0,
                   "switching B -> A lets B's hosted reverb tail spill over on A (" + juce::String (spillBDb, 1) + " dBFS)");

            run (e, Signal ((int) (1.2 * rate)), p);   // let B's 350 ms reverb finish draining below -80 dBFS
            const auto countAfterDrain = e.getSideBProcessCount();
            run (e, Signal ((int) (0.2 * rate)), p);
            const auto countAtRest = e.getSideBProcessCount();
            check (countAtRest == countAfterDrain,
                   "hosted room on B parks at 0% CPU after tail drains (" + juce::String (countAfterDrain) + " -> " + juce::String (countAtRest) + ")");

            p.morph = 1.0f;
            const auto returnB = run (e, Signal ((int) (0.2 * rate)), p);
            const auto staleBDb = rmsDb (returnB.main, 2048, (int) (0.2 * rate));
            check (staleBDb < -75.0,
                   "returning to B after drain has no frozen reverb burst (" + juce::String (staleBDb, 1) + " dBFS)");
        }
    }
}

//==============================================================================
// Phase 5c: Independent pre-fader Clean and Amp Room throw faders.
void testRoomThrows()
{
    std::cout << "\nRoom send throws (phase 5c)\n";
    const double rate = 48000.0;
    const auto in = pinkNoise ((int) (rate * 1.0), -18.0f, 91);

    const auto measureRoomDb = [&] (float cleanSend, float ampSend, bool ampOn, bool ampMute, float ampBar)
    {
        Engine e;
        EngineParams p;
        p.level = { 0.0f, ampBar, 1.0f };
        p.mute = { false, ampMute, false };
        p.solo = { false, false, true };
        p.ampOn = ampOn;
        p.roomOn = true;
        p.roomSendClean = cleanSend;
        p.roomSendAmp = ampSend;
        p.levelMatch = false;
        e.prepare (rate, 2, 2, p);
        const auto out = run (e, in, p);
        return rmsDb (out.main, (int) (rate * 0.25), (int) (rate * 0.95));
    };

    // 1. Both throws at 0% -> Room is completely silent.
    const auto bothZero = measureRoomDb (0.0f, 0.0f, true, false, 0.6f);
    check (bothZero < -100.0, "Room is silent when Clean and Amp throws are both 0% (" + juce::String (bothZero, 1) + " dBFS)");

    // 2. Clean throw scales room level proportionally (~6 dB between 50% and 100%) even when Amp is off.
    const auto cleanHalf = measureRoomDb (0.5f, 0.0f, false, false, 0.0f);
    const auto cleanFull = measureRoomDb (1.0f, 0.0f, false, false, 0.0f);
    check (cleanFull > -45.0 && std::abs ((cleanFull - cleanHalf) - 6.02) < 0.15,
           "Clean throw 50% vs 100% scales room by 6.0 dB with Amp off (" + juce::String (cleanFull - cleanHalf, 2) + " dB)");

    // 3. Amp throw scales room level proportionally (~6 dB between 50% and 100%) and is strictly pre-fader.
    const auto ampHalf = measureRoomDb (0.0f, 0.5f, true, false, 0.6f);
    const auto ampFull = measureRoomDb (0.0f, 1.0f, true, false, 0.6f);
    const auto ampMutedPre = measureRoomDb (0.0f, 1.0f, true, true, 0.0f);
    check (ampFull > -45.0 && std::abs ((ampFull - ampHalf) - 6.02) < 0.15,
           "Amp throw 50% vs 100% scales room by 6.0 dB (" + juce::String (ampFull - ampHalf, 2) + " dB)");
    check (std::abs (ampFull - ampMutedPre) < 0.05,
           "Amp throw is pre-fader (Amp Mute + 0% bar does not change room: diff " + juce::String (ampFull - ampMutedPre, 3) + " dB)");

    // 4. A/B morph interpolates Clean throw smoothly (A: 0%, B: 100% -> 50% at morph 0.5).
    {
        Engine e;
        EngineParams p;
        p.hasSideB = true;
        p.level = { 0.0f, 0.0f, 1.0f };
        p.ampOn = false;
        p.roomOn = true;
        p.roomSendClean = 0.0f;
        p.roomSendAmp = 0.0f;
        p.levelMatch = false;
        p.sideB = static_cast<const SideEngineParams&> (p);
        p.sideB.roomSendClean = 1.0f;
        p.morph = 0.5f;
        e.prepare (rate, 2, 2, p);
        const auto out = run (e, in, p);
        const auto midDb = rmsDb (out.main, (int) (rate * 0.25), (int) (rate * 0.95));
        check (std::abs (midDb - cleanHalf) < 0.2,
               "A/B morph at 50% blends Clean throw to 50% (" + juce::String (midDb, 2) + " vs " + juce::String (cleanHalf, 2) + " dBFS)");
    }

    // 5. Dub reverb throw (Amp 100% -> 0%, Clean 0% -> 100% -> 0%) with Level match on stays finite and click-free.
    {
        Engine e;
        EngineParams p;
        p.level = { 0.5f, 0.5f, 0.7f };
        p.levelMatch = true;
        p.roomVoice = 4;   // Large hall (long tail)
        p.roomSize = 0.8f;
        e.prepare (rate, 2, 2, p);
        const auto longIn = pinkNoise ((int) (rate * 2.0), -18.0f, 97);
        const auto out = run (e, longIn, p, 256, false, [] (int blockIdx, EngineParams& q)
        {
            if (blockIdx == 60) { q.roomSendAmp = 0.0f; q.roomSendClean = 1.0f; }
            if (blockIdx == 140) { q.roomSendAmp = 0.0f; q.roomSendClean = 0.0f; }
            if (blockIdx == 240) { q.roomSendAmp = 1.0f; q.roomSendClean = 0.5f; }
        });
        float peak = 0.0f;
        bool finite = true;
        for (int i = 0; i < out.main.size(); ++i)
        {
            const float a = std::abs (out.main.l[(size_t) i]);
            const float b = std::abs (out.main.r[(size_t) i]);
            if (! std::isfinite (a) || ! std::isfinite (b)) finite = false;
            peak = std::max ({ peak, a, b });
        }
        check (finite && peak < 2.0f, "dub throws with Level match on stay finite and bounded (peak " + juce::String (peak, 3) + ")");
    }
}
} // namespace

int main (int argc, char* argv[])
{
    // `--level-match` runs the Level match tests only, to try its numbers in half the time.
    if (argc > 1 && juce::String (argv[1]) == "--level-match")
    {
        for (auto rate : { 48000.0, 44100.0 })
        {
            testLevelMatch (rate);
            testLevelMatchSteps (rate);
            testLevelMatchCatchUp (rate);
        }
        std::cout << "\nSUMMARY Level match only: " << checks << " checks, " << failures << " FAIL\n";
        return failures == 0 ? 0 : 1;
    }

    testLatency();
    for (auto rate : { 48000.0, 44100.0 })
    {
        testBypassNull (rate);
        testCleanNull (rate);
        testClickAlignment (rate);
        testLevelMatch (rate);
        testLevelMatchSteps (rate);
        testLevelMatchCatchUp (rate);
    }
    testMuteSoloAndPanels();
    testExtrasSumToMain();
    testMono();
    testStateNumbers();
    testOddRates();
    testFilterMap();
    for (auto rate : { 48000.0, 44100.0 })
        testFilter (rate);
    testFilterNoClick();
    testLayerPeaksAndScope();
    testRoomStretch();
    testPadAlignment();
    testReviewDspFixes();
    testAbMorph();
    testRoomThrows();
    testNoAllocationWhilePlaying();

    std::cout << "\nSUMMARY engine: " << checks << " checks, " << failures << " FAIL\n";
    return failures == 0 ? 0 : 1;
}
