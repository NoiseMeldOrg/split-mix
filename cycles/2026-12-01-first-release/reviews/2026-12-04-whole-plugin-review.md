# Split Mix: whole-plugin review for mixing engineers

**Reviewed:** 2026-12-04
**Build measured (`mixcheck.py`):** installed `Split Mix.vst3` (`~/Library/Audio/Plug-Ins/VST3/Split Mix.vst3`, built from `e0fdf02` / `044f35b`)
**Engine binary measured (`t0` through `t6b`):** `SplitMixRender` (built from `480f9d1`)
**Code read:** `HEAD 480f9d1` plus inspection of uncommitted Level match catch-up changes (reported separately in section 8)
**Independent reviews merged:** Sound and DSP (measurements + code), DAW and Host (`host-review/report.md`), Screen and Workflow (`screen-review/report.md`), plus black-box `mixcheck.py` (`2026-12-04-mixcheck.json`)
**Companion skills used:** `juce-review`, `audio-dsp-review`, `audio-numerics-review`

## 1. Verdict

1. **Not ready for a paying client's mix session today, but the foundation is genuinely strong.**
2. **Memory and 96 kHz audio quality stop a pro session first:** one copy takes ~260 MB today (~640 MB with the 6 approved amps), and at 96/192 kHz the amp's rate converter lets ultrasonic tones fold straight into the audible band at -0.5 dB while leaving Clean and Amp 2 to 3 samples out of phase (up to +12.4 dB comb-filter shift).
3. **Session safety stops bounces second:** one NaN/Inf input sample permanently kills output, `getTailLengthSeconds()` stays fixed at 3 s when rooms can ring 11 to 12 s, `reset()` leaks old reverb at -52.5 dBFS, and picking a "missing" plugin again wipes its saved settings.
4. **One pre-1.0 decision cannot wait:** the three choice parameter lists (`Built-in amp`, `Built-in room`, `Amp cab`) cannot grow after 1.0 without shifting saved VST3 and CLAP automation unless padded now.
5. **The core architecture is solid:** zero audio-thread locks or allocations, spotless latency-compensated bypass (-180 dB null, click-free), safe preset I/O, clean out-of-process scanning, and a clear left-to-right screen layout. Most fixes are small to medium.

## 2. Scorecard

| Area | Source | Mark | The one fact behind it |
|---|---|---|---|
| Gain staging and headroom | Sound | needs work | Clean/Amp unity is good, but Cab Off passes -56 dBFS DC on silence (up to -7.2 dBFS at Drive +24), and Room is +3.9 dB louder at 96 kHz than 48 kHz. |
| Latency, phase and bypass | Sound + mixcheck | needs work | Bypass is spotless (-180 dB null, click-free), but at 44.1/88.2/96 kHz Amp arrives 2 to 3 samples behind Clean, creating -7.7 to +12.4 dB comb shifts. |
| Nonlinearity, resampling and aliasing | Sound + mixcheck | broken at >48 kHz | At 48 kHz aliasing is clean (-112 dBc at Drive 0), but at 96/192 kHz `LanczosResampler` has no anti-aliasing filter: 45 kHz folds into 3 kHz at -0.5 dB and narrow clicks vanish between samples. |
| Robustness (bad input, blocks) | Sound + mixcheck | broken | One NaN, +Inf, or `1e30` sample permanently latches output to NaN. With Level match on, block size 64 vs 512 differs by -32.1 dB. |
| Convolution, tails and offline bounce | Sound + DAW | needs work | Reported tail is hardcoded to 3 s (approved Stairwell is 11.15 s), `reset()` leaks -52.5 dBFS reverb, and offline bounces lag behind automated Room/Cab changes. |
| Total recall and parameters | DAW | needs work | State format is solid, but choice lists cannot grow after 1.0 without breaking VST3/CLAP automation, `stateVersion` is unread for newer sessions, and re-picking a missing plugin wipes its settings. |
| Threads and audio safety | DAW | good | Zero locks, allocations, waits, or logging found in our audio thread code. |
| Scale: 20 instances (memory, CPU, files) | DAW + mixcheck | broken (memory) | +260 MB per instance today (~640 MB with 6 approved amps) fails 20-copy sessions. CPU is 5.96% of one core at 48 kHz; bypassed copies do not sleep; two shared files lack inter-process locks. |
| Screen, meters and workflow | Screen | needs work | Clear signal-flow layout, but Shift mid-drag jumps values up to 4x, meters lack dB scales and latched peak hold, and there is no quick reset on bars, typed entry, blind A/B flip, or preset Revert. |
| Contrast and accessibility | Screen | needs work | Light-theme clip peak is 2.1:1 contrast (dark red on charcoal), and screen readers get control names without values or toggle states. |

## 3. Top findings (ranked, verified)

### 1. DEFECT | CONFIRMED (MEASURED + READ IN CODE): One copy takes ~260 MB today (~640 MB with approved amps)
- **What is wrong:** `AmpStage` loads every built-in amp voice on both stereo channels per instance, and `BuiltInSounds.h:25` sizes every NAM layer buffer for `maxAmpBlock = 8192` samples even though the engine chunks at 1024 samples.
- **Why a mixing engineer cares:** Twenty instances require ~5 GB today and ~12.8 GB once all 6 approved amps ship, causing swapping or session load failures on 16 to 32 GB machines.
- **Evidence:** `mixcheck.py` measured **+260.1 MB RSS** on first VST3 load (`2026-12-04-mixcheck.json`). Direct A/B benchmark with `SplitMixRender` measured **223.8 MB** at `maxAmpBlock = 8192` vs **69.5 MB** at `maxAmpBlock = 1024` (same audio within 0.00048 peak). Code: `src/engine/BuiltInSounds.h:25`, `src/engine/AmpStage.cpp:80-83`.
- **Recommended fix:** Lower `maxAmpBlock` to 1024 (or 512, dropping memory ~3 to 6x immediately). Later, load only the active voice lazily or share immutable weights across voices if needed.
- **Effort:** small. **Sessions, IDs, order:** no change.

### 2. DEFECT | CONFIRMED (MEASURED + READ IN CODE): 96 kHz and 192 kHz sessions suffer full-volume ultrasonic fold-back and dropped transients
- **What is wrong:** `NeuralAmpModelerCore`'s `ResamplingContainer` uses a `LanczosResampler` without an anti-aliasing low-pass prefilter when downsampling above 48 kHz.
- **Why a mixing engineer cares:** Any synth or bright source in a 96 kHz session produces harsh metallic aliasing even on the Clean amp at Drive 0 dB, and narrow drum/synth transients falling between decimated samples disappear from Amp and Room.
- **Evidence:** `t2_aliasing.py` Part B: at 96 and 192 kHz, a 45 kHz sine folds to 3 kHz at **-0.5 dB** (40 kHz folds to 8 kHz at -2.5 dB). `t2b_aliasing_saw.py`: a clean sawtooth (harmonics to 44 kHz) at 96 kHz produces **-23.5 to -34.8 dB** aliasing at Drive 0 dB (55 dB worse than 48 kHz). `t2c_click_at_96k.py`: 1-sample impulses between even samples vanish. Code: `libs/NeuralAmpModelerCore/Dependencies/AudioDSPTools/dsp/ResamplingContainer/ResamplingContainer.h:133`.
- **Recommended fix:** Band-limit above ~21 to 22 kHz before downsampling when `hostRate > 48 kHz`, or replace `ResamplingContainer` with a proper anti-aliased linear-phase resampler (such as r8brain or a polyphase FIR).
- **Effort:** medium. **Sessions, IDs, order:** no change.

### 3. DEFECT | CONFIRMED (MEASURED + READ IN CODE): Parallel Clean + Amp comb-filters at 44.1, 88.2, and 96 kHz
- **What is wrong:** `ResamplingContainer::GetLatency()` returns only its pre-population buffer count (27 at 44.1 kHz, 42 at 96 kHz), omitting 2 to 3 samples of filter group delay. Clean is delayed by the reported number, leaving Amp late relative to Clean.
- **Why a mixing engineer cares:** Mixing Clean and Amp in parallel is Split Mix's core job. A 2 to 3 sample offset turns a 44.1 or 96 kHz mix into a sharp comb filter that sounds totally different from 48 kHz.
- **Evidence:** `t1_alignment.py`: Amp arrives **+1.92 samples (+43.5 us) late at 44.1 kHz**, **+2.84 samples at 88.2 kHz**, and **+3.00 samples (+31.3 us) late at 96 kHz**. `t1b_alignment_check.py`: Clean + Amp (Cab off) has a **-7.66 dB notch at 8 kHz** at 44.1 kHz; default settings (Cab 2x12, 70%/60%) shift by **-4.74 dB at 3 kHz and +12.37 dB at 4 kHz**. Shifting Clean later by 2 samples (44.1) or 3 samples (96) reduces the error to ~0.01 to 0.57 dB. Code: `ResamplingContainer.h:141-142`, `src/engine/AmpStage.cpp:97`.
- **Recommended fix:** Measure or compute the exact round-trip group delay of the resampler (ideally together with fixing Finding 2) and report/align to that exact integer delay.
- **Effort:** small (offset calibration) to medium (with Finding 2). **Sessions, IDs, order:** no change.

### 4. DEFECT | CONFIRMED (MEASURED): One NaN, +Inf, or `1e30` sample permanently kills the plugin output
- **What is wrong:** `Engine::process()` does not sanitize incoming audio samples before feeding filters, neural captures, convolutions, and Level match.
- **Why a mixing engineer cares:** If any upstream synth or plugin emits a single bad sample on patch change or overload, the Split Mix track goes permanently dead (NaN) for the rest of the session until reloaded. Even a single +40 dBFS (`100.0`) spike shifts Level match by +1.74 dB for seconds.
- **Evidence:** `mixcheck.py`: `nan_inf_spike_finite_during = False`, `nan_inf_spike_recovers_finite = False`. `t6_robustness.py`: one NaN, +Inf, or `1e30` sample at 1.0 s leaves all remaining 480,768 samples non-finite (both Level match on and off).
- **Recommended fix:** At the start of `Engine::process()`, replace non-finite input samples with `0.0f` and clamp extreme spikes (for example `+/-16.0f`, +24 dBFS) before any DSP or detector sees them.
- **Effort:** small. **Sessions, IDs, order:** no change.

### 5. DEFECT | CONFIRMED (READ IN CODE): Choice lists (`Built-in amp`, `Built-in room`, `Amp cab`) cannot grow after 1.0
- **What is wrong:** The three choice lists are JUCE `AudioParameterChoice` parameters normalized as `index / (N - 1)` in VST3 and CLAP (and CLAP does not mark them stepped). Adding one amp or room in v1.1 shifts existing automation points onto the wrong item.
- **Why a mixing engineer cares:** Updating Split Mix would silently change the amp or room in archived client sessions. Once v1.0 ships, this cannot be fixed without breaking old automation.
- **Evidence:** `src/Parameters.cpp:222, 230, 247-248`, `libs/clap-juce-extensions/src/wrapper/clap-juce-wrapper.cpp:1413-1435`, `tests/parameters.golden.txt` entries 24, 27, 32.
- **Recommended fix:** Before 1.0, either pad the three choice lists to a fixed size (e.g. 16) with hidden spare entries clamped in the engine and set `CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE`, OR declare the lists frozen for life and add future sounds via a new parameter.
- **Effort:** small to medium. **Sessions, IDs, order:** IDs and order stay; one-time golden update allowed only before 1.0.

### 6. DEFECT | CONFIRMED (MEASURED + READ IN CODE): Room reverb is +3.9 dB louder at 96 kHz than 48 kHz
- **What is wrong:** `RoomStage` loads room IRs with JUCE `Convolution::Normalise::yes`, which normalises RMS after resampling to the host sample rate. Doubling the rate doubles IR length and adds ~+3.9 dB of room level.
- **Why a mixing engineer cares:** Switching a project from 48 kHz to 96 kHz (or delivering stems at 96 kHz) floods the mix with nearly 4 dB more reverb.
- **Evidence:** `t5b_room_tail.py`: small room Size 50% measures **-14.0 dB** at 48 kHz vs **-10.1 dB** at 96 kHz (+3.9 dB); hall Size 100% measures **-13.9 dB** at 48 kHz vs **-10.0 dB** at 96 kHz (+3.9 dB). Code: `src/engine/RoomStage.cpp`.
- **Recommended fix:** Normalise the IR in `shapeRoom` at its source rate with a host-rate-independent scale factor (preserving Stretch energy) and load with `Normalise::no`.
- **Effort:** small. **Sessions, IDs, order:** makes >48 kHz sessions match 48 kHz; no ID/order change.

### 7. DEFECT | CONFIRMED (MEASURED + READ IN CODE): Tail length is hardcoded to 3 s, and `reset()` never clears tails or restarts hosted VST3s
- **What is wrong:** `getTailLengthSeconds()` starts from a fixed `3.0 s` regardless of room IR length, Size, Stretch (up to 12 s), or Distance. Split Mix does not override `reset()`, `HostedSlot::release()` is empty, and `prepareLive` re-calls `prepareToPlay` on active VST3s (which JUCE's VST3 wrapper skips as a no-op).
- **Why a mixing engineer cares:** Offline bounces with "Include Audio Tail" cut off long rooms (the approved Stairwell IR is 11.15 s). Old reverb leaks back into the start of a bounce, after toggling Room off/on, or after switching A/B. A hosted VST3 that changes delay only after a restart stays out of time with Clean.
- **Evidence:** `mixcheck.py`: after `reset()`, residual reverb AC peak leaks at **-52.5 dBFS**. Code: `src/PluginProcessor.cpp:391-394, 2074-2084`, `src/host/HostedSlot.cpp:354-373, 1127-1167`, `juce_VST3PluginFormatImpl.h:2327-2331`.
- **Recommended fix:** Expose real built room IR duration atomically from `Engine` and report `roomTail + distance + cab + hostedTails`. Override `reset()` to flag the audio thread to clear delay lines and convolutions (keeping Level match memory), clear stages after fade-to-off, and call `releaseResources()` before `prepareToPlay()` inside `HostedSlot::prepareLive`.
- **Effort:** small (tail) + medium (`reset()` and hosted VST3 restart). **Sessions, IDs, order:** no change.

### 8. DEFECT | CONFIRMED (READ IN CODE): Picking the same plugin again for a "missing" or "failed" slot wipes its saved settings
- **What is wrong:** When a session opens with a missing or failed plugin, Split Mix preserves `projectState`, but tapping that plugin in "Your plugins" calls `loadPlugin()` (`PluginProcessor.cpp:1323`) with an empty state, overwriting `projectState` (`HostedSlot.cpp:578-582`).
- **Why a mixing engineer cares:** Moving a session to another studio (or rescanning after a fresh install) and clicking the installed plugin silently resets it to factory defaults; one save destroys the song's amp tone.
- **Evidence:** `src/ui/Sheets.cpp:754`, `src/PluginProcessor.cpp:1284-1325`, `src/host/HostedSlot.cpp:578-582`.
- **Recommended fix:** In `loadPlugin()`, if the slot is missing or failed and the selected plugin matches the saved name and manufacturer, pass the kept `projectState` and knob links to `load()`. Auto-retry missing slots when a scan finishes.
- **Effort:** small. **Sessions, IDs, order:** no change.

### 9. DEFECT | CONFIRMED (READ IN CODE): Pressing or releasing Shift mid-drag jumps the value up to 4x
- **What is wrong:** `Tile::mouseDrag` (`Widgets.cpp:304`) and `Fader::mouseDrag` (`Widgets.cpp:706`) multiply total drag distance from `mouseDown` by the current Shift multiplier (`0.25` vs `1.0`).
- **Why a mixing engineer cares:** Dragging Output gently with Shift to +2.7 dB and lifting Shift one millisecond before the mouse button jumps Output to +10.6 dB: a dangerous blast to studio monitors.
- **Evidence:** `src/ui/Widgets.cpp:304, 706`; `design/mockup/kit.js:796, 850`.
- **Recommended fix:** Track `lastY` and accumulate incremental `delta * factor` on each `mouseDrag` in both the mockup and plugin.
- **Effort:** small. **Sessions, IDs, order:** no change.

### 10. DEFECT | CONFIRMED (MEASURED): DC offset on Amp with Cab Off (-56 dBFS on silence, -7.2 dBFS at Drive +24)
- **What is wrong:** Asymmetric neural amp captures produce a steady DC offset that passes directly to the output whenever Cab is Off (and partially through Cab at 44.1 kHz).
- **Why a mixing engineer cares:** DC offset eats headroom, clicks on edits/fades, and skews downstream compressors and limiters.
- **Evidence:** `t3b_dc.py`: with Cab Off, `Test clean` outputs **-56.0 dBFS DC on silence** and **-7.2 dBFS DC on a 0 dBFS sine at Drive +24**; at 44.1 kHz, Cab 2 still passes **-36.5 dBFS DC** at Drive +24.
- **Recommended fix:** Add a 5 Hz 1st-order DC blocker immediately after the amp capture stage.
- **Effort:** small. **Sessions, IDs, order:** no change.

### 11. DEFECT | CONFIRMED (MEASURED): Level match output varies with DAW buffer size and block alignment
- **What is wrong:** Level match updates its gain step once per `processChunk` call rather than on a fixed sample cadence.
- **Why a mixing engineer cares:** Mixing at buffer size 64 and bouncing at 512 or 2048 (or sliding a region by 100 samples) produces a measurably different gain curve.
- **Evidence:** `mixcheck.py`: block size 64 vs 512 differs by **-32.07 dB** (2048 vs 512 by **-45.18 dB**). `t6b_block_position.py`: with Level match off, block shifts null to **-135 dB**; with Level match on, a 100-sample shift differs by **-25.8 dB**.
- **Recommended fix:** Advance Level match's step/update on a fixed sample hop (e.g. every 256 samples) inside `LevelMatch::process`, independent of `processBlock` size.
- **Effort:** small to medium. **Sessions, IDs, order:** no change.

### 12. DEFECT | CONFIRMED (READ IN CODE + SEEN IN PICTURE): Clip peak contrast in light theme is 2.1:1
- **What is wrong:** `Ui.cpp:199` uses `p.red` (`#B4262C` in light theme) inside the charcoal value window (`#2B2E36`), giving 2.1:1 contrast instead of the mockup's `#FF7A7F` (5.4:1).
- **Evidence:** `src/ui/Ui.cpp:199`, `src/ui/Theme.cpp:21, 111`, vs `design/mockup/kit.css:383`.
- **Recommended fix:** Use `#FF7A7F` for warning values inside dark/charcoal value windows in both themes.
- **Effort:** small.

### 13. FRICTION | CONFIRMED (READ IN CODE): DAW integration and session hygiene gaps
- **Undo overwrites unrelated automation (`History.cpp:111, 139`, `PluginProcessor.cpp:1641-1656`):** Undo restores every parameter that differs from the full snapshot, disarming Bitwig automation lanes that moved meanwhile. Fix: store and restore only the parameters touched by that gesture/group. (Medium)
- **Offline bounces lag automated Room/Cab changes (`Engine.cpp:42-48`, `PluginProcessor.cpp:355`):** Background IR worker wakes every 40 ms on wall time and `setNonRealtime` is not overridden. Fix: override `setNonRealtime`, pass it to hosted slots (including `kAudioUnitProperty_OfflineRender` for AU), and wait synchronously for IR updates when non-realtime. (Medium)
- **Hosted plugins with read-only meter parameters keep marking the project changed (`HostedSlot.cpp:1019-1032`):** Count parameter changes only for automatable parameters (`isAutomatable()`). (Small)
- **Forward compatibility (`PluginProcessor.cpp:490, 584-631`):** `stateVersion` is written but never checked on load, and unknown `<PARAM>` entries are stripped. Fix: warn when `stateVersion` is newer than this build and preserve unknown `<PARAM>` tags except dead `amp_low_cut`. (Small)
- **Inter-process file locking (`PluginList.cpp:449-473`, `HostedSlot.cpp:443-559`):** `Split Mix plugins.xml` and `Split Mix loading.txt` lack `InterProcessLock`, so multi-process hosts (like Bitwig's per-plugin host) can lose scan results or leave false crash markers. (Small)
- **Other DAW items (lower priority / post-1.0):** save measured amp plugin curve in state so 20 copies do not re-measure on session open; share/cap undo state byte size; let bypassed copies sleep after tail decay; drop duplicate parameter unit labels (`70% %` in some VST3 hosts); use `stopThread(-1)` instead of `stopThread(2000)` on `IrWorker`.

### 14. FRICTION | CONFIRMED (READ IN CODE + SEEN IN PICTURES): Daily mixing ergonomics on screen
- **Meters lack a dB scale and latched peak hold (`Widgets.cpp:417-542`, `MixBars.cpp:71-74`):** Add printed dB ticks (`0, -12, -24, -48`) on In/Out (and matching unnumbered ticks on Mix bars), latch peak hold in 0.1 dB steps until tapped, and label the peak readout clearly. (Medium, mockup first)
- **Quick reset and typed values (`Widgets.cpp:329, 711`, `Sheets.cpp:441`):** Add Option/Cmd-click reset on every control and double-click reset on In/Out; allow clicking a sheet value to type a number via `SearchBox`'s key path. (Small + medium)
- **Hold-to-open-sheet fires on mouse (`Widgets.cpp:286, 342`):** Limit the 550 ms hold timer to touch/pen only; mouse already has right-click. (Small)
- **Blind A/B flip and preset Revert (`Screen.cpp:368`, `Presets.cpp:571`):** Clicking the active half of A/B should flip sides so you can compare eyes-closed; add a "Revert" action beside "Edited" in Presets; make "Save as new" open inline rename immediately. (Small)
- **Bypass toast covers the header (`Screen.cpp:403-408`):** Remove the 5 s toast for Bypass clicks (the gray bars and button already show bypass). (Small)
- **Scroll wheel (`Widgets.cpp:372, 727`, `MixBars.cpp:131`):** Respect `wheel.isReversed`, halve step size, and support Shift for fine wheel steps. (Small)
- **Accessibility and small polish:** Expose toggle states and `AccessibilityValueInterface` values to screen readers (medium); add hold-to-repeat on sheet `-`/`+` buttons and show Width under bars when != 100%; add pointer hover/resize cursors; bump light-theme Mix gray slightly for 4.5:1 contrast.

## 4. What is already good (do not break)

- **Audio thread safety:** zero allocations, locks, or waits in `processBlock`, `Engine`, `AmpStage`, `RoomStage`, `SlotSwitch`, `HostedSlot`, and `MidiRouter`.
- **Bypass:** latency-compensated, nulls to **-180.0 dB** at 44.1, 48, and 96 kHz, toggles click-free (`1.03x` tone step), and excluded from presets, A/B, and undo.
- **48 kHz sound quality:** clean aliasing at Drive 0 (**-112.5 dBc** at 5 kHz), quiet silence floor (**-180 dBFS AC**, **-110.2 dBFS DC** with Cab on), bit-exact repeatable renders, and clean left-to-right routing.
- **State and file safety:** `SMX1` bounds/unpack checks, decimal-comma handling, atomic preset writes with platform Trash, out-of-process crash-safe scanning, and zero network access (`JUCE_USE_CURL=0`).
- **Clear UI:** left-to-right signal order, real units under every control, non-jumping In/Out faders, Level match handover to Output without a jump, Help mode, Blend history view, and keyboard-safe space bar.

## 5. Roadmap ideas (new features, not defects)

1. Copy A to B and B to A.
2. Lock Input and Output while browsing presets.
3. Optional RMS / LUFS loudness readout beside peak on In and Out.
4. Compact view (hide display) so 100% fits 720p laptop screens.
5. Mono check button for checking Clean/Amp/Room phase in mono.
6. "Save as my default" for new instances.
7. Optional dB-scaled mix faders (unified handle + meter scale).
8. Hold a modifier to link Amp and Room bars while preserving their ratio.
9. Search and favorites in the preset list.

## 6. Measurements summary (`mixcheck.py` on installed `Split Mix.vst3`)

Saved to `cycles/2026-12-01-first-release/reviews/2026-12-04-mixcheck.json`.

| Metric | Measured value | Bar | Status |
|---|---|---|---|
| First load time | 1191.4 ms | < 1000 ms | warn |
| First load RSS delta | +260.1 MB (2 test voices) | < 100 MB | **fail** |
| Latency / bypass null (44.1 kHz) | reported 27, bypass 27 (null -180.0 dB) | 0 diff, < -100 dB | pass (bypass); **fail** (Amp parallel +1.92 samp in `t1`) |
| Latency / bypass null (48 kHz) | reported 0, bypass 0 (null -180.0 dB) | 0 diff, < -100 dB | pass |
| Latency / bypass null (96 kHz) | reported 42, bypass 42 (null -180.0 dB) | 0 diff, < -100 dB | pass (bypass); **fail** (Amp parallel +3.00 samp in `t1`) |
| Bypass toggle click | max step 0.01483 (1.03x 440 Hz tone) | < 3x | pass |
| 5 kHz aliasing at -6 dBFS (48 kHz, default) | -112.52 dBc peak / -105.22 dBc sum | < -60 dBc | pass (48 kHz); **fail** (96 kHz ultrasonic fold-back in `t2`) |
| Silence DC / AC noise (48 kHz, Cab 2) | -110.2 dBFS DC / -180.0 dBFS AC | < -80 / < -100 dBFS | pass (Cab on); **fail** (Cab off -56 dBFS in `t3b`) |
| Stereo L/R swap diff | -27.43 dB | asymmetric room IR | expected (stereo room) |
| Block-size diff (64 / 2048 vs 512) | -32.07 dB / -45.18 dB | < -60 dB | **fail** (Level match chunking) |
| Tail (-60 / -90 dBFS, default small room) | 0.17 s / 0.30 s | <= reported 3.0 s | pass (small room); **fail** (11.15 s Stairwell / Stretch) |
| AC peak after `reset()` | -52.5 dBFS | < -100 dBFS | **fail** (no `reset()`) |
| Odd blocks / +12 dBFS / denormals | finite = True | True | pass |
| NaN / +Inf spike recovery | during = False, recovers = False | recovers = True | **fail** |
| CPU (48 kHz, stereo, bs 512) | 16.8x realtime (5.96% of 1 core) | < 15% | pass |

## 7. What could not be checked

- **Live DAWs beyond Phase 5 notes:** No DAW was driven during this review. Real-host behaviors of `reset()`, tail cut, offline rendering, and Undo fighting Bitwig/Reaper/Logic automation lanes are verified in JUCE/wrapper source and marked accordingly.
- **Windows, Linux, LV2, and real touch:** Not run on Windows or Linux hardware here (CI covered builds and validators).
- **VoiceOver / screen readers and real hardware MIDI controllers:** Code-read only.
- **The 6 approved final sounds bundled in the binary:** Measured against the current 2 in-house test voices (`e0fdf02` / `480f9d1`). Re-run `mixcheck.py` and `t2_aliasing.py` once the approved sounds are bundled.

## 8. Note on the uncommitted Level match catch-up changes

Before this whole-plugin review started, uncommitted work was in progress in the working tree to make Level match catch up faster after Tone, Filter, Cab, Room, and plugin changes (`lm-v3.txt`: 108/108 checks passed; `pluginval` strictness 10 passed).

One verified catch from reviewing that diff (`src/PluginProcessor.cpp:324`):
- `e.soundStamp` mixes in `slotChanges`, which also increments on pure UI actions (opening a hosted plugin window, starting/canceling knob Link, showing a toast message). That can trigger a needless Level match catch-up (up to ~3.7 dB wobble on punchy hits).
- **Fix before committing Level match:** remove `slotChanges` from `soundStamp` (keeping `h` plus `heard.amp.getSoundChangeCount()` and `heard.room.getSoundChangeCount()`), and bump `soundChanges` inside `HostedSlot::applyState()` and on user file/cab loads.
