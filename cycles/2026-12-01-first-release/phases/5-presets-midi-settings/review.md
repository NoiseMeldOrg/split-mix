# Phase 5 code review: Presets, MIDI and settings

Independent review of all Phase 5 commits (`0c620c6..db0c3ad`) against `AGENTS.md`, `plan.md`, and the `juce-review` checklist.

## Verdict

**Has must-fix issues.** The overall architecture is clean and thoughtful: fixed-lifetime `HostedSlot`s, lock-free `SlotSwitch`, cached raw parameter pointers in `processBlock`, version hint `3` appended cleanly to the parameter list and golden files, solid Windows `IFileOperation` Recycle Bin handling, and thorough tests. Before wrapping Phase 5, there are 10 must-fix bugs to resolve (including one UI use-after-free, one cross-platform focus bug on inline Rename, one audio-thread SysEx allocation, a `MidiMap` lock-order inversion, a `MidiRouter` Learn race, truncated preset acceptance, stale `prepareToPlay` latencies, and an off-thread state restore race).

---

## Must-fix

### 1. Use-after-free in Settings "Add a folder" async callback
- **Where:** `src/ui/Sheets.cpp:1188-1195`
- **Code:**
  ```cpp
  host.chooseFolder ("Choose a VST3 plugin folder", [&pluginList, raw] (const juce::File& folder)
  {
      pluginList.addUserFolder (folder);
      raw->wantsRebuild = true;
  });
  ```
- **Why:** `host.chooseFolder` runs an asynchronous OS folder picker (`juce::FileChooser::launchAsync`). `raw` is a raw `SheetPage*`. If the user closes the Settings sheet, switches sheets, or Settings rebuilds on a tick (for instance, when latency or MIDI links change) while the OS dialog is open, `raw` is destroyed. Picking a folder then writes `raw->wantsRebuild = true` into freed memory.
- **Fix:** Capture `juce::Component::SafePointer<SheetPage> safePage (raw)` and check `if (safePage != nullptr) safePage->wantsRebuild = true;` (or drop `raw` completely, because `settingsPage`'s `onSync` already detects changes to `pluginList.getUserFolders()` and sets `wantsRebuild = true`).

### 2. Inline preset Rename calls `SearchBox::startTyping()` before `page` is attached to the window
- **Where:** `src/ui/Sheets.cpp:1321`, `src/ui/Sheets.cpp:1607-1633`, `src/ui/Widgets.cpp:1120-1121`
- **Why:** `presetsPage()` calls `page->search->startTyping()` while building `page`, before `SheetLayer::open()` calls `addAndMakeVisible (*page)` (line 1619) and `setVisible (true)` (line 1623). Because `page` is not showing yet, `grabKeyboardFocus()` inside `startTyping()` silently fails in JUCE. Then `SheetLayer::open()` sees `page->search->isTyping() == true` (line 1628) and returns early without grabbing focus. On Windows, Linux, AU, and Standalone (where JUCE keyboard focus drives `keyPressed` instead of `KeyMonitor_mac.mm`), clicking Rename displays a blinking caret in the box, but typing does nothing until the user clicks inside the box a second time.
- **Fix:** Add a `bool autoStartTyping = false;` flag on `SheetPage`, set it in `presetsPage()` instead of calling `startTyping()` early, and call `page->search->startTyping()` in `SheetLayer::open()` after `addAndMakeVisible (*page)` and `setVisible (true)`.

### 3. Audio-thread heap allocation on SysEx MIDI messages
- **Where:** `src/Midi.cpp:284-286`
- **Code:** `const auto msg = meta.getMessage();`
- **Why:** `MidiRouter::processMidi()` runs inside `processBlock()`. In JUCE 9 (`juce_MidiBuffer.h:61`, `juce_MidiMessage.cpp:144-152`), `meta.getMessage()` constructs a `MidiMessage` that allocates heap memory via `allocateSpace()` whenever `meta.numBytes > 8` (any SysEx message from a synth, DAW control surface, or MIDI controller). That violates the zero-allocation audio-thread rule in `AGENTS.md` and `juce-review`.
- **Fix:** Skip non-3-byte messages (`if (meta.numBytes != 3) continue;`) before calling `meta.getMessage()`, or inspect `meta.data[0..2]` directly for CC (`0xB0`) and Note-On (`0x90`, velocity > 0).

### 4. Memory ordering and cancel/re-arm race in `MidiRouter` Learn hand-off
- **Where:** `src/Midi.cpp:282`, `src/Midi.cpp:301-312`, `src/Midi.cpp:334-346`, `src/Midi.cpp:368-382`, `src/Midi.cpp:455-470`
- **Why:**
  1. `startLearn()` writes `learningControl.store (idx, std::memory_order_release)` (line 463), but `processMidi()` loads it with `std::memory_order_relaxed` (line 282) instead of `std::memory_order_acquire`. On ARM64 this does not pair with the release store.
  2. If the user cancels Learn on control A and arms Learn on control B while `processMidi()` is mid-block with `learnCtrl == A`, the audio thread writes A's learned message and sets `learnedReady = true`. On the next timer tick, `tick()` consumes `learnedReady` and calls `learningControl.exchange (-1)`, which returns B and binds A's stale message to B (or silently cancels B's Learn if A captured a Note-On and B is continuous).
- **Fix:** Load `learningControl` with `std::memory_order_acquire`, and stamp each Learn arm with an atomic `learnGeneration` (or store `learnedControl = learnCtrl` and `learnedGen = gen` before `learnedReady.store (true, release)`, and verify both match in `tick()`).

### 5. Lock-order inversion and unsynchronized `lastMtime`/`lastPollMs` in `MidiMap`
- **Where:** `src/Midi.cpp:133-135`, `src/Midi.cpp:181-184`, `src/Midi.cpp:187-206`, `src/Midi.cpp:217-247`
- **Why:** `MidiMap` is a process-wide `SharedResourcePointer`. `loadFromDisk()` acquires `InterProcessLock ("SplitMixMidiMap")` first and `lock` (`CriticalSection`) second (lines 133-135). `setLink()`, `clearLink()`, and `clearAll()` acquire `lock` first and then call `saveToDisk()`, which acquires `InterProcessLock ("SplitMixMidiMap")` second (lines 217-247, 181-182). If a host instantiates a second `SplitMixProcessor` off the message thread while the user changes a link on the message thread, the two locks can deadlock until the 2000 ms timeout expires and then proceed unlocked. Separately, `reloadIfChanged()` reads and writes `lastPollMs` and `lastMtime` without holding `lock` (lines 190-204), while `loadFromDisk()` and `saveToDisk()` write `lastMtime` under `lock`.
- **Fix:** Never hold `lock` while acquiring `InterProcessLock` or doing disk I/O. In `saveToDisk()`, snapshot `links` (or build the XML bytes) under `lock`, release `lock`, then acquire `fileLock` and write. In `loadFromDisk()`, read and parse the XML under `fileLock`, release `fileLock`, then acquire `lock` to update `links`, `lastMtime`, and the lookup tables. Guard `lastPollMs` and `lastMtime` under `lock`, and check the return value of `fileLock.enter (2000)`.

### 6. Truncated or malformed `SMX1` preset files pass validation and overwrite the active sound
- **Where:** `src/PluginProcessor.cpp:547-556`, `src/PluginProcessor.cpp:1726-1734`, `src/Presets.cpp:535-565`
- **Why:** In `SplitMixProcessor::readProject()`, when reading binary parts from an `SMX1` block, a negative `count`, a negative `size`, a `size` larger than `in.getNumBytesRemaining()`, or a stream that runs out before `count` parts are read does not fail or return `nullptr`. It pushes empty `MemoryBlock`s, leaves the stream misaligned for later parts, and returns the parsed XML anyway. `Presets::validatePresetXml()` only checks `<PARAM>` values and never verifies that `<SLOT part="...">`, `<SLOT statePart="...">`, or `<CABFILE part="...">` indices exist in `parts`. As a result, a truncated `.splitmix` file passes validation and mutates all parameters and slots instead of leaving the active sound untouched (`plan.md` section 5).
- **Fix:** In `readProject()`, validate `SMX1` structure strictly: fail (return `nullptr`) if `count < 0`, `count > 64`, `in.getNumBytesRemaining() < 4` before a part size, `size < 0`, or `size > in.getNumBytesRemaining()`. In `validatePresetXml()` (or `applyPresetPayload()` before mutating anything), verify that every referenced `part` and `statePart` attribute is a valid index in `parts`.

### 7. Stale latency in `prepareToPlay()` and skipped off-message-thread capture latency update
- **Where:** `src/PluginProcessor.cpp:360-367`
- **Why:** `prepareToPlay()` calls `engine.prepare (..., readParams())` on line 360 BEFORE updating `builtInAmpLatency` (line 361) and BEFORE calling `updateCaptureLatencies()` (line 363). At non-48 kHz sample rates (or after a sample-rate change), `readParams()` passes stale `ampAlign` values into `engine.prepare()`, so the initial `setLatencySamples (engine.getLatencySamples())` report is wrong until a later block and timer tick catch up. Worse, if a host calls `prepareToPlay()` off the message thread (which `HostedSlot::prepare()` explicitly supports), `updateCaptureLatencies()` is skipped with no `callAsync` fallback, leaving `.nam` capture latency stale for the entire session after a sample-rate change.
- **Fix:** Update `builtInAmpLatency` and capture latencies so initial alignment uses the new sample rate (or re-read `engine.prepare` / recompute after setting them), and when `prepareToPlay()` runs off the message thread, post `juce::MessageManager::callAsync ([this, a = alive] { if (a->load()) updateCaptureLatencies(); })`.

### 8. Out-of-order `callAsync` race in off-message-thread `setStateInformation()`
- **Where:** `src/PluginProcessor.cpp:628-651`
- **Why:** When a host calls `setStateInformation()` off the message thread, it posts `MessageManager::callAsync ([...] { restoreSlots (*shared, parts); })` without a generation check. If a second `setStateInformation()` (on-thread or off-thread) or a preset load runs before the queued lambda fires, the older lambda executes afterward and overwrites the newer slots, A/B sides, and preset selection with stale state.
- **Fix:** Add a `std::atomic<int> restoreGeneration { 0 }` member, increment it in `setStateInformation()`, `applyPresetPayload()`, and `applyBuiltInPreset()`, capture the value in the `callAsync` lambda, and return early if it no longer matches `restoreGeneration.load()`.

### 9. Tapping the already-active edited preset reverts newer edits to an older in-memory snapshot
- **Where:** `src/Presets.cpp:571-586`
- **Why:** Suppose the user edits preset X (change 1), steps to preset Y (saving change 1 in `editedMemory[X]`), steps back to X (restoring change 1 while leaving `editedMemory[X]` in the map), makes change 2 on X, and then clicks X again in the Presets list. Because `activeId == targetId`, line 572 does not update `editedMemory[X]`, and line 576 hits the old `editedMemory[X]` entry and calls `applyPayload (it->second)`, silently reverting change 2 back to change 1.
- **Fix:** Erase `editedMemory.erase (it)` when restoring an entry from `editedMemory` (the live processor now holds those edits and will re-snapshot them if the user steps away again), and return `true` as a no-op when `targetId == activeId`.

### 10. Removing a custom VST3 folder that overlaps a system VST3 folder prunes cached system plugins
- **Where:** `src/host/PluginList.cpp:511-531`
- **Why:** `removeUserFolder()` removes every cached VST3 plugin that is a child of `removed` unless another folder in `userFolders` covers it. It does not check the system default VST3 folders (`format->getDefaultLocationsToSearch()`, or `options.vst3Folders` in tests). If a user adds `/Library/Audio/Plug-Ins` or `C:\Program Files\Common Files\VST3` by mistake and then clicks Remove, all cached system VST3 plugins are deleted from `known` until the next scan.
- **Fix:** Check whether `pf` is a child of any folder in the active default/configured VST3 search path before adding it to `toDrop`.

---

## Nice-to-have

1. **Async plugin loads and quiet-window knob syncs can falsely set the preset Edited dot** (`src/host/HostedSlot.cpp:685`, `837-845`, `1160`; `src/PluginProcessor.cpp:1553-1560`)
   - When a preset or project contains an async-loading plugin (such as an AUv3) with linked knobs, `finishLoad()` runs after `applyPresetPayload()`/`restoreSlots()` has already released `suppressPresetEdited`, and `resolveLinks()` calls `knob->setValueNotifyingHost(value)`, which flips `presetDirtyFromParam = true`. Likewise, during the 1.5 s `quietUntil` window, delayed AU parameter notifications handled by `syncKnobsFromPlugin()` call `setValueNotifyingHost()` and mark the preset Edited even though `onSettingsChanged` is suppressed.
   - Suggestion: suppress `presetDirtyFromParam` when `syncKnobsFromPlugin` or `resolveLinks` runs during a quiet load (or skip `syncKnobsFromPlugin` while inside `quietUntil`).

2. **Delete-undo toast loses live `activeEdited` flag** (`src/Presets.cpp:738-742`, `775-776`)
   - If the active preset has unsaved live edits (not yet stepped away into `editedMemory`), deleting it and tapping the undo toast sets `activeEdited = backup.hadEdited` (`false`), clearing the Edited dot even though the live sound differs from the restored file.
   - Suggestion: store `backup.wasActiveEdited = (activeId == targetId && activeEdited);` and restore `activeEdited = backup.wasActiveEdited || backup.hadEdited;`.

3. **Double-tapping B while Side B is still loading asynchronously switches early** (`src/PluginProcessor.cpp:772-811`)
   - On the first tap of B with an async plugin, `sideBCreated` becomes `true` and `pendingSide = 1` keeps A playing. If the user taps B a second time before loading finishes, `sideBCreated` is already `true`, so `hearSide(1)` falls through to `finishHearSide(1)` while Side B is still `Status::loading`.
   - Suggestion: return early if `pendingSide == sideIndex` (or if the target side still has a slot in `Status::loading`).

4. **Brief ordering window in `finishHearSide()`** (`src/PluginProcessor.cpp:832-854`)
   - `heardSide.store(sideIndex)` executes before `ampSwitch.setTarget(&newSide.amp)`, `roomSwitch.setTarget(&newSide.room)`, and `engine.setUser*()`. Switching from a built-in amp on A to a plugin on B can briefly process one block with `Source::plugin` while `ampSwitch` still targets A's empty slot.
   - Suggestion: update `ampSwitch`/`roomSwitch` targets and `engine.setUser*()` before storing `heardSide`, or pair `heardSide` with `release`/`acquire`.

5. **Tiny knob echo in `HostedSlot::syncKnobsToHost()`** (`src/host/HostedSlot.cpp:277-283`)
   - Line 277 stores `owned->lastSent[ki].store(snapped)` unconditionally even when `std::abs(knob->getValue() - value) <= linkTolerance` skips updating `knob`. If the two differ by 0.001, the next audio block sends `knob->getValue()` back to the plugin.
   - Suggestion: set `owned->lastSent[ki].store(knob->getValue())` after the `if`, matching `resolveLink()` at line 846. Also guard `syncingFromPlugin` in `endKnobGestures()` (line 399) for consistency.

6. **Cross-platform path alignment for `MidiMap::defaultFile()` on Linux** (`src/Midi.cpp:80-87` vs `src/host/PluginList.cpp:348-357`)
   - `LocalSettings` and `PluginList` use `PropertiesFile::Options::getDefaultFile()` (`~/Noise Meld/...` on Linux), whereas `MidiMap::defaultFile()` uses `userApplicationDataDirectory` (`~/.config/Noise Meld/...` on Linux).
   - Suggestion: derive `MidiMap::defaultFile()` from `PluginList::defaultListFile().getSiblingFile ("Split Mix MIDI.xml")` (or a shared helper) so all three files sit side-by-side on macOS, Windows, and Linux.

7. **Transient `-1` window in `MidiMap::rebuildTables()`** (`src/Midi.cpp:108-129`)
   - Clearing all 2048 atomic cells to `-1` before writing the linked entries leaves a tiny window where unchanged links look unmapped on the audio thread.
   - Suggestion: compute local `nextCc` / `nextNote` arrays first, then store each cell once.

8. **Undo of slot changes and dead helper in `History`** (`src/PluginProcessor.cpp:1608-1621`, `src/History.h:55`, `src/History.cpp:204-223`)
   - When `applyHistorySnapshot()` restores slots (`snap.hasSlots`), call `dropFileReads(0..2)` so an in-flight background file read cannot overwrite the undone slot.
   - `History::recordSlotChange()` is unused now that all slot mutations use `beginGroup(..., true, ...)` / `endGroup(...)`; it can be removed to keep `History` lean.

9. **UI polish and edge cases**
   - `src/ui/Sheets.cpp:1312-1316`: when inline preset Rename fails validation (after pressing Return or clicking Save), `stopTyping()` has already run; calling `raw->search->startTyping()` on error lets the user fix the typo right away.
   - `src/ui/Sheets.cpp:417-423`: include `monoAmp()` in `layerPage`'s `onSync` rebuild trigger so toggling Amp Mono/Stereo via automation or MIDI reflows the Mute and Solo buttons under Width's 2-line note.
   - `src/ui/Sheets.cpp:1533-1553`: measure row heights in `licensesPage` via `drawRowText` instead of hardcoding `46.0f` per row, so longer attributions for real sound credits will not overlap when added later.
   - `src/PluginEditor.h:60-62`: declare `fileChooser` after `screen` (or call `fileChooser.reset()` in `~SplitMixEditor()`) so the async chooser is always torn down before `screen` is destroyed.
   - `src/ui/Widgets.cpp:75-79`: in `Button::createAccessibilityHandler()`, set `lastClickWasKey = true` before invoking `onClick()` so screen-reader activation of the A/B toggle switches sides cleanly.
   - `design/sound-candidates.md:27`: clarify that CC BY-SA 4.0 is formally one-way compatible with GPLv3 (not declared for AGPLv3), and that keeping the bundled IR files themselves under CC BY-SA 4.0 with attribution satisfies the license without relicensing them under AGPLv3.

---

## What's done well

- **Audio-thread discipline:** No `juce::String`, `DBG()`, `MessageManager`, `CriticalSection`, `SpinLock`, or `AudioBuffer::setSize()` anywhere in `processBlock`, `Engine::process`, `AmpStage::process`, `RoomStage::process`, `SlotSwitch::process`, or `HostedSlot::process`. `AudioProcessorListener::audioProcessorParameterChanged()` touches only lock-free atomics; gesture callbacks check `MessageManager::existsAndIsCurrentThread()`.
- **Parameter stability and versioning:** `room_stretch` uses `phase5Version = 3`, sits at the end of `createLayout()` and `allIdsInOrder()`, matches the mockup's log2 scale (`50 * 4^norm`), and appends exactly one line to `tests/parameters.golden.txt` and `tests/au-order.golden.txt`.
- **A/B architecture:** Fixed-lifetime `HostedSlot` members avoid lazy `unique_ptr` races; `SlotSwitch` fades smoothly without locks; `Engine`'s `ampPad` and `roomPad` run on every sample (preventing stale delay audio) and trigger `alignGain` dips on pad-only switches.
- **Safe preset file handling:** Atomic temp-write + byte-count verification + single rename, case-insensitive collision checks across all platforms, reserved Windows device-name checks, and a proper COM `IFileOperation` + `RecycleOnlySink` on Windows to refuse permanent deletion when the Recycle Bin is off.
- **UI and copy discipline:** Every header and sheet control meets the 44 pt touch target rule; `SearchBox` safely copies `onReturn`/`onEscape` before invoking them; `THIRD_PARTY.md` completeness is guarded automatically in `SplitMixUiTests`; and there are zero en dashes or em dashes across all Phase 5 files.

---

## Round 2

Verified commit `b6114ad` against all 10 must-fix findings, all 9 nice-to-have items, and the `juce-review` checklist.

### Verdict

**Safe (approved).** Every must-fix finding and every nice-to-have item from Round 1 is cleanly fixed with no new regressions, no audio-thread violations, and regression tests covering SysEx zero-allocation, truncated `SMX1` payloads, out-of-range part references, active edited preset reloads, Delete-undo Edited preservation, and non-48 kHz `prepareToPlay()` latency.

### Verification summary

- **Must-fix 1 (`Sheets.cpp:1189-1196`):** `settingsPage` now captures `juce::Component::SafePointer<SheetPage>` in the async `chooseFolder` callback and checks `safePage != nullptr` before setting `wantsRebuild`. Resolved.
- **Must-fix 2 (`Sheets.cpp:267, 1324, 1633-1638`):** `presetsPage` sets `page->autoStartTyping = true`, and `SheetLayer::open()` calls `page->search->startTyping()` after `addAndMakeVisible (*page)` and `setVisible (true)`, so `grabKeyboardFocus()` succeeds on every platform and format. Resolved.
- **Must-fix 3 (`Midi.cpp:328-404`, `HostTests.cpp:1147-1159`):** `MidiRouter::processMidi()` decodes 3-byte CC (`0xb0`) and Note-On (`0x90`, vel > 0) directly from `meta.data[0..2]` and skips non-3-byte events (including SysEx) without calling `meta.getMessage()`. Regression test confirms zero allocations with 24-byte SysEx, CCs, and Notes. Resolved.
- **Must-fix 4 (`Midi.h:133-138`, `Midi.cpp:325-326, 353-358, 390-395, 420-435, 514-529`):** `learningControl` and `learnGen` use acquire/release pairing, and `tick()` validates both `learnedGen == learnGen` and `learnedControl == learningControl` before accepting a captured message. Resolved.
- **Must-fix 5 (`Midi.h:83-84`, `Midi.cpp:136-290`):** `lock` is never held across `InterProcessLock` or disk I/O (`loadFromDisk()` reads under `fileLock` first then updates under `lock`; writers serialize under `lock` first then write under `fileLock`), `fileLock.enter (2000)` is checked, and `lastPollMs`/`lastMtime` are guarded under `lock`. Resolved.
- **Must-fix 6 (`PluginProcessor.cpp:552-575, 1761-1799`, `HostTests.cpp:975-999`):** `readProject()` rejects malformed or truncated `SMX1` payloads (bounds-checking `count`, remaining bytes, and part sizes), and `applyPresetPayload()` validates all `<SLOT part>`, `<SLOT statePart>`, and `<CABFILE part>` indices against `parts.size()` before mutating anything. Resolved.
- **Must-fix 7 (`PluginProcessor.cpp:361-373`, `HostTests.cpp:1016-1022`):** `prepareToPlay()` posts `callAsync` for `updateCaptureLatencies()` when called off the message thread, and re-aligns `engine` immediately if `builtInAmpLatency` or capture latency changed at the new sample rate. Resolved.
- **Must-fix 8 (`PluginProcessor.h:309`, `PluginProcessor.cpp:646, 667-671, 1819, 1871`):** `restoreGeneration` guards off-message-thread `callAsync(restoreSlots)` so stale state restores can never overwrite a newer project or preset load. Resolved.
- **Must-fix 9 (`Presets.cpp:571-591`, `HostTests.cpp:1001-1011`):** `Presets::load()` returns early on `targetId == activeId` and erases `editedMemory` on restore so newer live edits are never reverted to an older snapshot. Resolved.
- **Must-fix 10 (`PluginList.cpp:513-533`):** `removeUserFolder()` preserves cached VST3 plugins still covered by `options.vst3Folders` or default VST3 search paths before pruning. Resolved.
- **All 9 nice-to-have items & `ChangeDetails` disambiguation:** All verified clean (`HostedSlot::quietKnobSync` + quiet-window guard in `syncKnobsFromPlugin()`, `DeletedBackup::wasActiveEdited`, `hearSide` loading guard, `finishHearSide` release/acquire ordering, `syncKnobsToHost` `lastSent` and `endKnobGestures` guard, Linux `MidiMap::defaultFile()` path alignment, single-pass `MidiMap::rebuildTables()`, `dropFileReads` in `applyHistorySnapshot()`, removed unused `History::recordSlotChange()`, `presetsPage` rename error re-focus, `layerPage` `monoAmp()` rebuild check, dynamic `licensesPage` row heights, `fileChooser.reset()` in `~SplitMixEditor()`, `Button` accessibility `lastClickWasKey`, `design/sound-candidates.md` license clarification, and `juce::AudioProcessor::ChangeDetails` qualification). Zero en dashes or em dashes across all modified files.
