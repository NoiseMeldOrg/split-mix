# Phase 5b log: The A/B crossfader

**Built:** 2026-12-04. Mockup and plan locked in `d9c46ad`, Phase 5b built and verified in `dea2f25`. The approved plan is `plan.md` in this folder.

## What's new in the plugin

- **A/B Morph panel and cleaner layout.** A and B moved out of the header into a dedicated `A/B Morph` panel directly above Amp and Room, and the Scope/Blend display sits directly above Mix. Input and Output now run full height from the header to the bottom, giving four clean columns while keeping the window at 960 by 736. The Preset bar in the header has more room.
- **Smooth A/B crossfader.** Slide smoothly between A and B from 0% to 100%, automate **"A/B morph"** (`ab_morph`) from Bitwig, Reaper, or any other DAW, or map it to a hardware knob or fader via MIDI learn (tap the readout pill or right-click/hold the fader).
- **Continuous controls glide; different slots crossfade.** Input, Output, Mix bars, Pan, Width, Filters, Drive, Tone, Size, Distance, Stretch (on a log2 scale), and matching linked knobs on identical hosted plugins all slide smoothly. Where A and B hold different amps, cabinets, rooms, files, or plugins, both run in parallel, sample-aligned to the larger delay, and crossfade at equal power. At full A (0%) or full B (100%), only one side runs so there is zero extra CPU cost at the ends.
- **Level match holds steady through a morph.** Level match blends both amps' measured level curves sample by sample so sweeping A to B over eight bars stays steady without volume jumps.
- **Live morphed screen.** While the fader is between A and B, the bars, Input/Output faders, pan readouts, and continuous tiles glide live to show what you hear, without rewriting the other 52 DAW parameters. The Amp and Room headers stay on the active editing side (A or B) and show `"with <other>"` in the panel note when the two sides use different sounds.
- **Blind A/B preserved.** At 0% or 100%, tapping the already-active A or B button still flips straight to the other side. Mid-morph, tapping A or B snaps the fader to 0% or 100% with a click-free 30 ms crossfade.

## What was built

| Part | Files |
|---|---|
| Mockup (Candidate D) | `design/mockup/kit.css`, `kit.js`, `1-plugin.body.html`, `4-daw-midi-gestures.body.html`, `5-screens-and-flows.body.html`, `design/README.md`, rebuilt `design/mockup/built/*.html`. Mockup screenshots in `screenshots/mockup-*.png` and `screenshots/candidate-d-*.png`. |
| DAW parameter & MIDI | `src/Parameters.h`, `src/Parameters.cpp` (`id::abMorph = "ab_morph"`, `"A/B morph"`, `phase5bVersion = 4`, 0% to 100% step 0.1%, accepts `"A"`/`"B"`/`"50%"`), `tests/parameters.golden.txt` and `tests/au-order.golden.txt` (+1 appended line each, 53 parameters total), `src/Midi.h`, `src/Midi.cpp` (`numControls = 26`, continuous CC learn on `ab_morph`). |
| Dual-slot morph engine | `src/engine/EngineParams.h` (`SideEngineParams` + `EngineParams` with `sideB`, `morph`, `hasSideB`, `ampSamePlugin`, `roomSamePlugin`, per-side file IDs), `src/engine/AmpStage.*` (lazy `loadBuiltInNow`, `hasBuiltInVoice`, `pollMailboxes` with trim/DC refresh and amortized 256-sample/block flushing, 15 ms lazy-load fade-in), `src/engine/RoomStage.*` (`pollMailbox`), `src/engine/Engine.*` (`amp[2]`, `roomStage[2]`, `ampPad[2]`, `roomPad[2]`, 30 ms `morphSmooth`, dual-side `IrWorker`, single-instance fast path when identical, linear crossfade for identical plugins with matching cabs, equal-power `cos`/`sin` crossfade when slots differ, blended Level match amp curves). |
| Processor & HostedSlot | `src/Session.h` (`hasSideB`, `setEditSide`, `ensureSideB`, `getSideParamValue`, `getOtherSlotName`), `src/host/HostedSlot.*` (lock-free audio-thread `setMorphKnobs`/`clearMorphKnobs`, atomic `morphDriveMask`/`morphWasDrivenMask`, release/acquire post-morph quiet window dropping stale AU callbacks, clean `cachedState` preservation on mid-morph saves, `preferHostKnobs` on project/preset load, unlinked-change tracking), `src/PluginProcessor.*` (`liveParamSide` atomic barrier during APVTS rewrites, `sideBReady` gating during initial lazy Side B plugin clone, per-side `AtomicParams`, direct `engine.setExternal(side, layer, slot)`, state version 5 with v4 `heard="B"` migration, per-side tail reporting). |
| Candidate D UI | `src/ui/Ui.*` (`Control::Kind::morph`, `Params::abMorph`), `src/ui/Widgets.*` (`MorphFader` horizontal crossfader with zero-jump Shift drag, double-click & Option-click reset, wheel, keyboard, right-click/touch-hold sheet; live `setDisplayReal` overrides on `Tile` and `Fader`), `src/ui/MixBars.*` (live morphed levels and pan readouts), `src/ui/Screen.*` (four full-height columns matching `measure.py`, expanded header preset bar, `A/B Morph` panel, `Display` above `Mix`, incremental morph repaints, `"with <other>"` panel notes), `src/ui/Sheets.cpp` (A/B Morph tile sheet), `src/ui/Help.cpp` (`ab` and `abm` help text). |
| Tests & docs | `tests/EngineTests.cpp` (`testAbMorph` + Review Findings 1 & 2 regression tests), `tests/HostTests.cpp` (`testAbMorphHost` + Review Finding 6 mid-morph save/reload test), `tests/UiTests.cpp` (Candidate D coordinates, `testPhase5bUi` + Review Finding 8 regression tests, mid-morph screenshots), `agent-os/product/tech-stack.md`. |

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 4 of 4 passed: `engine`, `ui`, `host`, `parameter_list` (53 parameters, 1 new line appended). Zero compiler warnings. |
| `scripts/check-local.sh` | `pluginval` 1.0.4 strictness 10: VST3 SUCCESS, AU SUCCESS. `auval -v aumf Spmx Nmld`: AU VALIDATION SUCCEEDED. |
| GitHub Actions CI (run `47481486493` on `dea2f25`) | All 3 green: Mac (`8m 32s`), Windows (`20m 10s`), Linux (`23m 53s`, including `pluginval` and `clap-validator`). |
| Independent review (`review.md`) | Round 1 found 8 must-fix defects and 9 nice-to-have items. All 8 must-fix items and 7 nice-to-have items were fixed with new regression tests. Round 2 verified all 8 must-fix items and noted 5 small edge-case warnings; all 5 were then fixed and re-verified with full `ctest`, `pluginval` strictness 10, and `auval`. |
| Pictures | Mockup shots (`screenshots/mockup-*.png`, `screenshots/candidate-d-*.png`) and plugin shots (`screenshots/plugin/*.png`, including `main-light-100.png`, `main-dark-100.png`, `morph-42-dark.png`, `main-dark-100-soft.png`, `display-blend-dark.png`), visually inspected side by side. |

## Decisions settled during Phase 5b

- **Candidate D layout (locked 2026-12-04):** Full-height `IN` and `OUT` panels (`104 x 656`) up to the header, `338 x 96` `A/B Morph` panel above `AMP`/`ROOM`, `330 x 96` `Scope/Blend` display above `MIX`, window stays `960 x 736`.
- **Mid-morph display (locked 2026-12-04):** Bars and continuous controls glide live between A and B without writing back to the other 52 APVTS parameters; slot headers stay on the active editing side and show `"with <other>"` when slots differ.
- **State version 5:** Saves `ab_morph` and `sameAmpUnlinked`/`sameRoomUnlinked` flags; Phase 5 (v4) sessions saved on Side B (`heard="B"`) initialize `ab_morph` to 100% automatically.
- **Room throw faders deferred to Phase 5c:** Independent Clean and Amp pre-fader send bars for the Room (Amp 100%, Clean 0% by default) are planned as a small Phase 5c right after Phase 5b and before Phase 6.

## Fixed after the review

Round 1 of `review.md` caught 8 real defects (permanent Side B silence on shared-voice different-cab prepare, stale `activeTrim`/DC blocker on idle voice swap, audio-thread parameter races on side switch and restore, 4096-sample synchronous WaveNet flush spike at morph settle, hard click on lazy `amp[1]` first model load, mid-morph save corrupting linked DAW knobs plus ARM64 relaxed ordering and stale AU callbacks, linear fade across mismatched cabinets on same amp plugin, and `MorphFader` Shift-release jump + broken double-click reset). All 8 were fixed and verified in Round 2, and all 5 follow-up Round 2 warnings (atomic `morphDriveMask`/`morphWasDrivenMask`, `sideBInitialLoading` guard for async AUv3 loads on Side B, pure smoothed `sm` for linked-knob morphing, `applyState` `preferHostKnobs` + `setActive(false)` cache flush, and startup `activeSingleAmp` for identical amps at 100%) were also fixed before final validation.

## Not checked by the builder

- **Live Bitwig and Reaper listening check (fresh VST3, AU, CLAP, and Standalone installed locally):**
  1. Set A with one amp plugin and one room plugin, B with another amp plugin and another room plugin, automate **"A/B morph"** over eight bars, and verify no clicks, steady loudness with Level match on, and steady timing.
  2. Test two instances of a modulated room reverb plugin on A and B with identical unlinked state to hear whether linear crossfade dips at 50% (review nice-to-have #9).
  3. Test automating `"A/B morph"` in Bitwig while another parameter lane is also armed (verify zero lane conflicts).
- **Windows and Linux in a real DAW**, and **real touch** on the Lenovo (CI verifies builds and unit tests on all three platforms).
