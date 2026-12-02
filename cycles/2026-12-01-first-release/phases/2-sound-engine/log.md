# Phase 2 log: Sound engine

**Built:** 2026-12-01 and 2026-12-02. Main commit `45ac5ba`, fixes after the review in the commits after it.

## What's new in the plugin

- Split Mix makes its sound: Clean, Amp and Room from one input, mixed by the three level parameters.
- The amp is a neural amp capture with two test voices, Test clean and Test crunch. The six "Built-in amp" choices take them in turn until phase 5.
- The Amp panel works from the DAW: Low cut, Drive, Tone, Cab (Off, 1x12, 2x12, 4x12), Flip, mono or stereo, on and off.
- The room works: two test rooms (small room, hall) in turn on the six "Built-in room" choices, with Size, Distance, Tone, Flip, on and off. The room hears the amp before its bar; "Room hears: Amp and clean" adds the clean sound; with the amp off, the room hears the clean sound.
- Mute and Solo for each layer. Mute wins. More than one layer can be soloed.
- Pan and Width for each layer.
- Input, Output and Level match. With Level match on, the mix stays as loud as the trimmed input while the bars and Drive move.
- Bypass stays in time and fades, and never clicks.
- Every change ramps over about 30 ms.
- Three extra stereo outputs, Clean, Amp and Room, off until turned on in the DAW. Each carries exactly what its layer adds to the main mix.
- The project saves and comes back with the same sound, including from a DAW that writes numbers with a decimal comma.
- At 48 kHz Split Mix adds no delay. At 44.1 kHz it adds 27 samples (0.6 ms), at 96 kHz 42 samples. It tells the DAW, and the clean sound waits so all stays in time.

## What was built

| Part | Files |
|---|---|
| Engine (no plugin code in it) | `src/engine/Engine.*` (the signal path and the mixer), `AmpStage.*`, `RoomStage.*`, `LevelMatch.*`, `BuiltInSounds.*`, `DspHelpers.h`, `EngineParams.h` |
| Plugin glue | `src/PluginProcessor.*`: buses (main plus three optional extra outputs), parameters into `EngineParams` each block, latency in `prepareToPlay` |
| Saved state | `src/StateReader.*`: reads "0,7" as 0.7; a broken value falls back to the parameter's default |
| Amp engine | `libs/NeuralAmpModelerCore` at `d3189ed` (with Eigen and AudioDSPTools) |
| Test sounds | `resources/sounds/test/` (2 amp captures, 2 rooms, 3 cabinets), made by `tools/test-sounds/` |
| Tests | `tests/EngineTests.cpp`: 52 checks, run by `ctest` in every build |
| Renderer | `tools/render/Render.cpp`: a WAV file through the engine, from the command line |
| Docs | `THIRD_PARTY.md`, `agent-os/product/tech-stack.md` (Level match method, rate conversion, the NAM build trap), `design/content-permissions.md` |

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 2 of 2 passed: the parameter list (unchanged) and the engine (52 of 52 checks). Output: `build/Testing/Temporary/LastTest.log`. |
| Engine: timing | No delay at 48 kHz. A click through Clean and Amp arrives in the same sample at 48 kHz, and within 2 samples at 44.1 kHz. Bypass and "Clean alone" equal the input, in time, to 6 × 10⁻⁸. |
| Engine: Level match | Five steady settings, including Drive +24 and a dark 4x12 with the room up: within 0.3 dB of the input. Bars and Drive moving for 6 s: every half second within 0.3 dB. Input +6 dB gives +6.00 dB; Output −6 dB gives −6.00 dB. Solo on the amp drops the level about 2.4 dB. Stop-start hits (24 dB apart in level) into the crunch voice at Drive +18: the gain drifts slowly within 1.3 dB, no pumping with the hits. |
| Engine: sudden and hand-speed changes (after the review) | Compared window by window (25 ms) with a run that had the final setting from the start. Amp bar 20% to 100% at once: within 0.23 dB. Drive turned by hand over 0.5 s, 0 to +24 and back, both voices: within 1.3 dB. Drive jumped 24 dB at once: within 1.8 dB in the first 50 ms (the room still rings with the old sound), then within 1 dB. Before the fix the reviewer measured drops of up to 10.7 dB. |
| Engine: Mute, Solo, panels | All six rules hold, through the extra outputs. |
| Engine: extra outputs | They add up to the main mix exactly. |
| Engine: mono output | Clean alone equals the input, and Pan and Width do nothing. |
| Engine: odd rates | Finite output at 1,234.57 Hz, 8 kHz, 22.05 kHz, 192 kHz and 384 kHz. |
| Engine: no memory while playing | 0 allocations on the audio thread at 48 and 44.1 kHz while every voice, room, Size, Cab, stereo, Flip, Bypass, Amp on and Low cut changes. |
| pluginval 1.0.4, strictness 10, VST3 and AU | SUCCESS for both. |
| `auval -v aumf Spmx Nmld` | AU VALIDATION SUCCEEDED |
| clap-validator 0.4.1 | 34 passed, 0 failed (after the odd-rate fix), 1 warning, 9 skipped |
| Bitwig 6.1.7, VST3, test track in `synth-amp-room` | Loads, plays Polymer through Split Mix, takes parameter changes (Amp solo read back On). Bitwig still lists 49 parameters plus its own bypass. The test track was deleted and the record arm on Synth (Clean) restored. Bitwig's meters read peaks, not loudness, so Level match was not judged there. |
| GitHub Actions | See the end of this log. |

## Aliasing (false tones) at high Drive

Pictures: `aliasing/aliasing-test-clean-48000.png`, `aliasing-test-crunch-48000.png`, and the same at 44100. Numbers: `aliasing/results.txt`. Made by `tools/test-sounds/measure_aliasing.py`.

How to read the pictures: a sine sweep rises from 20 Hz to 20 kHz through the amp alone (no cab) at Drive +24 dB. The bright curves rising together are the harmonics, which are wanted. Lines that hit the top and bounce back down are aliasing.

Steady tones at −6 dBFS, Drive +24 dB, energy that is not a harmonic (lower is cleaner):

| Tone | 1 kHz | 3 kHz | 5 kHz | 7 kHz | 10 kHz | 14 kHz |
|---|---|---|---|---|---|---|
| Test clean capture, 48 kHz | −88 dB | −51 dB | −41 dB | −43 dB | −30 dB | −34 dB |
| Test crunch capture, 48 kHz | −53 dB | −37 dB | −30 dB | −30 dB | −20 dB | −16 dB |
| The test amp itself, run at 4 × 48 kHz (crunch) | −68 dB | −43 dB | −43 dB | −46 dB | −30 dB | −24 dB |

At 44.1 kHz the numbers are within a few dB of these.

What it means:
- For notes whose fundamental is below about 2 kHz, which is nearly every synth bass, pad and lead, the false tones are 50 dB or more below the sound at full Drive. That is hard to hear.
- For very high, bright notes (fundamentals of 5 kHz and up) at full Drive, the crunch voice's false tones reach −16 to −30 dB. That can be heard as a grainy, inharmonic edge.
- A neural capture runs at one fixed rate, so it cannot simply be run faster. The fix for high notes is a capture trained at 96 kHz, or a low-pass before the amp.

**For Michael to decide:** my recommendation is no Quality setting in version 1. Measure again in phase 5 with the final captures, and train them at 48 kHz from an alias-free source, as the test voices were. The two answers: (a) no setting, as now, or (b) a Quality setting later, which would need 96 kHz captures.

## Decisions the PRD did not settle

- **Level match method:** written in `tech-stack.md`. Slow (3 s) K-weighted measurements of the input and of each layer before its bar, with the cross-power between layers; the mix's loudness predicted sample by sample from the bars; the amp (and the room, which hears it) measured per unit of its expected gain from each voice's level curve, so Drive is matched at once. Boost limited to +24 dB, cut to −40 dB. Tried and rejected on the way: a 0.25 s average (pumped 7 dB) and Drive passed on as a plain gain (dropped 10 dB on the crunch voice, found by the reviewer).
- **Each amp voice is measured at start-up** (trim, level curve, correlation with the clean sound), through the K-weighting and the default 2x12 cabinet, with one FFT per level. It takes a moment once per process, for all voices.
- **Amp input level:** a 0 dBFS synth with Drive +24 dB reaches the capture at 1.0. Every built-in voice gets a trim, measured once at start, that makes it about as loud as the clean sound at Drive 0.
- **Room Size:** 100% is the full recording; lower values shorten the ring (down to 12% of it at 0%). The level is kept steady with JUCE's normalising.
- **Tone:** a tilt around 800 Hz, ±6 dB at the ends.
- **Pan:** an equal-power balance, unity on both sides at the centre. Width scales the side signal.
- **Mono output:** the sum of both sides, halved. Pan and Width then only change the level, which Level match makes up.
- **"Your cab file"** acts as Off until phase 4.
- **Tail length** reported to the DAW: 3 s (the longest test room rings about that long).
- **The test amp** in `tools/test-sounds/test_amp.py` runs at 4 × 48 kHz so the captures do not learn its aliasing.

## Problems found and fixed during the phase

- **The plugin crashed** in pluginval with "No config parser registered for architecture: WaveNet", while the engine tests passed. JUCE puts the plugin's code in a static library, and the linker dropped NAM's self-registering files. `BuiltInSounds.cpp` now registers WaveNet, LSTM and Linear by hand when they are missing. Always run pluginval on the plugin, not only the tests.
- **NaN at 1,234 Hz** (clap-validator tries odd rates): filters were set above what such a rate can hold. Every filter frequency is now kept below 40% of the rate (`dsp::safeHz`), with a test.
- **The first test amp** got louder faster than its input (its clippers sat too far off centre), so the crunch voice was 40 dB louder at Drive +24. Fixed in `test_amp.py` and trained again.
- **Level match pumped** 7 dB with a 0.25 s time constant. Now 3 s, with Drive matched from each voice's level curve.
- **Review round 1** found Level match dropping up to 10.7 dB when Drive jumped on the crunch voice, and a 14 dB burst for a tenth of a second on the clean voice (two ramps of different shapes). Fixed with the level curves, Drive's own ramp in Level match, and the bars matched sample by sample. The review's other fixes: Pan and Width ramp per sample over 30 ms; Pan and Width do nothing on a mono output; a new prepare empties the hand-over slots for rooms and cabinets; `__pycache__` removed and ignored.
- **The Windows build failed** in CI: windows.h's `min` and `max` macros broke `std::min`. Fixed with `NOMINMAX`.

## What the next phase needs to know

- The engine reads everything from `EngineParams` each block. Phase 3's screen changes parameters only; it never calls the engine.
- `Engine::getLevelMatchDb()` (and `SplitMixProcessor::getLevelMatchDb()`) gives the number for the gain beside the Level match switch. It is an atomic; read it from a timer.
- The allocation test counts `new` only. JUCE and Eigen can use `malloc` directly; the reviewer hooked every `malloc` and `free` once and found none in the engine. A full hook in the test is left for later.
- No meters exist yet. Phase 3 needs In and Out meters with clip lights: add atomics in the engine for the input and output peaks, written once per block.
- Phase 4 (own plugins and files): a user's amp capture needs the same input scale and a trim; load it on a background thread and hand it over like the impulse responses (`dsp::IrMailbox`), never on the audio thread. NAM's ConvNet and Slimmable models take memory or a lock per block (NAM issues #350, #349); refuse or warn.
- Phase 5 (final sounds): train captures for the same input range (see `tools/test-sounds/README.md`, "Levels"), and run `measure_aliasing.py` again.
- The training environment needs a Python with tkinter (`uv venv --python-preference only-managed`); Homebrew's Python lacks it.
- The trainer ignores Ctrl+C while it trains on the GPU; let it finish.

## Known limits after the review

- **Cab and Tone changes on a pushed amp move the level for a few seconds** (review finding 13). Crunch voice at Drive +24, Cab 2x12 to Off: −5.9 dB at first, −1 dB after 7 s. Tone 0 to +1 at Drive +12: +2.3 dB, within 1 dB after about 2.5 s. The level curve is measured through the 2x12 cabinet only. A fix: measure a curve per cabinet and add the Tone filter's effect to the expected gain. The phase 2 "Done when" names only the bars and Drive.
- Tone and Low cut change their filters once per block, not per sample (review finding 6).
- The allocation test counts `new` only (finding 5); the reviewer's full `malloc` hook found none, in both rounds.
- The start-up measurement of the amp voices adds about 1 s to the first load in a session, on the message thread.

## Not checked by the builder

- Michael's ears: the blend, the amp and the room with his synths.
- Level match by ear while moving the bars and Drive in Bitwig.
- Saving and reopening a Bitwig project with Split Mix in it (the engine test covers the saved state; a real project reopen was not done in Michael's project).
- CLAP in Bitwig (Bitwig needs a restart to see the CLAP), and Reaper.
- The extra outputs in a DAW.

## Where the work left the PRD

- The locked detail "The built-in amp and room add no delay" now reads "at 48 kHz". Michael chose rate conversion on 2026-12-01; it adds 0.6 ms at 44.1 kHz, reported and aligned.

## GitHub Actions

- Run 46820817066 (`45ac5ba`): Mac and Linux passed; Windows failed on windows.h's `min` and `max` macros.
- Run 46825907065 (`8e4a866`, with the NOMINMAX fix and the review fixes): **Mac, Windows and Linux all passed.** Every job built the plugin, ran the parameter test and the 68 engine checks, and passed pluginval at strictness 5 on the VST3. The Mac job also passed `auval` and pluginval on the AU; the Linux job passed clap-validator.
