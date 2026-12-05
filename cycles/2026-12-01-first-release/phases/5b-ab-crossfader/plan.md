# Phase 5b plan: The A/B crossfader

## For Michael (the short part)

**What you get in Phase 5b**

- Four clean full-height columns below the header (window stays 960 by 736): full-height **IN** and **OUT** rails (`104 x 656`) bookending the plugin, a `338 x 96` **A/B Morph** panel directly above **AMP** and **ROOM**, and the `330 x 96` **Scope/Blend** display directly above **MIX**. A/B moves out of the header so the Preset bar has more room.
- A new DAW parameter, **"A/B morph"** (`ab_morph`, 0% = A to 100% = B), that Bitwig, Reaper, and any other DAW can automate, plus MIDI learn (continuous CC) from the A/B Morph sheet.
- Smooth morphing between A and B:
  - Continuous controls slide smoothly (Input, Output, Clean/Amp/Room bars, Pan, Width, Filters, Drive, Tone, Size, Distance, Stretch, and the 8 linked knobs when A and B use the same plugin).
  - Where A and B differ in a slot (two amp plugins, two room plugins, two built-in amps, cabinets, rooms, or files), both run in parallel, sample-aligned to the larger delay, and crossfade at equal power. Both run only while the fader is between 0% and 100%; at full A or full B only one runs, so zero extra CPU is spent at the ends.
  - Switches (Flip, On/Off, Mono/Stereo, Room hears, Mute, Solo, Level match) switch at 50% with the usual 30 ms fade.
  - Level match stays steady through a morph, blending both amps' level curves so there is no loudness jump.
- Live morphed screen: while the fader is between A and B, the bars and continuous tiles glide live to show what you hear. The Amp and Room slot headers (plugin name, Open plugin, Cab, Flip, On/Off) stay on the active side (A or B, highlighted on the A/B panel), and show `"with <other>"` in the panel note when the two sides use different sounds.

**Your locked choices (2026-12-04)**

1. **Placement:** Full-height `IN` and `OUT` panels (`104 x 656`) extending up to the header; `338 x 96` **A/B Morph** panel directly above `AMP`/`ROOM` (with `A/B MORPH` heading, crisp `A` / `42%` / `B` value pill, and `[A] [crossfader] [B]` row); `330 x 96` **Scope/Blend** display directly above `MIX`. A and B move out of the header. Window stays 960 by 736.
2. **Mid-morph display:** Bars and continuous knobs glide live between A and B; slot headers and switches stay on the active side (A or B) with `"with <other>"` in the panel note when slots differ. Touching a bar or knob edits the active side; tapping A or B jumps the fader to 0% or 100%.
3. **Room throw faders:** Saved for a small **Phase 5c** right after Phase 5b (before Phase 6 installers), with Amp throw 100% and Clean throw 0% by default so existing presets sound unchanged.

**Choices I made for you (tell me if any is wrong)**

- **Blind A/B flip preserved:** At full A (0%) or full B (100%), tapping the already-active side button still flips to the other side, just like Phase 5. While mid-morph, tapping A or B snaps the fader to that side (0% or 100%).
- **DAW automation never overwrites your other parameters:** Automating `"A/B morph"` from 0% to 100% never rewrites the other 51 DAW parameters, so Bitwig automation lanes never conflict or turn red.
- **Equal-power vs single-instance:** When A and B use the exact same amp voice/file/plugin + cab (or the exact same room IR + size/stretch, or the same plugin with identical unlinked state), only one copy runs during the morph, avoiding a +3 dB coherent volume bump in the middle and saving CPU.
- **Presets and projects:** State version bumps to 5 (backwards-compatible with v1..v4). Projects and presets save `ab_morph` alongside A and B. Moving `"A/B morph"` in the UI marks the preset Edited; Undo/Redo covers `ab_morph` just like any other sound control.

---

## For the building agent

### Context

Phase 5b of `cycles/2026-12-01-first-release`. PRD section "Phase 5b: The A/B crossfader" (`prd.md` lines 433 to 455).
Done when (PRD): In Bitwig, Michael sets A with one amp plugin and one room plugin, and B with another amp plugin and another room plugin. He automates "A/B morph" from A to B over eight bars and hears a smooth change: no click, no jump in level with Level match on, and no shift in timing.

Rules that bite here:
- Mockup first (`design/mockup/`), rebuilt and photographed before any C++ UI code.
- New DAW parameter goes at the end of `src/Parameters.cpp` with version hint 4 (`phase5bVersion = 4`); append 1 line only to `tests/parameters.golden.txt` and `tests/au-order.golden.txt`.
- Zero locks, zero allocations, zero file I/O on the audio thread.
- Add files to git by path only, never `git add -A`.

### 1. Mockup (first, before any C++ code)

Files: `design/mockup/kit.css`, `design/mockup/kit.js`, `design/mockup/1-plugin.body.html`, `design/mockup/4-daw-midi-gestures.body.html`, `design/mockup/5-screens-and-flows.body.html`, `design/README.md`, rebuilt `design/mockup/built/*.html`.

- **Header:** Remove `.ab` from `.hicons`. Let `.preset` expand cleanly (`max-width: 340px`). Toast center moves to `397.7px`.
- **Four full-height columns (`.grid`, `height: 656px`, `104px 338px 330px 104px`):**
  - Col 1 (`24, 68, 104, 656`): `IN` panel extending up to the header (taller fader/meter track).
  - Col 2 (`140, 68, 338, 656`): `A/B Morph` panel (`140, 68, 338, 96`) with `A/B Morph` heading + crisp `A`/`42%`/`B` value pill `.mval` on top, and `[A] [horizontal crossfader] [B]` below, followed by 12px gap and `Amp` / `Feed` / `Room`.
  - Col 3 (`490, 68, 330, 656`): `Scope / Blend` display (`490, 68, 330, 96`) directly above the `Mix` panel (`490, 176, 330, 548`).
  - Col 4 (`832, 68, 104, 656`): `OUT` panel extending up to the header.
- **Interactive mockup behavior:**
  - `S.abm` (`0..1`, default `0`), `abStore` holds full snapshots of A and B.
  - Dragging `.mfad` morphs continuous values visually in real time (`lv`, `input`, `output`, `afilt`, `drive`, `atone`, `rfilt`, `size`, `dist`, `stretch`), updates the Amp/Room panel `.meta` to `"with <other name>"` when A and B differ in that slot, and switches active side on release at `0` or `1`.
  - Right-click or touch hold on `.mfad`, or tap on `.mval`, opens `ctlSheet('abm')` (exact +/- 1% steps, Reset to A, MIDI learn).
  - Add `H.abm` help text; update `H.ab`.
- Take screenshots with `design/mockup/shot.py` into `phases/5b-ab-crossfader/screenshots/` (Screen light, Screen dark, mid-morph with different plugins, Soft dark, A/B Morph sheet) and show Michael before touching C++.

### 2. DAW parameter & MIDI learn

- `src/Parameters.h` / `src/Parameters.cpp`:
  - `inline constexpr int phase5bVersion = 4;`
  - `id::abMorph = "ab_morph"`, name `"A/B morph"`, range `0.0f` to `100.0f`, step `0.1f`, default `0.0f`, label `"%"`, `percentText` / `firstNumber`.
  - Appended at the very end of `createLayout()` and `allIdsInOrder()`.
  - Update `tests/parameters.golden.txt` and `tests/au-order.golden.txt` (1 appended line each, 52 parameters total).
- `src/Midi.h` / `src/Midi.cpp`:
  - Add `{ id::abMorph, "A/B morph", Kind::continuous }` (`numControls` becomes 26). Continuous CC learn works automatically.
- `src/History.*`:
  - `ab_morph` is a normal sound parameter (recorded in Undo/Redo and marks preset Edited). Exclude `ab_morph` when capturing/applying per-side `Side::params` (just like `id::bypass`), because `ab_morph` sits *across* A and B rather than inside one side!

### 3. Dual-side lock-free snapshots & HostedSlot morphing

- `src/engine/EngineParams.h`:
  - Split into `SideEngineParams` (everything that belongs to one side: continuous controls, switches, sources, voices, cab, latencies) plus top-level shared/morph fields on `EngineParams`:
    - `SideEngineParams side[2]` (A and B)
    - `float morph = 0.0f` (`0.0` = pure A, `1.0` = pure B)
    - `bool sideBReady = false` (false before Side B is created: `Engine` treats morph as pure A, zero extra work)
    - `bool bypass = false`
    - `bool ampSamePlugin = false`, `bool roomSamePlugin = false` (whether A and B hold the exact same hosted plugin with identical unlinked state, so single-instance morphing can be used safely)
    - `int ampAlign = 0`, `int roomAlign = 0`
    - `unsigned int soundStamp = 0`
  - Keep existing convenience constructors/fields or clean helpers so existing `EngineTests` stay easy to read and extend.
- `src/PluginProcessor.*`:
  - Maintain a lock-free atomic snapshot for each side's parameters (`std::array<std::atomic<float>, kNumParams>` per side) so `readParams()` on the audio thread reads:
    - Active `editSide` live directly from `raws` (APVTS),
    - Inactive `1 - editSide` from its lock-free atomic parameter array (updated on message thread whenever `editSide` switches, preset/project loads, undo/redo runs, or Side B is lazily created).
  - **Lazy Side B creation on first morph:** When `ab_morph > 0.0001` on the message thread timer (e.g. DAW automation or user drag) and `!sideBCreated`, create Side B as a copy of A (same as tapping B). Until B's async plugins finish loading, `sideBReady` stays false so audio stays clean on A with zero glitch.
  - **Same-plugin knob sliding:** In `HostedSlot::process()`, allow an optional per-block `const float* knobOverride` (`numKnobs` floats, or `nullptr`) passed on the audio thread! When both sides use the same plugin and a knob `k` links the same `paramId` on both A and B, compute `(1 - m) * knobA[k] + m * knobB[k]` on the audio thread and feed it straight to the plugin via the existing lock-free VST3/AU parameter write path.
  - **No APVTS storms on automation:** `readParams()` drives the engine purely from `raws.abMorph`. `editSide` ONLY changes on explicit user UI actions (tapping A/B, releasing the crossfader at 0% or 100%, loading a preset/project).
  - **State version 5:** Save `ab_morph` via normal APVTS `<PARAM>` (and keep `heard="A|B"` for `editSide`). Older v1..v4 projects load with `ab_morph = 0%` if `heard == "A"` or `100%` if `heard == "B"`!
  - **Session interface (`src/Session.h`):** Expose read-only helpers for the UI to display live morphed values and `"Morphing with <other>"`:
    - `getSideParamValue (int side, const juce::String& paramId)` (for live morphed bar/tile rendering)
    - `getOtherSlotSummary (int layer)` (returns the other side's slot display name if it differs from the active side, else empty)
    - `setEditSide (int side, bool snapMorph)` (clicking A/B snaps morph; releasing crossfader at 0% or 100% switches edit side cleanly).

### 4. Dual-slot equal-power morph in Engine

Files: `src/engine/Engine.h`, `src/engine/Engine.cpp`, `src/engine/AmpStage.*`, `src/engine/RoomStage.*`, `src/host/SlotSwitch.*`.

- **Two `AmpStage`s (`amp[0]`, `amp[1]`) and two `RoomStage`s (`roomStage[0]`, `roomStage[1]`)** inside `Engine`:
  - `engine.setExternal (int side, int layer, ExternalProcessor*)`: wire `sides[0]->amp` directly to `amp[0]`, `sides[1]->amp` to `amp[1]`, `sides[0]->room` to `roomStage[0]`, `sides[1]->room` to `roomStage[1]`! (Keep `SlotSwitch` only if still needed, or remove its 15 ms dip indirection because `Engine`'s own smoothed `morph` handles both instant A/B clicks and continuous crossfades with a true equal-power crossfade!)
  - **Memory safety (preserving Phase 5's 85 MB footprint):** `amp[1]` only loads a built-in NAM voice lazily when `sideBReady` is true AND Side B uses a built-in voice different from Side A (or when `morph > 0`). At startup (Side B not created), `amp[1]` holds zero NAM models!
  - **`IrWorker` tracks both sides (`0` and `1`):** Whenever `sideBReady` is true, `IrWorker` keeps `amp[1]` and `roomStage[1]`'s built-in voice, user capture, cab IR, and room IR ready off-thread so starting an automated morph has zero load delay on sample 0.
- **Smoothed `morph` ramp (`30 ms`):**
  - `morphSmooth.setTargetValue (targetMorph)` (30 ms ramp).
  - Clicking A or B jumps `ab_morph` from 0% to 100% (or back), which glides through `morphSmooth` in 30 ms for a click-free equal-power crossfade!
  - Let `m` be the smoothed morph value for each sample (`0..1`), with `mBlock` the chunk's active range `[mMin, mMax]`:
    - Pure A (`mMax <= 1e-5f`): run ONLY `amp[0]` and `roomStage[0]`. Clear `amp[1]` / `roomStage[1]` audio state when transitioning to idle (so no stale tails leak on the next morph).
    - Pure B (`mMin >= 1.0f - 1e-5f`): run ONLY `amp[1]` and `roomStage[1]`. Clear `amp[0]` / `roomStage[0]` audio state when transitioning to idle.
    - Mid-morph (`0 < m < 1`):
      - **Interpolated continuous params:** `inputDb`, `outputDb`, `level[0..2]`, `pan[0..2]`, `width[0..2]`, `ampFilter`, `driveDb`, `ampTone`, `roomFilter`, `roomDistanceMs`, `roomSize`, `roomStretch` (log2).
      - **Switches at midpoint (`mMid >= 0.5f`):** `ampOn`, `roomOn`, `ampFlip`, `roomFlip`, `ampStereo`, `roomHearsClean`, `mute[0..2]`, `solo[0..2]`, `levelMatch` (all already smoothed by Engine's 30 ms ramps!).
      - **Amp slot:**
        - Check `ampDiffers`: different `ampSource`, different built-in `ampVoice`, different capture file version, different `cab` or cab file version, or `Source::plugin && !ampSamePlugin`.
        - If `!ampDiffers`: run only one `AmpStage` (e.g. `amp[0]`, or whichever side is warm) with the slid `ampFilter`, `driveDb`, `ampTone`, and pad by `alignAmp - ownAmp`. Zero extra CPU, zero +3 dB coherent bump!
        - If `ampDiffers`: run BOTH `amp[0]` (with A's source/voice/cab and slid Filter/Drive/Tone) and `amp[1]` (with B's source/voice/cab and slid Filter/Drive/Tone), pad EACH separately to `alignAmp` via `ampPad[0]` and `ampPad[1]`, then crossfade sample-by-sample at equal power:
          `out[i] = std::cos(m * pi/2) * bufA[i] + std::sin(m * pi/2) * bufB[i]`.
      - **Room slot:**
        - Check `roomDiffers`: different `roomSource`, different built-in `roomVoice`, different room file version, different `roomSize` (> 0.004) or `roomStretch` (> 0.005) for convolution rooms (crossfading two pre-shaped convolutions avoids mid-automation IR rebuild glitches!), or `Source::plugin && !roomSamePlugin`.
        - If `!roomDiffers`: run one `RoomStage` with slid `roomDistanceMs`, `roomTone`, `roomFilter`, pad by `alignRoom - ownRoom`.
        - If `roomDiffers`: run BOTH `roomStage[0]` and `roomStage[1]`, pad EACH separately to `alignRoom` via `roomPad[0]` and `roomPad[1]`, then equal-power crossfade `cos(m * pi/2) * bufA[i] + sin(m * pi/2) * bufB[i]`.
- **Level match during a morph:**
  - Compute expected amp gain `g` at sample `i`:
    - Single amp: existing curve calculation.
    - Dual amp: `gA = cos(m*pi/2) * curveA_gain`, `gB = sin(m*pi/2) * curveB_gain`, combined `g = sqrt(gA^2 + gB^2)`, blended correlation `rho = (gA * rhoA + gB * rhoB) / max(g, 1e-4f)`.
  - For unmeasured amp plugins or big tonal differences across a morph, `Unpredicted` checks a quantized morph step or plugin curve absence so `LevelMatch` catches up smoothly without hitting the 4 s LFO lockout on slow 8-bar fades.

### 5. UI implementation (matching the locked mockup)

Files: `src/ui/Screen.*`, `src/ui/Widgets.*`, `src/ui/Sheets.cpp`, `src/ui/Ui.*`, `src/ui/Help.cpp`.

- New `MorphFader` (horizontal crossfader) and `A/B Morph` panel at `{ 140.0f, 68.0f, 338.0f, 96.0f }`:
  - `A/B Morph` panel heading, crisp `A` / `42%` / `B` readout button, `A` and `B` buttons, horizontal crossfader track with center tick, fill, vertical handle, bubble, mouse drag (with Shift fine), touch drag, scroll wheel, arrow keys, double-tap/Option-click reset, right-click/touch-hold opens `Sheet::tile` for `id::abMorph`.
- Display sits at `{ 490.0f, 68.0f, 330.0f, 96.0f }` directly above Mix.
- Full-height `IN` (`{ 24.0f, 68.0f, 104.0f, 656.0f }`) and `OUT` (`{ 832.0f, 68.0f, 104.0f, 656.0f }`) panels with taller `inputFader` / `outputFader` bounds measured from `measure.py`.
- Header removes `compare`, expands preset bar to exact `measure.py` coordinates, updates `Toast::presetCentre` to `397.7f`.
- Live morphed rendering in `Screen::tick()`, `MixBars`, `Fader`, `Tile`:
  - When `0 < abMorph < 1` and `sideBReady`, pass each continuous control its interpolated display value `(1-m)*A + m*B` (log2 for Stretch) while edits still write to the active side's APVTS parameter cleanly.
  - In `Screen::unitNote()`, when `0 < abMorph < 1` and `getOtherSlotSummary(layer)` is non-empty, display `"with " + otherName`.
- Update `Help.cpp` with `H.ab` and `H.abm`.

### 6. Tests & verification

- `ParameterListTest`: 52 parameters, 1 appended line in `tests/parameters.golden.txt` and `tests/au-order.golden.txt`.
- `EngineTests`:
  - Continuous parameter sliding at 0%, 25%, 50%, 75%, 100% (bars, Drive, Filters, Distance, log2 Stretch).
  - Dual-amp and dual-room equal-power crossfade: click/impulse alignment across mismatched latencies (`0` vs `64` vs `256` samples) stays 0.000 sample error at 0%, 50%, and 100%.
  - Single-instance optimization when A and B share the same amp/room (zero +3 dB bump at 50%).
  - Switches flip cleanly at 50% without clicks (max sample delta check).
  - Idle side stops running at 0% and 100% and clears stale tails.
  - Level match stays within ~1.5 dB across a full 8-bar morph between two different built-in amps and rooms (and between two different gain levels).
  - Zero audio-thread allocations during morphing.
- `HostTests`:
  - A with `SplitMixTestDelay` (64 samples) and B with another plugin/delay (256 samples): morph 0% -> 50% -> 100% keeps reported latency constant, zero clicks, impulse stays aligned throughout.
  - Same plugin on A and B with linked knobs: automating `ab_morph` slides the linked knob smoothly without rewriting the other 51 APVTS parameters!
  - State v5 saves and recalls `ab_morph` + both sides; v4 project loads cleanly (`heard="B"` -> `ab_morph=100%`, `heard="A"` -> `0%`).
  - MIDI learn on `ab_morph` (CC only).
  - Undo/redo and preset Edited mark on `ab_morph`.
- `UiTests`:
  - New header layout & preset centre, `660x96` display, `240x96` A/B Morph panel (all touch targets >= 44pt).
  - Dragging the crossfader moves `ab_morph`; releasing at 0% or 100% sets active side; tapping A/B snaps morph and flips at the ends; right-click opens A/B Morph sheet with MIDI learn.
  - Mid-morph live bar/tile display + `"with ..."` panel note when slots differ.
  - Screenshots via `SplitMixUiTests --shots` compared against mockup shots in Light/Dark and Screen/Soft.
- `scripts/install-local.sh` & `scripts/check-local.sh` (`pluginval` strictness 10 on VST3 and AU, `auval`).
- Independent `juce-review` agent writes `phases/5b-ab-crossfader/review.md`; fix findings until approved.
- Write `phases/5b-ab-crossfader/log.md`, update `summary.md` and `agent-os/product/tech-stack.md`, stop at the gate for Michael's go before Phase 5c.
