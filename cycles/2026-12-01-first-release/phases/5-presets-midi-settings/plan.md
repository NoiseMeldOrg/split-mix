# Phase 5 plan: Presets, MIDI and settings

A separate reviewer agent checked the first draft against the Split Mix codebase, the mockup, and JUCE 9's source. Its 12 blockers and 6 codebase mismatches are folded in below, along with the file-safety rules from the `juce-plugin` skill.

## For Michael (the short part)

**What you get in phase 5**

- Presets: a list, Save, Save as new, Rename, Delete (with an undo message at the top), and the arrows. Each of your presets is one file. About ten presets ship with the plugin.
- Undo and Redo work.
- A and B work. Each side can hold a different amp plugin and a different room plugin. The switch is instant and stays in time.
- MIDI learn for the bars, Pan, Width, Mute, Solo, Input, Output and the tiles. The links stay after a restart.
- A Stretch tile in the Room panel, in place of Tone. A new DAW parameter, "Room stretch".
- Settings: the MIDI list, your own plugin folders, and About.
- An About box: version, licenses, Support, and Check for updates.
- The final sounds: real ones first (your choice). You listen before any goes in.

**Your answers (2026-12-02)**

1. Sounds: real first. The Hive club room from your folder, plus real amp captures, rooms and cabinets from the web with a clear open license. I show you the list with proof. Code-made sounds only fill gaps. The test sounds stay in until you say yes.
2. The capture folder idea goes on the roadmap's Later list.
3. I may quit and restart Bitwig tonight.

**Choices I made for you (tell me if any is wrong)**

- B is created the first time you tap B, as a copy of A. So a loaded plugin opens a second copy only if you actually use B.
- Undo covers Split Mix's own controls and what is loaded in a slot. It does not cover a knob inside your plugin's own window (that plugin has its own undo). Each of A and B has its own undo list. A preset load clears both lists.
- A preset holds both A and B, the plugins with their settings, and the files. It does not change Bypass, the extra outputs or the MIDI links, and changing Bypass or extra outputs does not mark a preset Edited.
- Your presets live in `~/Library/Audio/Presets/Noise Meld/Split Mix` on the Mac, and in `Documents/Noise Meld/Split Mix/Presets` on Windows and Linux. The file ending is `.splitmix`.
- MIDI links are per computer, as the PRD says. Continuous controls (levels, pans, widths, Input, Output, tiles) learn knobs and faders (CC only, so synth notes on the track never hijack Learn). Mute, Solo and Cab learn either a CC button or a note: a button press flips Mute or Solo, and steps Cab.
- Stretch runs from 50% to 200% on a log scale, so 100% is in the middle.
- Three small mockup changes come first: the Stretch tile and its icon, a "Plugin folders" group in Settings, and Mute and Solo rows with Learn in the layer sheet. Rename opens a name box inside the preset list. You see pictures at the gate.

**What I still need from you (not tonight)**

- The Gumroad link. Until then the Support button opens `https://noisemeld.com`.
- Your ears on the sound candidates, then a yes for each.
- Your hands on a controller for the MIDI learn check.
- If a real amp capture does not fit one of the six fixed names ("Tweed combo" and so on), I ask you before any name changes.

**The sounds may finish after the rest.** I build everything else with the test sounds. The candidates list waits for you at the gate.

---

## For the building agent

### Context

Phase 5 of `cycles/2026-12-01-first-release`. PRD section "Phase 5". Today: the preset bar, Undo, Redo, A and B and the name button are drawn but inert (`src/ui/Screen.cpp:253-303`); `processBlock` throws MIDI away (`src/PluginProcessor.cpp:288`); the Learn buttons are inert (`src/ui/Sheets.cpp:264-282, 383`); Settings has no MIDI, folders or About group; the sounds are test sounds (`src/engine/BuiltInSounds.cpp:78-86`).

Done when (PRD): Michael saves a preset, restarts Bitwig and loads it again. He links a knob on his controller to the Room bar with MIDI learn, and it still works after a restart. He sets A with one amp plugin and B with another, and the A/B switch changes between them at once, in time. Every built-in sound in the list has a line in `design/content-permissions.md`.

Rules that bite here: mockup first; parameters only added at the end with a higher version hint; nothing waits, allocates or locks on the audio thread; add files by path, never `git add -A`; the plugin never goes online; save what you work out.

### 0. Housekeeping (first commit)

- Keep this plan at `cycles/2026-12-01-first-release/phases/5-presets-midi-settings/plan.md`.
- `summary.md`: status "Phase 5 building", today's answers and the choices above in Decisions.
- `agent-os/product/roadmap.md` Later: a folder of capture files to step through.

### 1. Mockup (before any screen code)

`design/mockup/kit.js`, `kit.css`, `3-controls-and-slots.body.html`, `4-daw-midi-gestures.body.html`, `5-screens-and-flows.body.html`, then `python3 design/mockup/build.py`, pictures with `design/mockup/shot.py`.

- `UNIT.room.tiles` becomes `['rfilt','size','dist','stretch']`. New `T.stretch` (label "Stretch", aria "Room stretch", text 50% to 200% on a log2 scale `50 * 4^v` so 0.5 is 100%), new `IC.stretch`, new `H.stretch`. Stretch is dim with "In plugin" for a room plugin, like Size (`paintUnit`). Update pages 3 and 4 where they still name Room Tone or say only Size shows "In plugin". Search the kit for each new class name first.
- `settings()`: a "Plugin folders" group after "Knobs for your own plugins": one row per folder with Remove, an "Add a folder" button, a note.
- `layerSheet()`: Mute and Solo rows with Learn only. Update `clabel()`, `kind()` and `ALLKEYS` so `mute_*` and `solo_*` also display cleanly in `settings()`'s MIDI control list.
- `presets()`: Rename turns the row into a name box with Save and Cancel.
- `prow()` AND `ctlSheet()` (which renders its own inline MIDI row, not `prow()`): after 5 s of Learn with no MIDI, the line says how to send the controller to this track.
- Page 5 (`5-screens-and-flows.body.html`): cells for the new states.

### 2. Room stretch

- `src/Parameters.*`: `phase5Version = 3`; `id::roomStretch = "room_stretch"`, name "Room stretch", 50 to 200 %, default 100, with custom log2 `NormalisableRange` lambdas (`50 * 4^n` / `0.5 * log2(v / 50)`, snapped to 0.1%) so the C++ parameter matches the mockup's log2 scale across the full range. Added last in `createLayout()` and `allIdsInOrder()`. Goldens: run `SplitMixParameterTest ... --write`, then check `git diff tests/*.golden.txt` shows only one appended line in each.
- `EngineParams::roomStretch` (0.5 to 2.0, default 1.0).
- `RoomStage::prepare()` (`src/engine/RoomStage.cpp:51-52`) AND `Engine::IrWorker` (`src/engine/Engine.cpp:28-117`): apply `roomStretch` in both places! Record `builtRoomStretch = p.roomStretch` in `IrWorker::setBuilt()` and add a `wantedRoomStretch` atomic beside `wantedRoomSize` (rebuild when moved > 0.005). Pass `roomBox.sampleRate = ir.sampleRate / stretch` to JUCE's `Convolution::loadImpulseResponse` (verified in `juce_Convolution.cpp:653-674, 787`: `stretch = 2.0` doubles length and lowers pitch an octave). Cut the source buffer before handing it to Convolution so the stretched output stays at or under 12 s (`keepSeconds <= user::maxRoomSeconds / stretch`). `Normalise::yes` keeps the level. Works for built-in rooms and a room file; nothing for a room plugin.
- Screen: update `src/ui/Ui.h:83` (`Params::roomStretch`), `src/ui/Ui.cpp:58, 68-88`, `src/ui/Screen.h:115`, `src/ui/Screen.cpp:162, 525-529, 632, 807-828` (`roomToneTile` becomes `stretchTile`, `setNote ("In plugin")` beside Size's), `src/ui/Widgets.cpp:160-171` (`drawControlIcon` case for Stretch), `src/ui/Icons.cpp` (`icons::stretch`, same math as the mockup), `src/ui/Help.cpp`. Update existing `tests/UiTests.cpp` lines referencing `roomToneTile` and `"rtone"`. "Room tone" stays a DAW parameter with no tile.

### 3. Sides: A and B in the processor and the engine

- **Model (fixed lifetime, no lazy unique_ptr race).** Keep all four `HostedSlot`s (`amp[0..1]`, `room[0..1]`) as fixed lifetime members of `SplitMixProcessor`, constructed in the constructor and torn down only in the destructor after `engine.setExternal(..., nullptr)` and clearing `SlotSwitch`. Track whether Side B has been initialized with `bool sideBCreated` / `std::atomic<bool>`. Each side holds: `sources`, `files`, `cabFile`, `cabKeep`, `pluginCurve`, and `std::vector<float> params` (stored for the unheard side, excluding Bypass). `slotFor(layer)` returns the heard side's slot.
- **HostedSlot** (`src/host/HostedSlot.*`):
  - `setActive (bool)` (default true for A, false for B until heard).
  - While `!active`: the slot stays loaded and prepared; `resolveLink()` MUST NOT touch `knobs[]` (add `syncKnobsToHost()` called by `hearSide()` with undo recording off right before activating); `timerCallback()` skips `syncKnobsFromPlugin()` and `startMeasure()`, and relatches latency immediately without waiting for `fadedOut` (since `process()` is not running on it); its window is closed on deactivation.
  - `load()` gets an optional ready `AmpCurve`, so B's copy needs no measuring copy.
  - `onCurve` stores the curve on that side and pushes it to `engine` only when that side is currently heard.
  - The recents key takes the slot index (`0` amp, `1` room), not `title == "Amp"` (`HostedSlot.cpp:559, 569`).
  - Phase 4 leftover (nice-to-have 8): defer `startMeasure()` by 2 s after `fromProject` loads (with a short override for tests so `HostTests` stays fast and deterministic).
- **SlotSwitch** (new `src/host/SlotSwitch.*`, implements `ExternalProcessor`): one per slot, given to the engine once (`engine.setExternal`). Holds an atomic pointer to the target `HostedSlot*` and an audio-thread `active` pointer. On a pointer change it fades the old slot out over 15 ms, swaps `active` to the new slot, and fades in over 15 ms. No lock. Forward `setBlockPosition()` to all four slots so an outgoing slot still receives playhead info during its 15 ms fade-out. Expose `getProcessingLatency()` (atomic int updated by the audio thread from the slot actually being processed) so the engine's pad never jumps 15 ms early during a fade-out.
- **Timing and Engine pads.**
  - Expose `AmpStage::getBuiltInLatency()` and a rate-based helper `AmpStage::getCaptureLatencyForRate (double captureRate)` so the processor can compute the unheard side's exact amp latency even when the unheard side holds a `.nam` capture at a different sample rate.
  - `EngineParams` gets `ampAlign` and `roomAlign` (the max delay across both sides for each slot, computed lock-free from atomics in `readParams()`).
  - `Engine` (`src/engine/Engine.cpp:216-218, 377-389, 440-476`): prepare two new `dsp::TapDelay` pads (`ampPad`, `roomPad`, size `maxSlotDelay`). In both `prepare()` and `processChunk()`: `wantAmp = max (ownAmp, params.ampAlign)` and `wantRoom = max (ownRoom, params.roomAlign)` (clamped to `maxSlotDelay`), with `wantPadAmp = wantAmp - ownAmp` and `wantPadRoom = wantRoom - ownRoom`. Include pad changes (`wantPadAmp != activePadAmp || wantPadRoom != activePadRoom`) in `changed` so switching sides with the same total latency still dips `alignGain` cleanly without clicking!
  - Place `ampPad` right after `amp.process()` (BEFORE the room feed sum `roomBuf = a * ampBuf + c * cleanForRoom`), and `roomPad` right after `roomStage.process()`. Push and advance both pads on every sample even when `!ampRunning` or `!roomRunning` so stale audio never freezes in the delay line.
- **Switching sides on the message thread (`hearSide (int)`):**
  - Store the currently heard side's parameters (except Bypass).
  - If switching to B for the first time (`!sideBCreated`): copy A's parameters, files (by `shared_ptr` + `MemoryBlock`), cabFile, cabKeep, and curve; start loading B's plugins from A's saved state and links (passing A's ready curve). If a plugin loads asynchronously (`Status::loading`), record `pendingSide = 1` and keep playing A until B's slots leave `Status::loading` (completed from `onChange`; cancelled if the user taps A again).
  - Once ready: deactivate the old side's slots (closing their windows), call `syncKnobsToHost()` on the new side's slots (marking values as sent so they do not echo back), flip `SlotSwitch` pointers, push the new side's capture/room/cab files and curve to the engine, activate the new side's slots, apply the new side's parameters (`setValueNotifyingHost` in gestures only where values differ, with undo recording off), and call `slotChanged()`.
- **Prepare, release, tails, delete order:** all four slots. `getTailLengthSeconds()` reads the heard side's slots atomically.
- **Project state, version 4** (`getStateInformation`, `setStateInformation`, `rebuildRecord`, `restoreSlots`):
  - Heard side stays at the top level (`PARAM`, `SLOT`, `CABFILE`), plus `heard="A|B"`, `presetName`, `presetEdited`, and one `<SIDE>` child for the unheard side (when created) containing its `PARAM`, `SLOT`, and `CABFILE`. Deduplicate shared file parts when A and B reference the same packed file.
  - `setStateInformation()` strips `<SLOT>`, `<CABFILE>`, AND `<SIDE>` before `ValueTree::fromXml()` so `<SIDE>` never lands inside APVTS. Run `splitmix::cleanStateNumbers()` on `<SIDE>`'s `<PARAM>` children too.
  - `getStateInformation()` (safe from any thread): reads `heardSide`, preset metadata, and both sides' records under `recordLock`, and populates `statePart` for `<SLOT>` elements both at top level and inside `<SIDE>` via `slot.getStateForProject()`.
  - Version 3 and older load as Side A only (`sideBCreated = false`, B slots unloaded). The off-message-thread `restorePending` path carries the full XML (including `<SIDE>`) and parts.

### 4. Undo and redo

New `src/History.*`, one list per side, 60 steps.

- **Real-time safe listener:** `AudioProcessorListener::audioProcessorParameterChanged()` runs on the audio thread during VST3/AU/CLAP automation! NEVER lock, allocate, or touch `History` or `Presets` inside `audioProcessorParameterChanged()` (only set atomics if needed, e.g. for the preset Edited check). Gesture callbacks (`beginChangeGesture` / `endChangeGesture`) run under `listenerLock`, so they check `MessageManager::existsAndIsCurrentThread()`, never modify parameters re-entrantly, and only push snapshots for message-thread gestures.
- **What is recorded:** the first open message-thread gesture snapshots the heard side's parameters; when the last gesture (and any explicit `beginGroup()`) closes and something changed, push a step and clear Redo. Wheel and key steps on the same parameter within 500 ms coalesce into one step.
- **Explicit exclusions:** ignore `id::bypass`, ignore `amp_knob_1..8` / `room_knob_1..8` moves initiated by `HostedSlot::syncKnobsFromPlugin()` (so knobs turned inside the user's plugin window do not make Split Mix undo steps), ignore extra outputs, MIDI links, settings, and preset file actions.
- **Grouped actions (`beginGroup()` / `endGroup()`):**
  - Level match tap (`Screen.cpp:554-573`: Output handover + Level match switch).
  - "Reset this layer" (`Sheets.cpp:328-335`: Level, Pan, Width).
  - Picking a built-in sound (`Sheets.cpp:541-548`: `useBuiltIn` + model + panel on).
  - Slot mutations that also toggle Cab (`loadPlugin` + `cabOffForPlugin`, `useBuiltIn` / `setFile` / `removeFromSlot` + `cabBackFromPlugin`, `setCabFile` + Cab choice 4).
- **Slot steps:** `useBuiltIn`, `loadPlugin`, `setFile`, `setCabFile`, `removeFromSlot`, creating a knob link, and `clearLink` each record a full snapshot of the side's slot record BEFORE and AFTER, INCLUDING fresh `slot.getStateForProject()` bytes for any plugin slot (since `rebuildRecord()` omits `statePart`). Undo/redo restores via `restoreSlots` logic (`applyState` when the same plugin plays, else `load`).
- A preset load and a project load clear both undo lists. Applying an undo/redo step runs with recording off.

### 5. Presets

New `src/Presets.*` and the interface `src/Session.h` (what the screen asks of the processor for presets, undo, A and B, and MIDI, in the style of `src/host/Slots.h`).

- **File format:** the SMX1 container with root `SplitMixPreset`: both sides and `heard="A|B"`. Bypass and extra outputs are omitted on save and untouched on load. Validate the whole file (size cap, root tag, version, finite in-range parameter values with decimal-comma support via `cleanStateNumbers`) BEFORE mutating any parameter or slot, so a damaged file leaves the active sound unchanged.
- **Safe file I/O (from `juce-plugin/references/user-presets.md`):**
  - Validate new preset names on all three platforms (non-empty, max 64 chars, no `/ \ : * ? " < > |` or control chars, no leading dot, no leading/trailing space or trailing dot, no Windows device names `CON`, `PRN`, `AUX`, `NUL`, `COM1`-`COM9`, `LPT1`-`LPT9`, not matching a built-in preset name; case-insensitive collision check everywhere).
  - Atomic save: write to a hidden `.tmp` file in the same folder, flush, close, verify exact byte count on disk (catches short writes), then single atomic rename (`std::rename` on POSIX, `MoveFileExW` with retries on Windows; never JUCE's `replaceWithText` or `overwriteTargetFileWithTemporary`).
  - Safe rename: never use `File::moveFileTo`; check case-insensitive collision and `getFileIdentifier()`, then single `std::rename` / `MoveFileW`.
  - Safe delete + undo toast: read the `.splitmix` bytes into memory before deleting so tapping the toast ("Deleted \"Name\". Tap here to bring it back.") restores the exact file! On macOS/Linux/Windows use the platform Trash (with `IFileOperation` on Windows to refuse permanent delete when Recycle Bin is disabled, or a test-only permanent delete flag for headless CI runners without `libgio-2.0`). Add an optional `onTap` callback to `Screen::Toast` (enabling mouse clicks only while an action toast is active).
- **Folder:** `~/Library/Audio/Presets/Noise Meld/Split Mix` on Mac, `Documents/Noise Meld/Split Mix/Presets` on Windows and Linux. Created on first save. `revealToUser()` for "Show the preset folder". Tests inject a temp folder.
- **Built in:** about ten presets in code (name, parameter values, built-in sounds only). The first built-in preset ("Default") matches `createLayout()`'s exact defaults so a fresh plugin starts clean with no Edited dot. Tuned again once the final sounds are in.
- **List:** yours (`.splitmix` files, sorted naturally and case-insensitively, re-read when the sheet opens) and built in. Load, step with arrows (wraps), Save (on a built-in preset saves a copy), Save as new ("Name 2"), Rename, Delete.
- **Edited dot and in-memory edits:**
  - Any change to sound parameters (excluding Bypass and extra outputs), slots, or hosted plugin settings marks the active preset Edited.
  - Set `quietUntil` in `HostedSlot::finishLoad()` for preset loads AND in `HostedSlot::applyState()`, so delayed AU run-loop notifications after loading a preset do not falsely trigger the Edited dot.
  - Stepping away keeps the edited snapshot in memory keyed by preset identity until the project closes; stepping back restores it. Update or drop that map entry when a preset is renamed or deleted. The project saves the current sound, preset name, and Edited mark.
- **Missing plugin:** loads the rest, slot shows "Not installed", keeps its settings.

### 6. MIDI learn

New `src/Midi.*`.

- **Shared links vs per-instance runtime state:**
  - `MidiMap` (`SharedResourcePointer` per process) holds the persistent links in `Noise Meld/Split Mix MIDI.xml` beside Settings, written atomically under an `InterProcessLock`, and checked for file mtime changes every ~1 s (and when opening a sheet or starting Learn), NOT on every 30 Hz tick. One message, one control.
  - Each `SplitMixProcessor` owns its own per-instance `MidiRouter` (audio-thread receive slots, `uint8_t prevCc[16][128]`, gesture timers, active Learn target) so Track 1's MIDI never drives Track 2's Split Mix or races across audio threads.
- **Audio thread (`processBlock`, before `midi.clear()`):**
  - Channel is 1-based in JUCE (`msg.getChannel() - 1`, bounds-checked `0..15`).
  - For CC (excluding channel-mode CCs 120 to 127): look up in the lock-free `16 x 128` atomic table. For continuous controls, write the newest normalized value + bumped sequence atomic. For button/step controls (Mute, Solo, Cab), detect rising edge (`prevCc[ch][cc] < 64 && val >= 64`) on the audio thread and increment an atomic press counter so fast presses (< 33 ms) are never lost between 30 Hz ticks.
  - For Note-On (`msg.isNoteOn (false)`, ignoring velocity 0): look up in the note table for Mute/Solo/Cab and increment the atomic press counter.
  - While Learn is armed: continuous controls accept CC (0 to 119) ONLY (so synth notes playing on the track never hijack Learn); Mute, Solo and Cab accept CC (0 to 119, rising edge) or Note-On (vel > 0). Store the first matching message in lock-free atomics. Zero locks, zero allocations.
- **Message thread (processor timer raised to 30 Hz):**
  - Apply waiting continuous values with `setValueNotifyingHost` inside a gesture that ends after 300 ms of rest (so one knob sweep is one undo step).
  - Drain atomic press counters to flip Mute/Solo (one toggle per press) and step Cab.
  - Complete Learn if a message arrived; cancel Learn automatically when a sheet closes or switches (`SheetLayer::close()`).
- **Controls that learn:** the three levels, pans, widths, mutes and solos, Input, Output, and the eight tiles' parameters. Display format: `"CC 21"` (or `"CC 21, ch 2"` when channel > 1) and `"Note C3"` (with channel if > 1).
- **Screen:** Learn, Cancel and Clear in the tile sheet, layer sheet (plus Mute and Solo rows) and cabinet sheet; 5 s hint in all three; Settings "MIDI control" with Clear per link and Clear all. Add label support for Mute and Solo without hitting `control()`'s `jassertfalse`.
- **Check per DAW:** verify what Bitwig (CLAP, VST3), Reaper (VST3, AU) and the standalone app need for MIDI to reach an effect, and record it in `agent-os/product/tech-stack.md` for phase 6's user guide.

### 7. Settings, About, Licenses, header

- `Sheet` gains `presets`, `about`, `licenses` (`Ui.h:108`, `Sheets.cpp:1087-1109`). Add `chooseFolder`, `openWebPage`, and `session()` to `ui::Host` (and implement them in `SplitMixEditor` and `tests/UiTests.cpp`'s fake host so tests never open a real browser).
- Header (`Screen.cpp:253-303, 597-605`): preset bar becomes three buttons on one groove (previous, name with Edited dot, next) while keeping Help mode targeting `"preset"` cleanly; Undo and Redo live and dim when empty; A and B keeps its `"Compare A and B"` title and bounds (`{ 684.0f, 12.0f, 96.0f, 44.0f }`, tapping left selects A, right selects B); the Split Mix name opens About. `stateSignature()` adds the session's change count. Replace the inert checks in `tests/UiTests.cpp:918-922`.
- Settings (`Sheets.cpp:887-1064`): add "MIDI control", "Plugin folders", and "About" groups in the mockup's order; update `page->signature` so `settingsPage` rebuilds when MIDI links, plugin folders, or latency change.
- Plugin folders: stored as `<FOLDERS>` in `Split Mix plugins.xml` (preserved across `PluginList::load()` and `save()`). Keep `options.vst3Folders` as a test override when non-empty (do not break `HostTests`/`UiTests` isolation); otherwise scan system default VST3 folders plus `userFolders` (deduplicated by identifier). When a user removes a custom folder, prune cached plugins located only in that folder so removed folders do not leave stale entries.
- About: logo, name, version from `SPLIT_MIX_VERSION_STRING`, Support, Check for updates, Licenses. `Host::openWebPage(url)` wraps `juce::URL::launchInDefaultBrowser`. URLs in one new header `src/ui/Links.h`: updates `https://github.com/NoiseMeldOrg/split-mix/releases`, support `https://noisemeld.com` until Michael gives the Gumroad link.
- Licenses: table in `src/ui/Licenses.cpp` listing all 20 shipped parts from `THIRD_PARTY.md` plus the built-in sounds and their makers. Pass `SPLIT_MIX_THIRD_PARTY="${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY.md"` to `SplitMixUiTests` in `CMakeLists.txt` so the screen test verifies every shipped part in `THIRD_PARTY.md` appears in the table from any cwd.
- `SearchBox` gets `onReturn` and `onEscape` (always triggering deferred `rebuildWith`, never touching `this` after the callback so `KeyMonitor_mac.mm` never sees a deleted box). In `SheetLayer::open()`, do not steal focus to `done` when `page->search` is already typing.
- Help texts from `H` in `kit.js` (`src/ui/Help.cpp`).

### 8. The final sounds (real first)

Runs beside the build; does not block it.

- From Michael's folder: the Hive room (`/Volumes/Win-D$/Impulse Responses/The Hive Funktion One IRs`, by Balance Mastering, "feel free to distribute but please link back"). Keep a copy of its text file in `design/permissions/` as proof.
- Web search for real sounds with a clear license that allows passing them on inside a product (CC0, CC BY): amp captures (`.nam`, WaveNet or LSTM only), rooms, cabinets. Save license text/proof to `design/permissions/`.
- Write `design/sound-candidates.md` (table: sound, kind, maker, link, license, proof, how it sounds, which fixed name it would take) and put the files in a listening folder outside git. Michael loads each one with "From a file" and listens.
- After his yes, per sound: 48 kHz, trimmed, level checked; compute room `rt60Seconds` with `user::measureRingSeconds()` instead of hardcoded constants; into `resources/sounds/`; `BuiltInSounds.cpp`; a line in `design/content-permissions.md`; a line in the Licenses sheet; test sounds leave the plugin (stay for tests). Measure start-up time with six full-size captures; if calibrating takes too long at load, precompute curves at build time. Measure aliasing again (`tools/test-sounds/measure_aliasing.py`).
- Gaps (likely cabinets) are made in house and listed as such.

### 9. Tests

- `ParameterListTest`: one appended line in each golden file (`room_stretch`).
- `EngineTests`: Stretch (200% doubles ring and lowers pitch; 100% unchanged; 12 s cap honored); pads (click lands at padded time, Clean/Amp/Room line up, pad-only switch dips without clicking); no audio-thread allocations.
- `HostTests`: A with 64-sample test plugin and B with 256-sample plugin (reported delay 256 on both sides, click lands at same sample on both sides, no race or glitch on switch); B starts as a copy; inactive side's `resolveLink` does not clobber heard side's DAW knobs; state v4 keeps both sides (and handles decimal commas in `<SIDE>`); undo/redo (drag, grouped Level match, plugin load/remove keeping plugin settings, Bypass and plugin-window knob moves ignored); presets (save, load in a new processor, damaged file rejected untouched, legal name rules and case-insensitive collision, atomic rename, delete and bring back, missing plugin, step away and back, every built-in preset loads, Default starts clean); MIDI (CC moves control, fast CC press < 33 ms flips Mute, Note-On vel 0 ignored, synth notes ignored while learning continuous controls, Learn takes first matching message, new processor sees link, zero allocations in `processBlock`).
- `UiTests`: header (preset bar, Undo/Redo, A/B), three new sheets, Learn rows + 5 s hint + cancel on sheet close, Settings groups (MIDI, plugin folders, About), Stretch tile, `THIRD_PARTY.md` completeness check, new pictures with `--shots`.
- `scripts/check-local.sh` (pluginval 10 on VST3 and AU, auval). GitHub Actions green on all three; push at milestones only to save build minutes.

### 10. Bitwig (allowed tonight), with the `bitwig-control` skill

- Phase 4's two open checks first (typing in the search box while the check runs; dragging a linked control in Showtime's window).
- A with UADx Showtime, B with another amp plugin: switch, listen for gaps, check the delay Bitwig shows.
- Save a preset, quit Bitwig, start it, load the preset.
- MIDI: verify what reaches the plugin from a clip's CC lane. Michael's hardware controller check waits for him.
- Warn Michael before any plugin scan (license boxes). Close what was opened.

### 11. Docs, log, review

- `agent-os/product/tech-stack.md`: state version 4, sides and timing, undo, presets, MIDI (including per-DAW MIDI routing notes), Stretch, the links header. `README.md`: status, support line. `AGENTS.md`: any new script.
- `phases/5-presets-midi-settings/log.md` with "What's new in the plugin" first.
- A separate reviewer agent with the `juce-review` skill writes `review.md`; fix must-fix findings, up to three rounds.
- `summary.md`, then stop for Michael's go. Phase 5b is next.

### Order of commits

0 housekeeping, 1 mockup, 2 Stretch, 3 sides, 4 undo, 5 presets, 6 MIDI, 7 sheets and header, 8 sounds (when approved), then log and review. Tests go in with each part.
