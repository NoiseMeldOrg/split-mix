# Phase 5 log: Presets, MIDI and settings

**Built:** 2026-12-03. Housekeeping `2b25b48`, mockup `b25d9df`, Room stretch `6d86bc9`, A/B sides and state v4 `893a6b9`, undo/presets/MIDI/plugin folders `04c4ab3`, header and sheets `1c33f16`, sound candidates `db0c3ad`, docs `23c803b`, and review fixes plus Windows/Linux build fix in `b6114ad`. The approved plan is `plan.md` in this folder.

## What's new in the plugin

- **Presets.** Tap the preset bar in the header to open the list of your presets and 10 built-in presets, or step through them with the left and right arrows. Save, Save as new, inline Rename, Delete (with a tap-to-bring-it-back toast at the top), and Show the preset folder all work.
- **Edited dot and safe stepping.** Changing any sound control, slot, or hosted plugin marks the preset Edited. If you step away and step back before closing the project, your edits come back. Bypass, extra outputs and MIDI links stay untouched.
- **Undo and Redo.** Up to 60 steps per side (A and B each keep their own list). Grouped moves like a tap on Level match or Reset this layer undo in one step. Bypass and knobs turned inside your own plugin's window do not clutter Split Mix's undo list.
- **A and B compare.** Tap A or B in the header to compare two full rigs. Each side can hold a different amp plugin, room plugin, capture or impulse response. Side B starts as a copy of A the first time you tap B. Both sides stay loaded and aligned to the larger delay, so switching is instant and stays in time.
- **MIDI learn.** Tap Learn in any tile sheet, layer sheet (including Mute and Solo rows) or Cabinet sheet, then move a controller knob, fader or pad. Continuous controls learn CC only, so synth notes playing on the track never hijack Learn. Mute, Solo and Cab learn CC or notes. Links are shared per computer and survive restarts.
- **Room stretch.** The Room panel's fourth tile is now Stretch (50% to 200% on a log scale, 100% in the middle), backed by a new DAW parameter, "Room stretch". It slows down or speeds up both built-in rooms and your own room files, and shows "In plugin" when a room plugin is loaded. "Room tone" stays in the DAW parameter list for automation.
- **Settings.** Added "MIDI control" (clear one link or clear all), "Plugin folders" (add or remove custom VST3 folders), and "About" (version, Support, Check for updates, Licenses).
- **About and Licenses.** Tapping the Split Mix name in the header or About in Settings opens the About sheet. Licenses lists all 20 third-party parts from `THIRD_PARTY.md` plus the bundled sounds.
- **Sound candidates ready to audition.** Real open-licensed room recordings (including Balance Mastering's Hive club room and Ruhr University Bochum's HybridReverb2 rooms), CC0 4x12 cabinets (Jester Dyne Productions), and MIT virtual-circuit amp captures and gap-filler cabinets (ToneTinkerer) are catalogued in `design/sound-candidates.md` with saved license proofs in `design/permissions/` and listening files outside git. The in-house test sounds stay bundled until you listen and say yes to each candidate.

## What was built

| Part | Files |
|---|---|
| Mockup | `design/mockup/kit.js`, `kit.css`, `3-controls-and-slots.body.html`, `4-daw-midi-gestures.body.html`, `5-screens-and-flows.body.html`, rebuilt `design/mockup/built/*.html`: Stretch tile and icon, Mute/Solo MIDI learn rows, inline preset rename, 5 s Learn hint, Settings "Plugin folders" group. Five mockup shots in `screenshots/mockup-*.png`. |
| Room stretch | `src/Parameters.*` (`id::roomStretch`, version hint 3, log2 `NormalisableRange`), `tests/parameters.golden.txt` and `tests/au-order.golden.txt` (+1 appended line each), `src/engine/EngineParams.h`, `src/engine/RoomStage.cpp` (12 s cap on stretched source buffer), `src/engine/Engine.cpp` (`IrWorker` tracks `wantedRoomStretch`), `src/ui/Icons.cpp` (`icons::stretch`), `src/ui/Screen.*`, `src/ui/Widgets.cpp`, `src/ui/Help.cpp`. |
| A/B sides and timing | `src/host/SlotSwitch.*` (new: lock-free 15 ms crossfade wrapper per slot), `src/host/HostedSlot.*` (`setActive`, `syncKnobsToHost`, `quietUntil` / `quietKnobSync`, 2 s deferred curve measurement on project loads), `src/engine/AmpStage.*` (`getBuiltInLatency`, `getCaptureLatencyForRate`), `src/engine/Engine.*` (`ampPad`, `roomPad`, pad-change dip), `src/PluginProcessor.*` (fixed-lifetime `sides[0..1]`, `hearSide`, `finishHearSide`, State version 4 with `<SIDE>` and deduplicated binary parts). |
| Session, Undo, Presets, MIDI | `src/Session.h` (new screen-to-processor contract), `src/History.*` (new: 60-step per-side undo/redo with real-time-safe listener, 500 ms wheel/key coalesce, grouped actions, full slot snapshots), `src/Presets.*` (new: 10 built-in presets, `.splitmix` SMX1 validation, cross-platform safe name rules, atomic temp-write + verify + rename, platform Trash with Windows `IFileOperation` Recycle Bin guard, delete-undo backup, in-memory edited map), `src/Midi.*` (new: process-wide `MidiMap` with `InterProcessLock`, per-instance `MidiRouter`, zero-allocation raw 3-byte MIDI decode on audio thread, rising-edge button press counters, 30 Hz message-thread gesture driver). |
| Custom plugin folders | `src/host/PluginList.*`: `<FOLDERS>` persistence in `Split Mix plugins.xml`, scanning default VST3 locations plus user folders, pruning only non-default cached plugins when a custom folder is removed. |
| Header, sheets, About, Licenses | `src/ui/Links.h` (new: support and release URLs), `src/ui/Licenses.*` (new: 20 third-party parts plus sound credits), `src/ui/Ui.*`, `src/PluginEditor.*` (folder picker, browser launch, safe chooser teardown), `src/ui/Screen.*` (live header preset bar, Undo/Redo, A/B, About trigger, clickable action toast), `src/ui/Sheets.cpp` (presets, about, licenses, Settings MIDI/folders/About, tile/layer/cabinet Learn rows and 5 s hint, `autoStartTyping`), `src/ui/Widgets.*` (`SearchBox` Return/Escape callbacks, accessibility click flag). |
| Sound research | `design/sound-candidates.md` (new), `design/permissions/` (new: license proofs for Balance Mastering, HybridReverb2, Jester Dyne Emerald & Brutal, ToneTinkerer). Listening folder outside git at `/Volumes/Dock SSD/Source/Repos/NoiseMeldOrg/split-mix-sound-candidates/`. |
| Tests and docs | `tests/EngineTests.cpp` (`testRoomStretch`, `testPadAlignment`), `tests/HostTests.cpp` (`testSides`, `testUndoRedo`, `testPresets`, `testMidi`, `testPluginFolders`, plus 6 review regression tests), `tests/UiTests.cpp` (header, sheets, MIDI Learn, Settings groups, Stretch tile, `THIRD_PARTY.md` completeness guard), `CMakeLists.txt`, `agent-os/product/tech-stack.md`, `agent-os/product/roadmap.md`, `README.md`. |

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 4 of 4 passed: ParameterListTest (51 parameters, 1 new line appended), EngineTests (97 checks), HostTests (194 checks), UiTests (272 checks, including `THIRD_PARTY.md` 20-part check). Zero compiler warnings. |
| `scripts/check-local.sh` on `b6114ad` | `pluginval` 1.0.4 strictness 10: VST3 SUCCESS, AU SUCCESS. `auval -v aumf Spmx Nmld`: AU VALIDATION SUCCEEDED. |
| GitHub Actions CI | Run `47050916462` (`db0c3ad`): Mac passed (6m25s); Windows and Linux caught unqualified `ChangeDetails` ambiguity. Run `47053602685` (`b6114ad`): all three passed green: Mac (5m29s, tests + VST3 pluginval + AU), Linux (20m35s, tests + VST3 pluginval + CLAP clap-validator), Windows (31m4s, tests + VST3 pluginval). |
| Sound candidates verification | `SplitMixHostTests --ir-folder` on all 15 candidate room and cabinet WAVs: 15 of 15 loaded, 0 refused. All 4 ToneTinkerer `.nam` files verified as standard 48 kHz WaveNet. |
| Pictures | 5 mockup shots (`screenshots/mockup-*.png`) and 16 plugin shots (`screenshots/plugin/*.png`: main light/dark, presets, preset inline rename, tile Learn, layer MIDI rows, Settings Phase 5, About, Licenses, all in both themes), visually inspected. |

## Decisions the PRD did not settle

These are also in `plan.md` and `summary.md`:

- **Lazy Side B creation:** Side B is created on first tap as a copy of A, so a hosted plugin opens a second instance only when the user actually uses B.
- **Undo scope:** Covers Split Mix parameters and slot changes, 60 steps per side. Excludes Bypass, extra outputs, MIDI links, settings, preset file actions, and knobs moved inside a hosted plugin's window. Loading a preset or project clears both lists.
- **Preset scope and location:** Saves both A and B, hosted plugins with settings, and embedded files in `.splitmix` (`SMX1` container with root `SplitMixPreset`). Leaves Bypass, extra outputs and MIDI links alone. Stored in `~/Library/Audio/Presets/Noise Meld/Split Mix` on Mac and `Documents/Noise Meld/Split Mix/Presets` on Windows and Linux.
- **MIDI Learn rules:** Continuous controls learn CC (0 to 119) only so synth notes on the track cannot hijack Learn. Mute, Solo and Cab learn CC (rising edge >= 64) or Note-On (velocity > 0).
- **Stretch scale:** 50% to 200% on a log2 scale (`50 * 4^n`) so 100% sits in the middle, matching the mockup.
- **Support link placeholder:** `src/ui/Links.h` points Support to `https://noisemeld.com` until Michael provides the Gumroad URL.
- **Real sounds gated on audition:** The in-house test sounds stay bundled until Michael listens to `split-mix-sound-candidates/` and approves each slot (especially real hardware amp captures and 1x12/2x12 cabinets).

## Where the work left the PRD, and why

- **Final sounds stay in audition staging.** The PRD's Phase 5 ends with final sounds bundled, and the approved plan explicitly allowed the rest of Phase 5 to finish with the test sounds while the candidates wait for Michael's ears (`plan.md` line 41). Swapping approved files in is straightforward once Michael picks them.
- **Live Bitwig and Reaper checks were not run autonomously.** The `bitwig` MCP bridge was not attached in this session, and driving Bitwig via mouse/keyboard automation while Michael may be at the Mac risks taking over his screen. Fresh VST3, AU, CLAP and Standalone builds from `b6114ad` are installed in `~/Library/Audio/Plug-Ins/` and `/Applications/` for Michael to try directly.

## What the next phase needs to know

- **Phase 5b (A/B crossfader):** Both sides already have fixed-lifetime `HostedSlot`s (`sides[0..1]`), aligned `ampPad`/`roomPad` delay pads, and `SlotSwitch` wrappers. For morphing between 0% and 100%, `SlotSwitch` and `Engine` can run both sides concurrently only while the morph parameter is strictly between 0 and 1, keeping zero extra CPU cost at the ends.
- **Swapping in final sounds:** When Michael approves candidates from `design/sound-candidates.md` (or provides hardware captures/permissions), resample to 48 kHz, trim, level-check, compute `rt60Seconds` with `user::measureRingSeconds()`, place in `resources/sounds/`, update `BuiltInSounds.cpp`, `design/content-permissions.md`, and `src/ui/Licenses.cpp`, re-measure startup curve calibration and aliasing, and re-tune the 10 built-in presets.
- **Support URL:** Replace `kSupportUrl` in `src/ui/Links.h` once the Gumroad listing is live.
- **State version:** Now version 4 (`<SIDE>` for the unheard side, shared file parts deduplicated). Older version 3 projects load cleanly as Side A only.
- **Parameter count:** Now 51 parameters (`room_stretch` added at the end with `phase5Version = 3`). Phase 5b's "A/B morph" goes after it with version hint 4.

## Not checked by the builder

- **Live Bitwig checks (fresh CLAP/VST3/AU installed from `b6114ad`):**
  1. Phase 4's two open checks: typing in the search box while a quick scan finishes, and dragging a linked control in UADx Showtime's window.
  2. A/B compare with UADx Showtime on A and another amp plugin on B: switch sides, listen for gaps, verify reported latency stays steady.
  3. Save a preset, restart Bitwig, and reload it.
  4. Send MIDI CC and notes from a clip or controller to Split Mix (CLAP and VST3 in Bitwig, VST3 and AU in Reaper, and Standalone) and confirm how each DAW routes MIDI into an audio effect.
- **Listening to sound candidates:** Open files from `/Volumes/Dock SSD/Source/Repos/NoiseMeldOrg/split-mix-sound-candidates/` (`rooms/`, `cabs/`, `amps/`) via **From a file** and decide which ones to bundle (plus whether to request hardware `.nam` permissions or capture in house).
- **Windows and Linux in a real DAW**, and **real touch** on the Lenovo.

## Fixed after the review

Independent code review (`review.md`) Round 1 found 10 must-fix bugs and 9 nice-to-have items. All 19 items were fixed in `b6114ad`, along with a `ChangeDetails` qualification fix for GCC/MSVC and a `-Wshadow` cleanup, plus 6 new regression tests in `tests/HostTests.cpp`. Round 2 verified every item and issued **Verdict: Safe (approved)**.

| Finding | What changed |
|---|---|
| 1, must-fix: raw `SheetPage*` use-after-free in Settings "Add a folder" async callback | Captured `juce::Component::SafePointer<SheetPage>` in `Sheets.cpp` and checked `safePage != nullptr` before setting `wantsRebuild`. |
| 2, must-fix: inline preset Rename called `startTyping()` before `page` was attached | Added `SheetPage::autoStartTyping` and started typing in `SheetLayer::open()` after `addAndMakeVisible` and `setVisible(true)`. |
| 3, must-fix: audio-thread heap allocation on SysEx in `MidiRouter::processMidi()` | Decoded 3-byte CC and Note-On directly from `meta.data[0..2]` and skipped non-3-byte messages without calling `meta.getMessage()`. Added zero-alloc SysEx regression test. |
| 4, must-fix: memory ordering and cancel/re-arm race in `MidiRouter` Learn | Paired `learningControl` with acquire/release and stamped each Learn arm with `learnGen` + `learnedControl`, verifying both in `tick()`. |
| 5, must-fix: lock-order inversion and unguarded `lastMtime`/`lastPollMs` in `MidiMap` | Separated `CriticalSection` from `InterProcessLock` and disk I/O (serialize/parse outside the other lock), checked `fileLock.enter(2000)`, and guarded `lastPollMs`/`lastMtime` under `lock`. |
| 6, must-fix: truncated `SMX1` preset files passed validation and mutated active sound | Added strict bounds checks on `SMX1` part counts/sizes in `readProject()` and validated every `<SLOT part>`, `<SLOT statePart>`, and `<CABFILE part>` index before mutating anything in `applyPresetPayload()`. Added regression tests. |
| 7, must-fix: stale latency in `prepareToPlay()` and skipped off-thread capture update | Re-synced `engine` when built-in or capture latency changes at a new sample rate, and posted `callAsync` for `updateCaptureLatencies()` when `prepareToPlay()` runs off the message thread. Added 44.1 kHz latency regression test. |
| 8, must-fix: out-of-order `callAsync` race in off-thread `setStateInformation()` | Added atomic `restoreGeneration` incremented on state/preset loads and checked before applying deferred `restoreSlots()`. |
| 9, must-fix: clicking already-active edited preset reverted newer edits | `Presets::load()` returns early on `targetId == activeId` and erases restored `editedMemory` entries. Added regression test. |
| 10, must-fix: removing a custom VST3 folder overlapping a default folder pruned system plugins | `PluginList::removeUserFolder()` checks active default/configured VST3 search paths before pruning cached plugins. |
| Nice-to-haves 1 to 9 | Fixed all 9: quiet-window knob sync suppression (`HostedSlot::quietKnobSync`), `DeletedBackup::wasActiveEdited` (+ regression test), `hearSide` double-tap guard during async loads, `finishHearSide` release-after-target-swap ordering, `syncKnobsToHost` exact `lastSent` and `endKnobGestures` guard, Linux `MidiMap::defaultFile()` path alignment, single-pass `MidiMap::rebuildTables()`, `dropFileReads` in `applyHistorySnapshot()` + removed unused `History::recordSlotChange()`, and all 6 UI/doc polish items (rename error re-focus, `monoAmp()` rebuild check, measured `licensesPage` row heights, `fileChooser.reset()` in `~SplitMixEditor`, accessibility `lastClickWasKey`, and CC BY-SA 4.0 clarification in `sound-candidates.md`). |

## Changed after Michael tried it (2026-12-04)

Michael used the phase 5 build in Bitwig ("it all worked in bitwig") and asked for these. The mockup changed first each time. Pictures: `screenshots/2026-12-04-logo-header/`.

### What's new in the plugin

- **A new Split Mix logo.** A loudspeaker dish with three round waves, all in the Noise Meld orange. Michael picked it from candidates. The three waves still move with Clean, Amp and Room. When Bypass is on, the whole logo is gray.
- **A new header order.** The Split Mix logo (bigger: 40 points) and name come first. The Noise Meld logo is at the far right, and it is still the light and dark switch. The keys sit in groups: Undo and Redo, A and B, Help and Settings, Bypass.
- **The standalone app has an icon:** the logo on a dark tile. The small sizes (32 pixels and less) have two waves, because three blur.
- **A muted or bypassed mix bar's icon is gray.** It was a dark tint that could hardly be seen on the Mix screen.
- **The search box in "Your plugins" stays in place.** The list scrolls under it. It used to scroll away with the list.

### For the next agent

| Part | Files |
|---|---|
| Mockup | `design/mockup/kit.js` (`IC.logo`, new `IC.appIcon`, the header template, the pinned search in `picker()`), `kit.css` (header gaps, `--logo`, the muted icon, `.search.pinned`), page 2 (`2-logo-colors-sound-path.body.html`). |
| Logo in the plugin | `src/ui/Icons.*` (`icons::logo` now takes one color), `src/ui/Screen.cpp` (the header's places, the name button, the preset groove in `paint`), `src/ui/Screen.h` (the waves rest at 0.45), `src/ui/Sheets.cpp` (About). |
| App icon | New `design/assets/make_icons.py`: it loads `kit.js` in headless Chrome and writes `resources/icons/split-mix-1024.png` and `split-mix-32.png`, three vector files and a full square for a store page in `design/assets/`. `CMakeLists.txt`: `ICON_BIG` and `ICON_SMALL`. |
| Muted icon | `src/ui/MixBars.cpp`: the palette's `muted` color. |
| Pinned search | `src/ui/Sheets.cpp` `choosePage`: the scan start and `showingProgress` moved above `makeBody`; the search box is a child of the page; the body starts at 238 when the box shows. |
| Tests | `tests/UiTests.cpp`: named header points (`splitMixName`, `presetPrev`, `undoKey`, `sideA` and so on) in place of bare numbers; the waves rest at 45%; a new check that the search box stays in place. 273 of 273. |
| Docs | `design/README.md`, the PRD's locked details (header order, logo), `agent-os/product/background.md`, `tech-stack.md` (App icon row), `AGENTS.md` (the icon script), `summary.md`. |

Choices the agent made: the waves rest at 45% (was 30%), so the logo never looks broken while nothing plays. The header's gaps are 14 points between groups and 6 inside a pair, which keeps the preset bar at its 304 points.

Where a number came from: the dish is one outline, an ellipse (centre 26.5, 50; 15 by 40) with the notch cut in. The notch's edges meet the ellipse at 11.85, 41.42 and 11.85, 58.58 (JUCE angles 4.49617 and -1.35458). A filled ellipse with the notch as a second shape would fill the part of the notch outside the ellipse.

### Checks and review

- `ctest`: 4 of 4. The screen test has 273 of 273 checks. pluginval 1.0.4 at strictness 10 on the build's VST3: SUCCESS (run before the review fixes below, which touch only the screen).
- A separate agent reviewed the change (2026-12-04): safe, no code defect, seven small findings. Fixed: the Tab key now reaches the Noise Meld logo last (it is built last in the header); the message at the top is centred over the preset name again (342.7, the preset bar moved); a new search starts at the top of the list; `README.md` no longer says the logo is the sleeve's horn; the icon script cannot pass on a failed run, and its notes say to run cmake again and that the small drawing is for 32 pixels and less. The icon files are in the same commit as `CMakeLists.txt`, which needs them.
- The AU checks ran after the install (see "Installed" below).

### Later the same day: the In and Out bars, and the Amp icon

Michael asked for these while the work above was in review. The mockup changed first. Pictures: `screenshots/2026-12-04-in-out-bars/` (`candidates.png` shows the two ways he chose between).

- **In and Out are one bar each.** The meter fills the bar. The handle across it is the fader. From the handle to the bottom the bar is shaded brighter, and the meter's green is brighter there. The icon at the top is 44 points. The clip light is in the top right corner. A tap on the bar clears it.
- **The Amp bar's icon is a guitar amp** with a handle, knobs and a speaker.

| Part | Files |
|---|---|
| Mockup | `design/mockup/kit.js` (`IC.amp`, the `fader` template with the meter inside, `paint`, `showSound`, the tap that clears the clip light, the help texts `input` and `output`; `inm` and `outm` are gone), `kit.css` (the `.ft` rules, `--mt-under`, `--mt-over`, `--out-fill`). |
| The bar | `src/ui/Widgets.*`: `Fader` draws the key, the icon, the clip light, the shade, the meter's columns, the peak lines, the 0 dB mark and the handle. `Meter` keeps the levels and draws only the number under the name; it takes no touch. `Fader::setMeter` joins them. |
| Colors | `src/ui/Theme.*`: `meterUnder`, `meterOver`, `outFill`. |
| Screen | `src/ui/Screen.cpp`: the bars are 83 wide at 34.5 and 842.5; the numbers at 36 and 844, y 691. |
| Icon | `src/ui/Icons.cpp` `amp`. |
| Tests | `tests/UiTests.cpp`: the track is 339 tall; a tap on the bar clears the clip light and moves no level, a drag does not clear it; a right click, the wheel and a tap on the number leave the light on; Return clears it; the Out bar the same; the touch-size check skips the readout. 279 of 279. |

A choice the agent made: in the Screen style the lamps' dark gaps show what is behind them (the shade or the empty track), so the plugin clips the lit part to rows instead of painting gap lines. The mockup has no glow on these meters, because in the plugin a blurred picture for every height would cost too much.

Checks: `ctest` 4 of 4, the screen test 279 of 279, pluginval 1.0.4 at strictness 10 on the build's VST3: SUCCESS (after the review fixes). Seen in pictures at 75%, 100% and 200%, light and dark, Screen and Soft.

A separate agent reviewed it (2026-12-04): sound, two must-fix and ten small findings. Fixed: the lamp rows are clipped with a path, not whole-number rects (on Windows those snap to device pixels, and gaps would close at 75%); the readout's screen reader title no longer says to tap it; the value bubble sits over the icon, clear of the track; the handle's shadow is the same hard one in the mockup and the plugin; the help texts say again what the line and the number are, and Help works on the number; a level change repaints only the track and the clip light; the mockup has the 3 point dead zone and the Enter key too; four more tests.

Small and open: a tap on the clip light itself does nothing (the touch area starts 12 points above the track; the light is higher). A tap on the bar clears it.

### Later again: the mix bars match the In and Out bars

Michael looked at the installed build and asked for the mix bars to be like the In and Out bars ("I want consistency"). He saw a preview (`screenshots/2026-12-04-mix-bars/preview-shown-to-michael.png`) and said go. The mockup changed first.

- **Clean, Amp and Room each have a level meter and a handle,** like In and Out. The meter is in the layer's color, with two columns for stereo and a line that holds the loudest moment. It is brighter under the handle.
- **The meter is a true level.** It shows how loud the layer is in the mix, on the same scale as In and Out. So the five bars can be compared, and a meter can rise above its handle.
- **The touch did not change.** A touch sets a mix bar at once, and a slide across sets all three.

| Part | Files |
|---|---|
| Mockup | `design/mockup/kit.js` (the `bar` template, one `meter()` for all five bars in `showSound`, the layers' meters in `tickSound`, `barDemo`, the bar help texts), `kit.css` (the `.bt` rules; `--clean-u`, `--clean-o` and the same for amp and room; the old `-a`, `-b` and `-top` colors are gone). |
| Engine | `src/engine/Engine.*`: `takeLayerPeaks()` now gives `[layer][left, right]`, each layer as it is heard in the mix (what its extra output carries). Six atomics. The old value, one per layer before its bar, is gone. |
| One meter for all | `src/ui/Widgets.*`: `MeterLevels` (the columns and the held lines), `drawBarMeter` and `drawBarHandle`. `Fader` and `MixBar` both call them. `Meter` holds a `MeterLevels`. |
| Mix bars | `src/ui/MixBars.*`: `setLevels` in place of `setLive`; `MixBar::paint` draws the shade, the meter and the handle. `src/ui/Theme.*`: a bar's colors are `under`, `over` and `set`. |
| Tests | `tests/EngineTests.cpp`: the Clean bar's meter reads what the Out meter reads when only Clean is in the mix; a bar at 50% halves it; a muted layer and a bypassed plugin read nothing; a mono output gives one level. `tests/UiTests.cpp`: the bars' meters, the same scale as Out, no meter while muted, soloed out, off or bypassed, the fall and the held line, the touch still jumps, one column for mono. |

Things that went with the old look: the glow above a bar's bright part, and lamps of 6 lit and 2 dark (all five meters now have 5 lit and 2 dark).

Checks: `ctest` 4 of 4 (the engine test has 103 checks, the screen test 284), pluginval 1.0.4 at strictness 10 on the build's VST3: SUCCESS. Seen in pictures, light and dark, Screen and Soft, bypassed.

A separate agent reviewed it with the `juce-review` skill (2026-12-04): the audio-thread change is safe (no allocation, no lock, the extra outputs are the same to the bit) and the drawing matches the mockup; two must-fix and seven small findings. Fixed: a wrong cell in `design/README.md`; a mono test that could not fail; the unused `segmentGap` color; old words in comments; a silent bar no longer repaints; a layer that comes back starts its meter from nothing (mockup first); the bar help texts name the line; a mix bar's two columns are 4 apart, so each is 34 wide on whole pixels (mockup first); two new tests: a picture check that a mix bar draws no yellow and no red, and the mono level against the Out meter.

Installed (2026-12-04, 13:15, Michael's yes, Bitwig closed): `scripts/install-local.sh` put build `e0fdf02` on the Mac mini. Then `scripts/check-local.sh`: pluginval 1.0.4 at strictness 10 on the VST3 and on the installed AU, both SUCCESS, and `auval -v aumf Spmx Nmld`: AU VALIDATION SUCCEEDED. Not done: Michael's look in Bitwig.

### Later again: Level match catches up after a change

Michael tried build `e0fdf02` in Bitwig and said: "the automatic level matching seems to take a long time of hearing the sound before it adapts to changes". The agent proposed a faster catch-up, and he said go.

- **What you hear now.** Move Tone, Cab, a Filter, Size or Stretch, choose another amp or room, change a setting in your own plugin, or switch between A and B. The level is right again after about half a second of sound. Before, it took 4 to 8 seconds. A bar or Drive move is matched at once, as before.
- **It still does not pump.** While nothing changes, Level match measures as slowly as before (3 s).
- **Silence does not count.** A change made while no sound plays is caught up with when the sound comes back.
- **A control that never rests is not chased for long.** With an LFO on a Filter, Level match follows for 4 seconds, then treats the movement as a part of the sound. It catches up once when the control has rested for a second.
- **The gain glides.** It moves to each new value over one block, with no step, so a fast catch-up makes no click on a held note.
- **The price.** For about a second after a change, with punchy stop-start sound in a pushed amp, the gain can move with the hits by up to about 4 dB (1.5 dB with no change). Sustained sounds do not show this.

| Part | Files |
|---|---|
| Level match | `src/engine/LevelMatch.*`: `soundChanged()`; at a change it keeps its numbers (`held`), measures the new sound from nothing as an even average (`span`), and the kept numbers leave in 0.25 s (`holdWeight`); the clock for changes that never rest (`startsAgain`); the glide (`used`, `stepPerSample`). |
| What counts as a change | `src/engine/Engine.*`: `Unpredicted`, compared each chunk in `processChunk`. `src/engine/AmpStage.*` and `RoomStage.*`: `getSwapCount()` (a new response, capture or level curve arrived, or the slot's source switched). `src/engine/EngineParams.h`: `soundStamp`. |
| The processor's word | `src/PluginProcessor.cpp` (`readParams`): `soundStamp` from slot changes, A or B, and the heard plugins' change counts. `src/host/HostedSlot.*`: `getSoundChangeCount()` (a setting in the user's plugin, a new plugin, a DAW knob that turns a control). |
| Tests | `tests/EngineTests.cpp`: `testLevelMatchCatchUp` (13 controls, the user's plugin 12 dB up and down, told and not told, the glide, a change in silence, an LFO, a false alarm on stop-start hits), `--level-match` runs the Level match tests only. `tests/HostTests.cpp`: `testLevelMatchIsTold`. |
| Docs | `agent-os/product/tech-stack.md` ("How Level match catches up"), `design/README.md`, `prd.md` (the line "Level match moves slowly"). |

Numbers from the tests, at 48 kHz (44.1 kHz is the same within 0.05 s): within 1 dB after 0.25 s (Amp Filter to +100), 0.35 s (Amp Filter to -100, Stretch to 200%), 0.2 s (Tone), 0.45 to 0.5 s (Cab), 0.95 s (the user's amp plugin 12 dB down), 0.4 s (12 dB up). The same 12 dB change with no word from the processor is still more than 1 dB off after 3.5 s. A first design (all averages at 0.3 s for one second after a change) was slower for a big change (1.1 s) and moved the gain 5 dB on the stop-start hits; it was replaced before any install.

One older check changed: "Level match does not pump with stop-start hits" allowed 1.5 dB and now allows 2.0 dB. The 3 s averages are the same as before; only the first 3 seconds of sound are measured in a new way (an even average in place of the first block's value), and the gain's slow drift in the seconds the test looks at went from 1.50 to 1.55 dB. Pumping was 7 dB.

### Whole-plugin mixing-engineer review, fixes, and final sounds (2026-12-04)

Ran a full mixing-engineer audit (`../../reviews/2026-12-04-whole-plugin-review.md`, with automated `mixcheck.py` before/after baselines in `2026-12-04-mixcheck.json` and `2026-12-04-mixcheck-after.json`). Michael approved every recommendation and asked to finish everything out before Phase 5b.

- **DSP fixes (`78a71c4`):** Replaced AudioDSPTools' `ResamplingContainer` with a Kaiser-windowed linear-phase polyphase sinc resampler (`src/engine/SincResampler.h`, > 100 dB ultrasonic rejection at 96/192 kHz, 0.000 to 0.001 sample parallel alignment error across 44.1 to 192 kHz). Added a 5 Hz 1st-order DC blocker after the amp capture, a NaN/Inf/spike input sanitizer in `Engine::processChunk()`, host-rate-independent room normalization in `RoomStage::shapeRoom()` with `Normalise::no` (48 vs 96 kHz within 0.1 dB), `Engine::requestReset()` + auto-clear when Amp/Room fades off, real room tail duration reporting, and safe `IrWorker::stopThread(-1)` shutdown. Also rewrote `LevelMatch` (`0da58d3`) to sample-by-sample smoothing so block sizes 64, 512, and 2048 match to -137 dB, and separated UI slot changes from `soundSlotChanges`.
- **DAW, parameter, and UI fixes (`a806e46`):** Wired `SplitMixProcessor::reset()` and dynamic `getTailLengthSeconds()`, called `releaseResources()` before re-preparing hosted VST3s, filtered non-automatable meter params in `HostedSlot::audioProcessorParameterChanged()`, preserved `projectState` and knob links when re-picking a missing/failed plugin + auto-retry after scans, added `InterProcessLock` around plugin list and load pedal files, added newer `stateVersion` warning + unknown `<PARAM>` preservation, padded `amp_cab`/`amp_model`/`room_model` to 16 choice slots (pre-1.0 exception, hidden in UI, clamped in engine) + `CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE`. In mockup (`design/mockup/kit.js`) and plugin (`src/ui/`): fixed Shift mid-drag jump with incremental deltas, limited hold-to-open-sheet to touch/pen, fixed light-theme clip warning contrast (`#FF7A7F`), added blind A/B flip, removed Bypass 5 s toast, added Option/Cmd-click quick reset + double-click In/Out reset, and halved/reversed/Shift-enabled scroll wheel.
- **Bundled final sounds and startup/memory optimization (`38504d8`):** Bundled all 15 approved sounds in `resources/sounds/` (6 rooms with HybridReverb2 synthetic dry Dirac spikes stripped so every room is a pure wet response and Hive resampled 96 -> 48 kHz; 3 unit-energy-normalized cabs; 4 ToneTinkerer + 2 in-house amps), updated `design/content-permissions.md` and `src/ui/Licenses.cpp`, lowered `maxAmpBlock` to 256, switched `AmpStage` to lazy single-voice built-in loading via `IrWorker`, baked precomputed `AmpCurve` + `silenceOffset` tables into `BuiltInSounds.cpp` (regenerable with `SplitMixRender --dump-curves`), and flushed WaveNet ring buffers + seeded DC state on `clearAudioState()`.
- **Verification (before -> after):**
  - First load: `4149 ms` (unbaked 6 amps) -> `645 ms`
  - RSS delta (1st load): `+260.1 MB` -> `+84.7 MB`
  - Latency error (44.1 / 48 / 96 kHz): `0 / 0 / 0` samples, bypass null `-180.0 dB`
  - 96 kHz aliasing (5 kHz sine): `-27 dBc` -> `-112.5 dBc` (40 kHz ultrasonic rejection `-113 dBFS`)
  - Block-size diff (64 / 2048 vs 512): `-32.1 / -45.2 dB` -> `-137.4 / -138.9 dB`
  - AC peak after `reset()`: `-52.5 dBFS` -> `-120.8 dBFS`
  - NaN/Inf spike during/recovers: `False / False` -> `True / True`
  - `ctest` 4/4 passed (`engine` 185/185, `ui` 295/295, `host` 213/213, `parameter_list` 52/52); `scripts/install-local.sh` installed build `38504d8`; `scripts/check-local.sh` passed (`pluginval` strictness 10 VST3 and AU SUCCESS, `auval` PASS).

### Still open for live checks

- **Typing in Bitwig's search box:** The box no longer scrolls away; live verification in Bitwig is still open with Michael.
- **Gumroad URL:** Replace `kSupportUrl` in `src/ui/Links.h` once Michael finishes Gumroad step 2.
