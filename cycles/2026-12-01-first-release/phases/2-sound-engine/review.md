# Review: Phase 2, Sound engine

**Reviewed:** 2026-12-02
**Verdict:** fail: must-fix open
**Rounds:** 1

Two things block the gate: the Windows build is broken, and Level match does not hold the level when Drive moves a long way on the crunch voice. Everything else in the brief is there and works. The engine is clean on the audio thread: I hooked every `malloc` and `free` and found none while sound plays.

## What was checked

- Brief items (PRD, phase 2, "What gets built"):
  - Three layers, one amp, the room after it: met (`src/engine/Engine.cpp:192-343`).
  - Built-in neural amp, two test voices: met (Test clean, Test crunch).
  - Built-in room, two test rooms: met (small room, hall).
  - Level, Mute and Solo per layer: met. The engine tests pass, and the rule is the same as `audible` in `design/mockup/kit.js`: Mute wins, and with any Solo only soloed layers play.
  - Amp and Room on and off, and with the amp off the room hears the clean sound: met. My probe: room output -45.5 dB with the amp off, the same with the Clean bar at 0.
  - Input, Output and Level match: Input and Output met (+6.00 dB and -6.00 dB, Input before the split, Output after Level match). Level match **not met** for large Drive moves on the crunch voice (finding 2).
  - Amp controls Low cut, Drive, Tone and Cab, with at least two cabinets: met (three cabinets).
  - Flip for Amp and Room: met.
  - Amp in mono or stereo, Pan and Width per layer: met, with one small gap on a mono output (finding 7).
  - Bypass in time and without a click: met. The test nulls to 3e-8. My probe toggled bypass on a 220 Hz sine: the largest step between samples was 0.0157, against 0.0144 for the sine itself, so no click.
  - Room Size, Distance and Tone: met.
  - Timing: met. 0 samples at 48 kHz, 27 at 44.1 kHz and 42 at 96 kHz, set only in `prepareToPlay` (`src/PluginProcessor.cpp:118`). A click through Clean and Amp lines up within 2 samples at 44.1 kHz.
  - Room fed before the Amp bar, with clean added on request: met. My probe: room output -41.0 dB at the defaults, still -41.0 dB with the Amp bar at 0 and with the Amp bar at 0 and muted, and -39.0 dB with "Amp and clean".
  - Extra outputs: met. They add up to the main mix exactly (error 0).
  - The session saves and comes back: the engine side is met (decimal comma test). The reopen in Bitwig is Michael's check.
  - Aliasing measured, with pictures, in `log.md`: met.
  - Not included, as the brief asks: no screen changes (`PluginEditor.*` unchanged), no Quality or oversampling setting, no user plugins or files, only test sounds made from code (`tools/test-sounds/`, nothing downloaded or recorded).
  - The parameter list is unchanged: `src/Parameters.cpp` has no diff since `ba71a04`, and the `parameter_list` ctest passes.
- Audio thread safety, read and tested:
  - A temporary hook on macOS's `malloc_logger` counted every `malloc` and `free` on the audio thread while every setting changed (voices, rooms, Size, Cab, stereo, Flip, Bypass, panels, Level match, Solo, Mute, Drive, Distance, feed): **0 mallocs and 0 frees** at 48 kHz, 44.1 kHz, and 44.1 kHz with a mono output.
  - The IR mailbox hand-over is sound: the worker fills the buffer only while the state is `free` (acquire) and publishes with `ready` (release); the audio thread does the reverse. JUCE's `Convolution::loadImpulseResponse (AudioBuffer&&)` moves the buffer into a fixed-size function and a lock-free FIFO, with no allocation unless its 1000-slot queue is full, which a one-slot mailbox and a 40 ms worker cannot reach.
  - The worker stops before `prepare` changes anything, and in `release` and the destructor. `prepare` at four rates in a row while IRs change, and two engines on two threads at once, ran without trouble.
  - `BuiltInSounds::get()` is a function-local static, so its first build is thread safe. NAM's registry is written only inside that first build, and later calls only read it.
  - NAM's `process` and the resampler can throw, and the resampler can write to `std::cerr`, but only when their own limits break. The engine keeps NAM's blocks at or under 8192 and the resampler's at or under 1024, so neither is reached in the tests or in pluginval.
- Deliberate breakage:
  - Clean delay forced to 0: 2 checks failed ("Clean alone ... at 44100 Hz", "a click ... lines up at 44100 Hz"). Restored.
  - `new int` in `processChunk`: the allocation check failed (562 and 516 allocations). Restored.
  - `juce::HeapBlock` in `processChunk`: **the allocation check still passed** (finding 5). Restored.
- Tests: `ctest --test-dir build-review --output-on-failure`: 2 of 2 passed (engine 52 of 52 checks, parameter list).
- Build: `cmake -S . -B build-review -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-review`: success, no warnings from `src/` or `tests/`.
- pluginval 1.0.4, `--strictness-level 10 --validate-in-process`, VST3 from `build-review`: SUCCESS.
- Licenses: `THIRD_PARTY.md` matches what is in the tree. NAM Core is MIT (Steven Atkinson), Eigen is MPL 2.0 with the BSD, Apache and MINPACK files listed, nlohmann/json is 3.12.0 (MIT), and AudioDSPTools is MIT. The iPlug2 and WDL zlib notices are at the top of `LanczosResampler.h`, `ResamplingContainer.h`, `WDL/ptrlist.h` and `WDL/heapbuf.h`. SIMDE is not used (`AUDIODSPTOOLS_SIMDE` is not set). All of these fit AGPLv3. `design/content-permissions.md` lists all 7 files in `resources/sounds/test/`.
- CI: run 46820817066 (commit `45ac5ba`). Mac: success (build, ctest, pluginval, auval). Windows: **failure** at Build (finding 1). Linux: success (build, ctest 2 of 2, pluginval SUCCESS, clap-validator 34 passed, 0 failed, 1 warning, 9 skipped). The run as a whole: failure.

## Findings

| # | Finding | Severity | Evidence | Status |
|---|---------|----------|----------|--------|
| 1 | The Windows build fails. MSVC reads `std::min (` and `std::max (` as the Windows `min` and `max` macros, because `NOMINMAX` is not set. | must-fix | CI run 46820817066, Windows job, step Build: `error C2589: '(': illegal token on right side of '::'` at `src/engine/AmpStage.cpp(93,31)`, `LanczosResampler.h(208,37)` and `ResamplingContainer.h(216,33)` and `(243,33)`. Fix: add `NOMINMAX` (and perhaps `WIN32_LEAN_AND_MEAN`) to `target_compile_definitions` in `split_mix_add_engine` in `CMakeLists.txt`, and run CI again. | open |
| 2 | Level match does not hold the level when Drive moves a long way on the crunch voice, and a Drive jump makes a loud burst. `Engine.cpp:270-273` passes a Drive move to Level match as a plain power change (+24 dB of Drive = +24 dB of amp). A squeezing amp gets nowhere near that louder, so Level match cuts too much and then corrects at the 1.5 s rate. Separately, the Drive ramp (30 ms, multiplicative, `AmpStage.cpp:152`) and the Level match ramp (50 ms, linear, `Engine.cpp:126`) have different shapes, so the louder amp arrives before the cut. The PRD's "Done when" asks for the level to stay within about 1 dB while Michael moves the levels and the Drive. The builder's test moves Drive only ±9 dB, slowly, on the clean voice (`tests/EngineTests.cpp:287`; `ampVoice` is 0 by default). | must-fix | A temporary probe at 48 kHz, pink noise at -20 dBFS, bars 0.3, 1.0 and 0.2, output against input in 100 ms windows: crunch voice, Drive 0 to +24 in one step: **-10.7 dB**, still -1.6 dB 5 s later. Crunch, Drive turned 0 to +24 over 0.5 s: **-9.9 dB**. Crunch, Drive +24 to 0: **+4.7 dB**, settling over about 4 s. Clean voice, Drive 0 to +24 in one step: **+13.7 dB** in the first 100 ms, then +3.6 dB. Crunch, Drive 0 to +6: within 1.3 dB. One way to fix it: measure each voice's Drive-to-loudness curve once at start (as `measureOutputTrim` already does at Drive 0) and pass that on instead of the plain dB, and move the prediction along the same ramp as the Drive. Add a test with the crunch voice, a step and a 0.5 s sweep of 24 dB. | open |
| 3 | Level match bumps up for about 50 ms when a bar jumps or the Amp panel comes back on. The bar and panel ramps are 30 ms and the Level match ramp is 50 ms, so the layer arrives before the cut. In phase 3 a tap on a bar's track makes exactly this jump. | nice-to-have | Probe: Amp bar 0 to 1 in one step: +3.2 dB in that 100 ms window. Amp panel off 3 to 6 s: -1.6 dB at off, **+4.0 dB** at on. `Engine.cpp:126`, `:290`, `:297-304`. The same ramp for both, or a per-sample gain from the ramped bars, would fix it, and it fits with the fix for finding 2. | open |
| 4 | With the room loud, switching the Amp off dips the level 2 dB for about a second, because the room's feed changes from amp to clean and Level match learns the new room level at the 1.5 s rate. | nice-to-have | Probe: bars 0.3, 0.5 and 1.0, Amp off at 3 s: -2.1, -1.4, -1.2, -1.2, -1.0 dB, then back within 1 dB, and within 0.2 dB after about 3 s. | open |
| 5 | The allocation test counts only `operator new`. JUCE's `HeapBlock` (used by `AudioBuffer`) and Eigen call `malloc` directly, and frees are not counted, so the check would miss them. The engine is clean today (0 mallocs and 0 frees with a full hook), but the guard is weaker than its name. | nice-to-have | `tests/EngineTests.cpp:27-40`. With `{ juce::HeapBlock<float> hb (4096); hb[0] = 1.0f; }` added to `processChunk`, "no memory taken while sound plays" still printed PASS with 0 allocations. On the Mac, hooking `malloc_logger` (from `libsystem_malloc`) and filtering by `pthread_self()` catches both. | open |
| 6 | Pan and Width ramp across one block, not about 30 ms, so with a 32 or 64 sample buffer a pan jump happens in under 1.5 ms and can click. Tone and Low cut change their filter settings once per block without smoothing. | nice-to-have | `Engine.cpp:173-185` (step = change / n), `DspHelpers.h:60-61`, `AmpStage.cpp:139`. `tech-stack.md` says every level change ramps over about 30 ms. | open |
| 7 | On a mono output, Pan still changes the level (up to -3 dB at a hard pan). The locked details say Pan and Width do nothing on a mono output. Level match hides it while it is on. | nice-to-have | `Engine.cpp:168-170` and `:327` (the halved sum of a panned layer). Use the centre pan when `numOut == 1`. | open |
| 8 | `Engine::prepare` does not empty the IR mailboxes. An impulse response built just before the audio stopped is loaded on the first block after `prepare`, and the worker then treats the current settings as built, so the wrong room or cab can stay until the next change. It is rare. | nice-to-have | `Engine.cpp:92-142`: the worker's `builtX` values are reset (`:139`), but `cabBox.state` and `roomBox.state` are not set back to `free`. Set both to `free` and clear their buffers in `prepare` while the worker is stopped. | open |
| 9 | `getLevelMatchDb()` keeps its last value while Level match is off, because `gainFor` is not called. | nice-to-have | `Engine.cpp:282`. The mockup hides the number while Level match is off (`kit.js`, `S.match&&L.gain!=null`). Phase 3 should do the same. | open (for phase 3) |
| 10 | A Python cache file is committed. | nice-to-have | `tools/test-sounds/__pycache__/test_amp.cpython-313.pyc` is in `git ls-files`. Add `__pycache__/` to `.gitignore` and remove the file from git. | open |
| 11 | `ResamplingContainer::ProcessBlock` takes its `std::function` by value, so it is copied on every block. The lambda (`this` plus an int, 16 bytes) fits the small buffer of libc++, libstdc++ and MSVC, so it does not allocate today. | nice-to-have | `AmpStage.cpp:41`, `:166`; `ResamplingContainer.h:168`. Keep the capture that small, and say so in a comment. | open |
| 12 | `log.md` is not committed (`git status` shows it untracked), its "GitHub Actions" section is empty, and its first line mentions "fixes after the review" before any review. | nice-to-have | `git status --short`. Fill it in with the real CI result after the Windows fix. | open |

## Notes for the user

- What blocks the go: the Windows build (a one-line fix in `CMakeLists.txt`, then a new CI run) and Level match when Drive moves a long way. Turning Drive from 0 to +24 on the crunch voice makes the plugin about 10 dB quieter for a few seconds. A jump in Drive on the clean voice gives a loud burst of about 14 dB for a tenth of a second. You may not hear this in Bitwig if you drag Drive slowly, but automation, presets and A and B will jump it.
- Everything else works as the PRD and the mockup say: Mute and Solo, the room hearing the amp before its bar, Amp off giving clean plus room, bypass in time and click-free, Input and Output dB for dB, and the extra outputs.
- Still yours to check in Bitwig: the blend by ear, Level match by ear, a sharp click sounding like one click, and reopening a project.
- The aliasing pictures and table are in `aliasing/`. The log says the 44.1 kHz figures are "within a few dB" of the 48 kHz ones. At 3 kHz they are 15 to 28 dB cleaner, which does not change the advice.
- The Quality setting is your call. The builder recommends none for version 1, and nothing in this review argues against that.
- `build-review` was deleted after the review. No code was changed. The temporary breakages were restored with `git checkout`.
