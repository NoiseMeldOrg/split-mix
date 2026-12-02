# Review: Phase 2, Sound engine

**Reviewed:** 2026-12-02
**Verdict:** pass with nice-to-haves
**Rounds:** 2

Round 2 rechecked the fixes in `5d42fe1` (Windows) and `8e4a866` (Level match and nice-to-haves). Level match now holds the level through Drive moves on both voices. I measured that myself against the input, at 48 and 44.1 kHz, and the new tests fail if the level curve is taken out. The Windows build works now, and CI passes on Mac, Windows and Linux. A Cab or Tone change on a pushed amp still moves the level for a few seconds (finding 13). That is a nice-to-have for this phase, but Michael may hear it.

## What was checked

### Round 2

- Must-fix 1 (Windows): `CMakeLists.txt:25-28` adds `NOMINMAX` on `WIN32` before JUCE and the engine, so it reaches every target. CI: see the CI line below.
- Must-fix 2 (Level match and Drive), read and measured:
  - At start, `BuiltInSounds::calibrate` measures each voice's trim, level curve (-72 to +6 dB, in 3 dB steps) and clean-amp correlation, through the K-weighting and the 2x12 cabinet. It runs inside the `BuiltInSounds` constructor, a function-local static. That static is first reached from `AmpStage::prepare` on the message thread, so the calibration never runs on the audio thread (`Engine.cpp:316` only reads it after `prepare`). It costs about 1 s, once per process: a 0.1 s render with `SplitMixRender` took 1.29 s in all.
  - Audio thread: the new per-sample work (`Engine.cpp:314-342`, `LevelMatch::gainAt`) is arithmetic on vectors sized in `prepare` (`Engine.cpp:145-151`), with nothing that allocates or locks. `g` is an `exp`, so it is never 0. `rho` is clamped to at least 0.1 in size before `1 / rho`. `roomPower` stays above 0 (its target is 1, `0.5 (g² + 1)` or `g²`) before its square root. `ampInputLevelDb` takes the log of `p + 1e-12`. A `malloc_logger` hook, with every setting changing including Pan, Width and Drive, counted **0 mallocs and 0 frees** at 48 kHz, 44.1 kHz, and 44.1 kHz with a mono output, and the output stayed finite.
  - My scenarios from round 1, output against input, K-weighted, in 100 ms windows (bars 0.3, 1.0 and 0.2, pink noise at -20 dBFS):

    | Scenario | Round 1 | Round 2, 48 kHz | Round 2, 44.1 kHz |
    |---|---|---|---|
    | Crunch, Drive 0 to +24 at once | -10.7 dB | -0.4 to +0.7 dB | -0.5 to +0.8 dB |
    | Crunch, Drive 0 to +24 by hand over 0.5 s, including the turn | -9.9 dB | -0.4 to +0.7 dB | -0.4 to +0.7 dB |
    | Crunch, Drive +24 to 0 at once | +4.7 dB | -1.3 to 0.0 dB | -1.2 to +0.1 dB |
    | Crunch, Drive +24 to 0 by hand | not run | -1.1 to 0.0 dB | -1.1 to +0.1 dB |
    | Clean, Drive 0 to +24 at once | +13.7 dB burst | -0.6 to +0.7 dB | -0.6 to +0.8 dB |
    | Crunch, default bars, Drive swung 0 to 18 dB by hand for 7 s | not run | -0.5 to +0.6 dB | -0.4 to +0.7 dB |
    | Stereo amp, crunch, Drive 0 to +24 at once | not run | -0.1 to +0.8 dB | -0.2 to +0.8 dB |
    | Crunch held at Drive +24 | not run | -0.6 to +0.1 dB | -0.7 to +0.3 dB |
    | Amp bar 0 to 100% at once | +3.2 dB | -0.2 to +0.4 dB | -0.2 to +0.4 dB |
    | Amp panel off, then on | -1.6 and +4.0 dB | -0.4 to +0.3 dB | -0.4 to +0.6 dB |
    | Amp off with the room loud | -2.1 dB | -0.3 to +0.6 dB | -0.1 to +0.6 dB |
    | Crunch +24, Cab 2x12 to Off | not run | **-5.9 dB**, still -1.0 dB after 7 s | **-5.8 dB**, still -1.2 dB after 7 s |
    | Crunch +12, Tone 0 to +1 | not run | **+2.3 dB**, within 1 dB after about 2.5 s | **+2.5 dB**, within 1 dB after about 3 s |

    In 25 ms windows every Drive and bar case stays within ±2.4 dB. A steady run with nothing changing already spreads ±1.9 dB in 25 ms windows, because 25 ms of noise is a short sample.
  - `testLevelMatchSteps`: it compares each 25 ms window of the changed run with a run that had the final settings from the start, on the same noise. That cancels most of the noise, so it measures what Level match adds. Taking the curve out (`voice.gainDbAt (at)` replaced by `0.0f`) makes 9 of these checks fail, with errors up to 10.7 dB, so the test guards the fix. The tolerances are honest. For a hand move, 1.5 dB on 25 ms windows is at least as strict as "about 1 dB" on a meter, and my 100 ms figures stay within 1.3 dB. The 2 dB for an instant 24 dB jump applies to the whole 2.5 s, which is stricter than the comment ("first moments") says. One gap: the "by hand" checks start at the end of the 0.5 s turn, so the turn itself is not checked (finding 14). My table covers it.
- Nice-to-haves the builder fixed:
  - 3: fixed (see the table).
  - 6: Pan and Width are fixed (`SmoothedValue` over 30 ms, `Engine.cpp:208-231`). Tone and Low cut still change their filters once per block.
  - 7: fixed, with a new check (Pan -1 and Width 0.3 on a mono output: worst error 0).
  - 8: fixed (`Engine.cpp:154-159`).
  - 10: fixed (no `__pycache__` in git, `.gitignore` covers it).
  - 12: `log.md` is committed now, but its "GitHub Actions" section still says "(filled in when the run ends)".
- Tests: `ctest --test-dir build-review --output-on-failure`: 2 of 2 passed (engine 68 of 68 checks, parameter list).
- Build: `cmake -S . -B build-review -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-review`: success, no warnings from `src/` or `tests/`.
- pluginval 1.0.4, strictness 10, in process, VST3 from `build-review`: SUCCESS.
- CI: run 46825907065 (commit `8e4a866`): success. Mac: success (build, ctest 2 of 2, pluginval SUCCESS, auval SUCCESS). Windows: success (build, ctest 2 of 2, pluginval SUCCESS; the build took about 23 minutes). Linux: success (build, ctest 2 of 2, pluginval SUCCESS, clap-validator 44 run, 34 passed, 0 failed, 1 warning, 9 skipped). The run for `5d42fe1` (46822906918) passed on Mac and Linux, but its Windows job was cancelled mid-build when `8e4a866` was pushed. Round 1 run 46820817066 failed on Windows.

### Round 1 (unchanged unless a finding says so)

- Brief items: all met except Level match on Drive (now fixed) and Pan on a mono output (now fixed). Three layers; two amp voices; two rooms; Level, Mute and Solo as in the mockup's `audible`; panels on and off, with clean feeding the room when the amp is off; Input before the split and Output after Level match; Low cut, Drive, Tone and three cabinets; Flip; mono or stereo amp; Pan and Width; bypass in time and without a click; Size, Distance and Tone; timing (0, 27 and 42 samples, set only in `prepareToPlay`); the room fed before the Amp bar, with clean added on request; extra outputs that add up to the mix; saved state with a decimal comma; aliasing measured with pictures.
- Not included, as the brief asks: no screen changes, no Quality setting, no user plugins or files, only test sounds made from code.
- The parameter list is unchanged since `ba71a04`, and the `parameter_list` ctest passes.
- Licenses: `THIRD_PARTY.md` matches the tree (NAM Core MIT, Eigen MPL 2.0, nlohmann/json MIT, AudioDSPTools MIT with the iPlug2 and WDL zlib notices). `content-permissions.md` lists all 7 test sound files.
- Deliberate breakage: a clean delay of 0 failed 2 checks, and a `new` in `processChunk` failed the allocation check. A `HeapBlock` in `processChunk` was not caught (finding 5).

## Findings

| # | Finding | Severity | Evidence | Status |
|---|---------|----------|----------|--------|
| 1 | The Windows build failed: `std::min (` was read as the Windows `min` macro. | must-fix | Round 1: CI run 46820817066, `error C2589` at `AmpStage.cpp(93,31)` and in the resampler headers. Round 2: `NOMINMAX` added at `CMakeLists.txt:25-28`. CI run 46825907065 (`8e4a866`): Windows build, ctest and pluginval all succeed. | fixed |
| 2 | Level match missed Drive moves on the crunch voice (-10.7 dB, +4.7 dB), and a Drive jump on the clean voice gave a +13.7 dB burst. | must-fix | Round 2: each voice's level curve, Drive's own ramp, and per-sample prediction. All Drive cases are now within -1.3 to +0.8 dB in 100 ms windows at 48 and 44.1 kHz (table above). `testLevelMatchSteps` fails 9 checks if the curve is removed. | fixed |
| 3 | Bumps of +3 to +4 dB when a bar jumps or the Amp panel comes back on. | nice-to-have | Round 2: Amp bar 0 to 100% gives -0.2 to +0.4 dB, and panel off and on gives -0.4 to +0.6 dB. | fixed |
| 4 | With the room loud, switching the Amp off dipped the level 2 dB for about a second. | nice-to-have | The builder left it open, but the room's new expected gain (`Engine.cpp:336-340`, target 1 when the amp is off) fixes it: -0.3 to +0.6 dB at 48 kHz, -0.1 to +0.6 dB at 44.1 kHz. | fixed (by the round 2 changes) |
| 5 | The allocation test counts only `operator new`, so `malloc` from JUCE's `HeapBlock` or Eigen, and every free, would go unseen. | nice-to-have | `tests/EngineTests.cpp:27-40`. Round 1 showed a `HeapBlock` in `processChunk` passing the test. The reviewer's `malloc_logger` hook found 0 mallocs and 0 frees in both rounds. | open (left on purpose) |
| 6 | Pan and Width ramped over one block. Tone and Low cut change their filters once per block without smoothing. | nice-to-have | Round 2: Pan and Width now ramp over 30 ms per sample. `DspHelpers.h:60-61` and `AmpStage.cpp:139` are unchanged. | partly fixed (Tone and Low cut open) |
| 7 | Pan changed the level on a mono output. | nice-to-have | Round 2: Pan and Width are set to neutral when `numOut == 1` (`Engine.cpp:208-213`), and `testMono` checks Pan -1 and Width 0.3: error 0. | fixed |
| 8 | `prepare` did not empty the IR mailboxes. | nice-to-have | Round 2: `Engine.cpp:154-159` clears both buffers and sets both states to `free` while the worker is stopped. | fixed |
| 9 | `getLevelMatchDb()` keeps its last value while Level match is off. | nice-to-have | Round 2: `publish()` still runs while it is off, so the number shows the gain Level match would use. The mockup hides it while off; phase 3 should too. | open (for phase 3) |
| 10 | A Python cache file was committed. | nice-to-have | Round 2: removed, and `__pycache__/`, `*.pyc` and `.venv/` are in `.gitignore`. | fixed |
| 11 | The resampler copies its `std::function` on every block. It fits the small buffer, so it does not allocate. | nice-to-have | `AmpStage.cpp:166`; `ResamplingContainer.h:168`. | open (left on purpose) |
| 12 | `log.md` was not committed, and its GitHub Actions section was empty. | nice-to-have | Round 2: committed in `8e4a866`, but the section at the end still reads "(filled in when the run ends)". | partly fixed |
| 13 | New in round 2: a Cab or Tone change on a pushed amp moves the level for several seconds. The level curve is measured through the 2x12 cabinet only, and the slow average went from 1.5 s to 3 s, so the correction takes twice as long. The locked details say Level match holds the level when the Tone controls and the Cab move. The phase 2 "Done when" names only the bars and Drive. | nice-to-have | Probe, crunch at Drive +24, Cab 2x12 to Off: -5.9 dB, still -1.0 dB 7 s later (-5.8 and -1.2 dB at 44.1 kHz). Crunch at Drive +12, Tone 0 to +1: +2.3 dB, within 1 dB after about 2.5 s. One way to fix it: measure the curve once per cabinet (4 per voice), and treat Tone's K-weighted gain as a known change, as Drive now is. | open |
| 14 | New in round 2: the "by hand" checks in `testLevelMatchSteps` start comparing when the 0.5 s turn ends, so the turn itself is never checked. The worst value is always reported at 0.500 s or just after. | nice-to-have | `tests/EngineTests.cpp`, `testLevelMatchSteps`: the loop starts at `changeAt + rampSeconds * rate`. The reviewer's probe covered the turn: within 0.7 dB in 100 ms windows. During the turn, compare against the input level instead. | open |
| 15 | New in round 2: an out-of-date comment. `LevelMatch.h:29` still says the measurements use 1.5 s; it is 3 s (`:35`). | nice-to-have | `src/engine/LevelMatch.h:29`, `:35`. | open |

## Notes for the user

- Both blockers are fixed, and nothing must-fix is open. Phase 2 passes, with nice-to-haves left for later.
- Drive now behaves: turning it from 0 to +24 on either voice, at once or by hand, keeps the level within about 1 dB. The 10 dB drop and the 14 dB burst are gone.
- What you may still hear: switching the Cab off with the amp pushed hard makes the mix about 6 dB quieter, and it creeps back over 7 seconds or so. A big Tone move does the same, smaller (about 2 dB). This is outside the phase 2 "Done when", which names only the bars and Drive. It is worth fixing before phase 3 puts Cab and Tone on the screen.
- Split Mix now measures its amp voices when it first starts, which adds about a second to the first load in a session.
- Still yours to check in Bitwig: the blend by ear, Level match by ear while you move the bars and Drive, a sharp click sounding like one click, and reopening a project.
- `build-review` was deleted after the review. No code was changed. The temporary probes and breakages were restored with `git checkout`.
