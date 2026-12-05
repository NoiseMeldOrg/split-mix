# Phase 5b Review: The A/B crossfader

## Verdict

**Round 1:** Has critical violations
**Round 2:** Warnings only (all 8 must-fix findings addressed; 6 fully verified, 2 have small edge-case follow-ups; 7 of 9 nice-to-have items resolved; all 4 `ctest` suites pass)

The core architecture of Phase 5b is well structured (dual-stage equal-power crossfading, per-side alignment pads, lock-free `AtomicParams`, non-destructive DAW automation of `ab_morph`, and a clean Candidate D UI). However, the audit found 8 must-fix defects across audio-thread realtime safety, thread synchronization, DSP correctness, hosted plugin morphing, and `MorphFader` interaction. All 8 should be fixed before shipping Phase 5b.

---

## Must-fix findings

### 1. Silent Side B permanently after `prepareToPlay` when `amp[1]` skips loading its built-in voice
- **Where:** `src/engine/Engine.cpp:63`, `src/engine/Engine.cpp:336-338`, `src/engine/Engine.cpp:149-155`, `src/engine/AmpStage.cpp:92-93, 162-166`
- **Why it matters:** In `Engine::prepare`, `loadBuiltInNow` for `s == 1` is `false` whenever Side B does not use `Source::builtIn` or whenever Side A and Side B share the same `ampVoice` (even if their cabinets differ). `AmpStage::prepare` then calls `builtInActive.reset()`, leaving `amp[1]` with a null NAM model. Immediately afterward, `IrWorker::setBuilt` sets:
  ```cpp
  b.ampVoice = (s == 0 || p.hasSideB) ? sounds.clampAmpChoice (side.ampVoice) : -1;
  ```
  Because `p.hasSideB` is `true`, `IrWorker` records `built[1].ampVoice` as already built even though nothing was loaded. Later, `IrWorker::run()` checks `av != b.ampVoice`, sees they match, and never builds the model. Side B outputs permanent silence in three common cases:
  1. A and B share a built-in amp voice with different cabinets (`cabA != cabB`), so `ampDiffers` is true and Side B runs `amp[1]` with `builtInActive == nullptr`.
  2. A and B start on the same built-in amp voice at `prepareToPlay`, and A later switches to a different voice or plugin while B stays on the original voice.
  3. B starts on a plugin or file at `prepareToPlay` and later switches back to its previously selected built-in amp voice via `useBuiltIn()`.
- **Concrete fix:** Compute `loadBuiltInNow` in `Engine::prepare` using the same cabinet-aware `sameBuiltInAmp` rule as `IrWorker::request` (`src/engine/Engine.cpp:35-39`), and pass `std::array<bool, 2> builtInLoaded` to `worker->setBuilt(...)` (or add `AmpStage::hasBuiltInVoice() const noexcept`) so `b.ampVoice` is set to `-1` whenever `amp[s]` holds no loaded built-in model.

### 2. `AmpStage::pollMailboxes()` leaves `activeTrim`, `activeSilenceOffset`, and DC blocker state stale on voice or capture swap
- **Where:** `src/engine/AmpStage.cpp:308-331`
- **Why it matters:** On an idle side (for example Side B while sitting at 0% morph), `pollMailboxes()` calls `builtInBox.take (builtInActive)` and `userBox.take (userActive)`, updating `activeVoice` and `userActive`. However, `activeTrim`, `activeSilenceOffset`, `dcPrevX`, and `dcPrevY` are only recalculated inside `if (activeSource != params.ampSource || activeStereo != params.ampStereo)`. When the idle side swaps to a different built-in voice or a different `.nam` capture file without changing `ampSource` or `ampStereo`, `activeTrim` remains the previous voice's trim. Built-in trims span from `5.44` (Tweed combo) to `0.10` (High gain stack), a 35 dB difference. Morphing to Side B then blasts audio up to +35 dB too loud (or -35 dB too quiet) with a DC pop on entry.
- **Concrete fix:** Track `bool swapped = false;` whenever `builtInBox.take(...)` or `userBox.take(...)` succeeds, increment `++swaps` when `swapped` is true, and recompute `activeTrim`, `activeSilenceOffset`, `dcPrevX`, and `dcPrevY` whenever `swapped || activeSource != params.ampSource || activeStereo != params.ampStereo`.

### 3. Audio-thread parameter races and side cross-contamination during side switches, lazy Side B creation, and state/preset loads
- **Where:** `src/PluginProcessor.cpp:1066-1083`, `src/PluginProcessor.cpp:1144-1163`, `src/PluginProcessor.cpp:1468-1474`, `src/PluginProcessor.cpp:2228-2235`
- **Why it matters:** There are four related race windows between the message thread and `readParams()` on the audio thread:
  1. **`finishHearSide` (`PluginProcessor.cpp:1149-1162`):** `applySideParams(newSide)`, `syncKnobsToHost()`, and `snapAbMorphToSide(sideIndex)` rewrite all APVTS parameters while `heardSide` still points to `oldSide`. During those blocks, `readParams()` fills `oldSide` from the half-written / `newSide` APVTS values, causing `oldSide`'s `Engine` stage and `IrWorker` to receive `newSide`'s amp voice, cab, room model, and levels before the 30 ms switch fade finishes.
  2. **`ensureSideB` atomic publication order (`PluginProcessor.cpp:1081-1082`):** `sideBCreated.store (true, std::memory_order_release)` runs before `updateEngineSlots()`. Between those lines, the audio thread observes `hasSideB == true` while `sides[1]->atomicSource`, `atomicPlays`, `cabFileReady`, `atomicSamePlugin`, and `atomicSharedLinkMask` still hold stale defaults.
  3. **Async plugin loading on Side B (`PluginProcessor.cpp:1066-1081`):** `ensureSideB()` publishes `sideBCreated = true` immediately even when `b.slot(i).load(...)` is asynchronous (`Status::loading`). `atomicPlays` is `false` while loading, so dragging `MorphFader` or automating `ab_morph` past 50% switches `eff.ampOn`/`eff.roomOn` to `false` and drops the slot to silence until loading finishes (contrary to the `sideBReady` contract in `plan.md`).
  4. **`restoreSlots` and `applyPresetPayload` (`PluginProcessor.cpp:1468-1474, 2228-2235`):** `heardSide` and `sideBCreated` are stored before `restoreOneSide (1 - h, ...)` populates the unheard side's `atomicParams` and slot atomics (which includes GZIP unpacking and plugin creation). The audio thread can read the old preset's `atomicParams` against the new preset's `heardSide` and `ab_morph`.
- **Concrete fix:**
  1. Add `std::atomic<int> liveParamSide { 0 }` (`0` = Side A from APVTS, `1` = Side B from APVTS, `-1` = both sides from `atomicParams`). In `finishHearSide` and `applyPresetPayload`, populate both sides' `atomicParams`, set `liveParamSide.store (-1, std::memory_order_release)`, rewrite APVTS and sync knobs, refresh `newSide.atomicParams` if `syncKnobsToHost()` moved any knob, and then publish `heardSide` and `liveParamSide.store (sideIndex, std::memory_order_release)`.
  2. Populate all of `sides[1]`'s slot atomics (`updateSideAtomics`, `atomicSamePlugin`, `atomicSharedLinkMask`) before publishing `sideBCreated` / `sideBReady` with `std::memory_order_release`. Gate `e.hasSideB` in `readParams()` on `sideBReady` (true only when `sideBCreated` is true and neither Side B slot is in `Status::loading`).
  3. In `restoreSlots` and `applyPresetPayload`, run `restoreOneSide (1 - h, ...)` and update slot atomics before publishing `sideBCreated`/`sideBReady` and `liveParamSide`.

### 4. Synchronous 4096-sample WaveNet inference spike on the audio thread when a morph settles at 0% or 100%
- **Where:** `src/engine/AmpStage.cpp:230-266`, `src/engine/Engine.cpp:555, 729-730, 744-745`
- **Why it matters:** Whenever `morphSmooth` finishes ramping back to 0% or 100% during live playback, `Engine::processChunk` calls `amp[0].clearAudioState()` or `amp[1].clearAudioState()` on the audio thread. `clearAudioState()` synchronously runs `8 * 256 = 2048` samples on both channels (4096 samples total, even when `activeStereo` is `false`; and up to 8192 samples on `resetPending`). Running 85 to 170 ms of WaveNet neural inference (especially for heavy user Standard `.nam` captures) inside a single 64-sample or 128-sample callback (1.3 to 2.7 ms budget) violates realtime predictability and causes audible xruns right at the end of every morph.
- **Concrete fix:** In `AmpStage::clearAudioState()`, clear filters, cab convolution, resamplers, and DC blocker state immediately, and set a counter (`flushRemaining = 2048`) instead of running 8 chunks in one block. Drain at most 1 chunk (`<= 256` samples) per idle audio block inside `pollMailboxes()`, and only on the channels that ran (`activeStereo ? 2 : 1`).

### 5. Hard click when `amp[1]` lazily receives its first built-in NAM model while active
- **Where:** `src/engine/AmpStage.cpp:344-355`
- **Why it matters:** If the user sits at 100% (B) on an identical built-in amp and changes B's built-in voice, `ampHandGain` switches `activeSingleAmp` from 0 to 1 in 15 ms, before `IrWorker` finishes constructing `amp[1]`'s NAM model (50 to 100 ms later). While waiting, `amp[1]` outputs silence with `switchGain == 1.0f`. When `builtInBox` becomes ready, line 344 takes `builtInActive` immediately (`|| builtInActive == nullptr`) with `switchGain` still at `1.0f` and without incrementing `swaps`. Output jumps instantaneously from 0.0 to full signal (clicking), and `LevelMatch` misses the swap.
- **Concrete fix:** When line 344 takes a model while `activeSource == Source::builtIn` and `builtInActive` was previously `nullptr`, fade it in cleanly (`switchGain.setCurrentAndTargetValue (0.0f); switchGain.setTargetValue (1.0f);`) and increment `++swaps`.

### 6. `HostedSlot` morph-knob state corruption on mid-morph save, relaxed memory ordering race, and stale AU callbacks
- **Where:** `src/host/HostedSlot.cpp:597-626, 768-795, 882-897, 1071-1074, 1314-1318, 1386-1418`, `src/PluginProcessor.cpp:574-602, 661, 2115`
- **Why it matters:** Four coupled issues affect same-plugin linked-knob morphing:
  1. **Mid-morph project/preset save corrupts linked DAW knobs on reload:** During mid-morph, `HostedSlot::process()` writes the morphed value (e.g. 50%) into both hosted plugin instances. Saving a project (`getStateInformation`) or preset (`capturePresetPayload`) while mid-morph snapshots that 50% value into the saved plugin blobs. On reload, `HostedSlot::resolveLink` (`HostedSlot.cpp:882-891`) reads `p->getValue()` (50%) and overwrites the active side's DAW knob, permanently replacing Side A's 20% with 50%.
  2. **Stuck `morphDriving` if the slot stops processing:** `clearMorphKnobs()` only sets `morphDriveMask = 0` and relies on the next `HostedSlot::process()` call to restore `morphRestoreValues` and clear `morphDriving`. If `ampOn`/`roomOn` turns off, transport stops, or `Engine` stops calling `process()` on the idle side before that block runs, `morphDriving[k]` stays `true` and the plugin stays stuck at the mid-morph value. `load()` and `unload()` also never reset `morphDriving`, `morphJustEnded`, `morphQuietActive`, or `morphQuietUntil`.
  3. **Memory ordering and stale AU callback race (`HostedSlot.cpp:1071-1074, 1407-1416`):** `morphQuietActive`, `morphJustEnded`, `lastMorphSent`, and `morphDriving = false` are all written with `memory_order_relaxed`. On ARM64, `morphDriving = false` can become visible before `morphQuietActive = true`. Furthermore, the `std::abs (value - lastMorphSent) < 0.01f` check fails to drop earlier queued AU run-loop notifications from mid-morph (e.g. `0.5` arriving after `restoreVal = 0.2`), causing stale AU callbacks to overwrite the DAW knob and dirty state.
  4. **Unsmoothed morph cutoff (`PluginProcessor.cpp:574`):** `midMorph` checks unsmoothed `params.morph` instead of the engine's smoothed morph, so snapping A/B from 50% jumps linked knobs immediately on block 0 before the 30 ms fade completes.
- **Concrete fix:**
  - When loading a saved project/preset (`resolveLink` with `quiet` / `fromProject`), sync the plugin to the restored DAW knob value instead of letting the plugin's state overwrite the DAW knob (or restore each side's real knob values into its plugin before snapshotting state on save).
  - Reset all morph atomics in `HostedSlot::load()` and `unload()`, and handle deferred restoration if `morphDriving` is still set while idle.
  - Publish `morphQuietActive.store (true, std::memory_order_release)` before `morphDriving.store (false, std::memory_order_release)` and use `memory_order_acquire` in `audioProcessorParameterChanged`. During the 200 ms `morphQuietActive` window, ignore callbacks for that linked knob unless `pluginGestureBegan` fired.
  - Drive linked-knob morphing from the smoothed morph trajectory (or keep driving until `morphSmooth` reaches 0 or 1).

### 7. Linear crossfade used instead of equal-power when A and B share an amp plugin but use different cabinets
- **Where:** `src/engine/Engine.cpp:584-607`
- **Why it matters:** When Side A and Side B hold the same amp plugin with identical unlinked state (`ampSamePlugin == true`) but different cabinets (for example 1x12 on A, 4x12 on B), `ampDiffers` is `true` and `ampSamePlugin` is also `true`. Line 607 sets `const bool ampLinearFade = ampSamePlugin;`, so `Engine` crossfades linearly `(1 - m) * A + m * B` instead of equal-power `cos`/`sin`. Different cabinet IRs are phase-incoherent, causing an audible ~3 dB dip at 50%.
- **Concrete fix:** Change line 607 to `const bool ampLinearFade = ampSamePlugin && ! ampDiffers;` (and line 611 to `const bool roomLinearFade = roomSamePlugin && ! roomDiffers;` for symmetry).

### 8. `MorphFader` jumps when releasing Shift mid-drag and breaks standard mouse double-click reset
- **Where:** `src/ui/Widgets.cpp:951-963, 981-990, 1009-1025`
- **Why it matters:**
  1. **Shift mid-drag jump (`Widgets.cpp:981-990`):** While Shift is held, `mouseDrag` uses relative fine deltas (`curValue + dx / 400.0f`). Releasing Shift mid-drag falls back to absolute `valueAtX (e.position.x)`, causing `ab_morph` to jump instantaneously to the pointer's X coordinate. This breaks the zero-jump Shift mid-drag invariant enforced on `Tile` and `Fader`.
  2. **Broken mouse double-click reset (`Widgets.cpp:951-963, 1009-1025`):** Clicking the track away from the handle sets `moved = true` in `mouseDown`. In `mouseUp`, `if (moved) { syncEndSide(); return; }` returns early without recording `lastTap`. A normal mouse double-click anywhere more than 1 px from the handle never resets to A (the user has to triple-click).
- **Concrete fix:**
  - After any initial `mouseDown` click-to-jump, use relative delta `dx / span * (e.mods.isShiftDown() ? 0.25f : 1.0f)` in `mouseDrag` (or switch to relative delta once Shift has been held during the drag), so toggling Shift mid-drag produces zero jump.
  - Separate `bool dragged = false;` from the `mouseDown` click-to-jump so `lastTap` is still recorded on non-dragged clicks and a standard double-click resets to A.

---

## Nice-to-have findings

1. **Resamplers not reset on double `prepareToPlay` at the same sample rate (`src/engine/AmpStage.cpp:97-119`):** If a host calls `prepareToPlay` twice at the same sample rate and block size, `rateChanged` is `false` and `resamplers[0..1]` keep stale ring-buffer samples. Add an `else` branch that calls `r->reset()` on non-null resamplers.
2. **Floor guard on `roomPower` before division (`src/engine/Engine.cpp:1022-1024`):** `roomUnscale[i] = 1.0f / std::sqrt (roomPower)` has no lower floor like `ampUnscale`. Use `std::sqrt (juce::jmax (roomPower, 1.0e-8f))` so extreme custom captures at -24 dB Drive can never produce `Inf`/`NaN`.
3. **Stale bubble value when scrolling or arrow-keying a `Tile` mid-morph (`src/ui/Widgets.cpp:278-281`):** `Tile::showBubble()` calls `text()`, which returns the previous `displayOverride` while `!pressed` until the next 30 Hz `Screen::tick()`. Use `valueText (info, param.real())`, matching `Fader::showBubble()` and `MixBars::showBubble()`.
4. **Undo stack asymmetry on `MorphFader` endpoint release and reset (`src/ui/Widgets.cpp:934, 1003, 1011, 1017`, `src/PluginProcessor.cpp:1028`, `src/ui/Sheets.cpp:483-487`):** Dragging `MorphFader` from A to 100% records the step on Side A's stack and then switches `editSide` to B where Undo is disabled; Option-click / double-tap reset suppresses history (via `snapAbMorphToSide`), whereas Reset inside the A/B Morph sheet records an undo step.
5. **Unmorphed Pan text beside morphed Level under `MixBars` (`src/ui/MixBars.cpp:209-213`):** While mid-morph, the label under each bar displays morphed `shownLevel (k)` alongside unmorphed `params.pan[k].real()`.
6. **Duplicate `heardSide.load()` in `processBlock` (`src/PluginProcessor.cpp:377, 573`):** `readParams()` and the morph-knob loop each load `heardSide` independently, so a concurrent side switch can cause them to disagree for one block.
7. **Full-screen `repaint()` at 30 Hz during `ab_morph` automation (`src/ui/Screen.cpp:949, 1080`):** Including `abMorph` in `stateSignature()` repaints the entire 960x736 `Screen` on every 0.1% step of automated morphing, even though only `morphValue` and the two unit header notes need repainting (`MorphFader`, `Tile`, `Fader`, and `MixBars` already repaint incrementally).
8. **Per-side room tail calculation in `getTailLengthSeconds()` (`src/PluginProcessor.cpp:2490-2495`):** `sideTail` starts from `engine.getRoomTailSeconds()` (already the max of A and B) before adding `side.amp.getTailSeconds()`, slightly over-reporting when Side A has a long built-in room and Side B has a long amp plugin with a short room.
9. **Linear crossfade on modulated `roomSamePlugin` reverbs (`src/engine/Engine.cpp:611`):** Two instances of a reverb plugin with free-running modulation/random phase are uncorrelated, so linear crossfading can dip up to 3 dB at 50%. Worth listening for during Bitwig/Reaper verification.

---

## What is done well

- **DAW parameter rules and backwards compatibility:** `ab_morph` is appended at the very end of `createLayout()` and `allIdsInOrder()` with `phase5bVersion = 4`, golden files each gained exactly one appended line, `stateVersion` bumps cleanly to 5, and v4 projects/presets with `heard="B"` migrate cleanly to `ab_morph = 100%`.
- **Automation-friendly architecture:** Automating `ab_morph` from a DAW or MIDI CC never rewrites the other 51 DAW parameters, preventing automation lane conflicts in Bitwig and Reaper.
- **Per-side latency alignment before crossfading:** `ampPad[0..1]` and `roomPad[0..1]` pad each side independently to `max(ownA, ownB)` before equal-power summing, keeping reported latency constant and impulse alignment exact across mismatched plugin delays (64 vs 256 samples).
- **Single-instance fast path and idle CPU gating:** Identical non-plugin slots run stage 0 only across the full morph (zero +3 dB bump, zero Side B CPU), and different slots stop running the idle stage once `morphSmooth` settles at 0% or 100%.
- **Level match blended amp curve math:** Sample-by-sample `sqrt((wA*gA)^2 + (wB*gB)^2)` and weighted correlation blending `(wA*gA*rhoA + wB*gB*rhoB) / max(g, 1e-4f)` with `rho` floor guards keep loudness steady across full multi-bar morphs without `NaN` or divide-by-zero risks.
- **Realtime hygiene in `Engine::process` and `MidiRouter`:** Zero heap allocations (verified by the allocation-counting test), zero locks, `ScopedNoDenormals`, and raw-byte MIDI decoding.
- **Candidate D UI layout and accessibility:** Clean four-column layout matching the locked mockup geometry, all new interactive controls meet the >= 44 pt touch-target rule without overlapping slop regions, keyboard focus order stays intact, and help text plus tile sheet (exact steps, Reset to A, continuous CC MIDI learn) are wired consistently.

---

## Round 2 verification

### Verdict

**Warnings only**

All 4 `ctest` suites (`engine`, `ui`, `host`, `parameter_list`) pass after the Round 1 fixes, including the new regression tests for Findings 1, 2, 6, and 8. Six of the 8 must-fix findings are completely resolved without regressions. Two fixes (Findings 3 and 6) resolve the primary defects cleanly but leave small edge-case issues worth tightening before final sign-off.

### Must-fix verification table

| # | Round 1 finding | Status | Verification notes |
|---|---|---|---|
| 1 | Silent Side B after `prepareToPlay` when `amp[1]` skips built-in load | **Verified** | `Engine::prepare` (`src/engine/Engine.cpp:336-348`) now uses the same cabinet-aware `sameBuiltInAmp` rule as `IrWorker::request`, and `IrWorker::setBuilt` (`src/engine/Engine.cpp:64`) gates `b.ampVoice` on `amp[s].hasBuiltInVoice()`. Verified by regression test in `tests/EngineTests.cpp:1600-1663`. |
| 2 | Stale `activeTrim`, `activeSilenceOffset`, and DC blocker in `AmpStage::pollMailboxes()` | **Verified** | `AmpStage::pollMailboxes` (`src/engine/AmpStage.cpp:285-309`) tracks `voiceSwapped`, increments `swaps`, recalculates `activeTrim`, `activeSilenceOffset`, `dcPrevX`, and `dcPrevY`, and resets `flushRemaining`. Verified by voice 0 -> 5 regression test in `tests/EngineTests.cpp:1634-1662`. |
| 3 | Audio-thread parameter races on side switch, lazy Side B creation, and state/preset loads | **Mostly verified (warning)** | `liveParamSide` (`-1` while rewriting APVTS) and `sideBReady` (published with `memory_order_release` after slot atomics) eliminate the original races in `finishHearSide`, `ensureSideB`, `restoreSlots`, `applyPresetPayload`, and `applyBuiltInPreset`. One edge case introduced: see Warning 2 below (`sideBReady` drops to `false` when loading an AUv3 on Side B while already on Side B). |
| 4 | Synchronous 4096-sample WaveNet inference spike on audio thread at morph settle | **Verified** | `AmpStage::clearAudioState` (`src/engine/AmpStage.cpp:221-241`) clears linear state immediately and schedules `flushRemaining = 2048` on `flushChannels = activeStereo ? 2 : 1`. `AmpStage::pollMailboxes` (`src/engine/AmpStage.cpp:311-345`) drains at most one 256-sample chunk per idle callback and updates `dcPrevX`/`dcPrevY`. |
| 5 | Hard click when `amp[1]` lazily receives its first built-in NAM model while active | **Verified** | `AmpStage::process` (`src/engine/AmpStage.cpp:364-385`) updates `activeTrim`, `activeSilenceOffset`, `dcPrevX`, `dcPrevY`, increments `swaps`, and fades `switchGain` from `0.0f` to `1.0f` over 15 ms when `wasNull` is true. |
| 6 | `HostedSlot` mid-morph save corruption, relaxed memory ordering, and stale AU callbacks | **Mostly verified (warning)** | `getStateForProject`/`refreshCache` skip snapshotting during `isMorphActiveOrQuiet()`, `resolveLink` keeps restored DAW knobs authoritative when `fromProject` is true (verified in `tests/HostTests.cpp:1586-1599`), `morphQuietActive` uses release/acquire ordering before clearing `morphDriving`, stale AU callbacks are dropped during the 200 ms quiet window, `timerCallback` handles deferred restore, and `processBlock` tracks smoothed morph. See Warnings 1, 3, and 4 below for remaining edge cases. |
| 7 | Linear crossfade when A and B share an amp plugin with different cabinets | **Verified** | `Engine.cpp:619, 623` now compute `ampLinearFade = ampSamePlugin && ! ampDiffers` and `roomLinearFade = roomSamePlugin && ! roomDiffers`, using equal-power crossfade and RMS `LevelMatch` blending whenever cabinets differ. |
| 8 | `MorphFader` Shift mid-drag jump and broken mouse double-click reset | **Verified** | `MorphFader::mouseDrag` (`src/ui/Widgets.cpp:984-988`) uses relative `dx / span * (Shift ? 0.25 : 1.0)` throughout, and `mouseDown`/`mouseUp` separate `dragged` from single-click jump so double-clicking anywhere on the track resets to A. Verified by regression tests in `tests/UiTests.cpp`. |

### Nice-to-have items resolved

7 of 9 nice-to-have items from Round 1 were resolved:
- **Resolved (1):** Resamplers now call `reset()` in the `else` branch of `AmpStage::prepare` (`src/engine/AmpStage.cpp:120-125`).
- **Resolved (2):** `roomPower` floor guard `juce::jmax (roomPower, 1.0e-8f)` added before `std::sqrt` (`src/engine/Engine.cpp:1034`).
- **Resolved (3):** `Tile::showBubble()` now uses `valueText (info, param.real())` (`src/ui/Widgets.cpp:280`).
- **Not changed (4):** Undo stack asymmetry on `MorphFader` endpoint release and reset remains as designed.
- **Resolved (5):** `MixBars::setDisplayLevels` now accepts morphed pan values and displays `shownPan (k)` beside `shownLevel (k)` (`src/ui/MixBars.cpp:209-212, 276-297`, `src/ui/Screen.cpp:991-1001`).
- **Resolved (6):** `readParams (&liveSide)` now returns one consistent `liveParamSide` snapshot shared by the morph-knob loop (`src/PluginProcessor.cpp:377-379, 579-601`).
- **Resolved (7):** `abMorph` removed from `Screen::stateSignature()`; `Screen::tick()` incrementally repaints only `morphValue` and the two unit header strips when text changes (`src/ui/Screen.cpp:941-951, 1017-1031`).
- **Resolved (8):** `Engine::getRoomTailSeconds (int side)` added and used per side in `SplitMixProcessor::getTailLengthSeconds()` (`src/engine/Engine.cpp:246-249`, `src/PluginProcessor.cpp:2537`).
- **Deferred (9):** Modulated `roomSamePlugin` linear crossfade left for Bitwig/Reaper listening verification as suggested.

### Remaining warnings and recommended follow-ups

1. **Non-atomic cross-thread race on `morphDriveMask` and `morphWasDrivenMask` (`src/host/HostedSlot.h:235-236`, `src/host/HostedSlot.cpp:602, 772, 847-860, 1271-1296, 1380-1394, 1459-1482`):**
   - `resetMorphState()` writes plain `uint8_t morphDriveMask = 0; morphWasDrivenMask = 0;` on the message thread inside `load()` and `unload()` (before `install(nullptr)` and before `atomicSharedLinkMask` is cleared), while the audio thread reads and writes both fields in `setMorphKnobs`, `clearMorphKnobs`, and `process`. In addition, when `timerCallback()` performs deferred restore on an idle slot, `morphWasDrivenMask` stays set on the audio thread so `clearMorphKnobs` keeps re-arming `morphRestorePendingMask` every block.
   - **Fix:** Make `morphDriveMask` and `morphWasDrivenMask` atomic (or signal a `std::atomic<bool> morphResetRequested` from `load()`/`unload()` after `install(nullptr)`), and clear the corresponding bit in `morphWasDrivenMask` once `timerCallback()` completes a deferred restore.

2. **`sideBReady` drops to `false` during an async AUv3 load on Side B (`src/PluginProcessor.cpp:902, 928, 380-382`):**
   - `updateEngineSlots()` writes `sideBReady.store (hasB && ! bLoading, release)`. If the user is already editing/hearing Side B (`heardSide == 1`, `ab_morph == 100%`) and loads an async AUv3 into Side B (or restores a project with `heard="B"` and an AUv3 on Side B), `sideBReady` drops to `false`, forcing `readParams()` to set `e.hasSideB = false` and `e.morph = 0.0f`. Audio temporarily morphs all the way to Side A until the AUv3 finishes loading.
   - **Fix:** Only gate `sideBReady` on `! bLoading` during initial lazy Side B creation while `heardSide == 0` (for example, keep a `bool sideBInitLoading` flag set only by `ensureSideB()` and cleared once `! bLoading`). Once Side B is active, `sides[1]->atomicPlays[i]` already mutes just the loading slot cleanly.

3. **1-block overshoot when jumping morph from 0% to mid-range on same-plugin linked knobs (`src/PluginProcessor.cpp:585-589`):**
   - `const float effectiveM = smoothMid ? sm : params.morph;` sends `params.morph` (e.g. `0.5`) on block 0 while `sm` is still `0.0`, then jumps back down to `sm` (around `0.15`) on block 1 and ramps back up to `0.5`.
   - **Fix:** Drive `morphed[k]` directly from `sm` (`const float effectiveM = sm;`).

4. **Stale `cachedState` / `applyState` path on rapid mid-morph saves (`src/host/HostedSlot.cpp:238-250, 809`):**
   - `HostedSlot::applyState()` calls `resolveLinks (*owned)` with `preferHostKnobs = false`, and `setActive (false)` does not flush `refreshCache()` when `stateDirty` is true. If a user edits a linked knob on Side B, switches to Side A within 500 ms (before `cacheAfterMs`), and saves mid-morph, `cachedState` can still hold the pre-edit value and overwrite the restored DAW knob on `applyState` or `syncKnobsToHost`.
   - **Fix:** Pass `preferHostKnobs = true` in `HostedSlot::applyState()` and call `refreshCache()` in `setActive (false)` when `stateDirty.load()` and `! isMorphActiveOrQuiet()`.

5. **Minor 30 ms startup fade-in when `Engine::prepare` starts at `morph == 100%` with identical A/B built-in amps (`src/engine/Engine.cpp:407-408`):**
   - `activeSingleAmp` initializes to `1` whenever `initMorph >= 0.9999f`, even when `sameBuiltInAmp` is true (so `amp[1]` skipped loading and `wantSingleAmp` is `0`). Initializing `activeSingleAmp = (initMorph >= 0.9999f && ! sameBuiltInAmp) ? 1 : 0;` avoids the initial 15 ms silence + 15 ms handoff ramp.

### Post-Round-2 warning fixes (builder follow-up)

All 5 warnings above were fixed in the final Phase 5b commit:
1. `morphDriveMask` and `morphWasDrivenMask` in `src/host/HostedSlot.h/.cpp` are now `std::atomic<uint8_t>`, and `timerCallback()` clears the restored bit in `morphWasDrivenMask` when a deferred idle restore completes.
2. Added `sideBInitialLoading` in `src/PluginProcessor.h/.cpp` so `sideBReady` only waits on `! bLoading` during initial lazy Side B setup while `heardSide == 0`.
3. Linked-knob morphing in `src/PluginProcessor.cpp` now drives `morphed[k]` directly from the smoothed `sm` value (no 1-block overshoot).
4. `HostedSlot::applyState()` now passes `preferHostKnobs = true`, and `HostedSlot::setActive (false)` flushes `refreshCache()` when `stateDirty` is set outside the morph/quiet window.
5. `Engine::prepare()` initializes `activeSingleAmp = (initMorph >= 0.9999f && ! sameBuiltInAmp) ? 1 : 0;`.

Re-verified with a clean Release build (zero compiler warnings), `ctest` (4 of 4 passing), `scripts/install-local.sh`, and `scripts/check-local.sh` (`pluginval` 1.0.4 strictness 10 on VST3 and AU, plus `auval -v aumf Spmx Nmld`).
