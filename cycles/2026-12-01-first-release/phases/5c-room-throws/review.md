# Phase 5c Review: Independent Clean and Amp Room Throws

## Verdict

**Warnings only.** The DSP, audio-thread safety, parameter stability, legacy state migration, MIDI learn, and UI implementation are solid and ready to ship. No must-fix issues were found; a few minor polish and test-coverage warnings are listed below.

## Audio and JUCE Checklist

- **Audio-thread safety:** Clean. Zero allocations, zero locks, zero logging or I/O, and zero APVTS/ValueTree calls in `processBlock` or `Engine::processChunk`. `raws.roomSendClean` and `raws.roomSendAmp` are cached once at construction via `getRawParameterValue()`. `Side::AtomicParams` updates are paired with `release`/`acquire` fencing on `liveParamSide` and `sideBReady`. `Engine::prepare` resets `feedAmp`, `feedClean`, `roomAttackEase`, and `roomPower` unconditionally, and `feedAmp`/`feedClean` call `skip(n)` while Room is off so turning Room back on never ramps from stale values.
- **Level match numerics:** Clean. `getRoomTailSeconds()` is a lock-free atomic load. `roomPower` uses a 30 ms attack and a tail-aware release (`0.15 s` to `1.5 s`, scaled from room tail) with a `0.01f` floor (`rg >= 0.1f`, `roomUnscale <= 10.0f`), so cutting a throw during a long reverb tail stays finite, denormal-free, and does not over-unscale the ringing tail.
- **Parameter stability:** Clean. `room_hears` stays at index 33 (`v1`). `room_send_clean` (index 53, `0.0%` default) and `room_send_amp` (index 54, `100.0%` default) are appended at the end with `phase5cVersion = 5`. Both `tests/parameters.golden.txt` and `tests/au-order.golden.txt` only append those two lines (55 parameters total).
- **State serialization and v1..v5 migration:** Clean. `stateVersion` is `6`. `setStateInformation`, `restoreOneSide`, and `applyPresetPayload` migrate missing `room_send_clean` to `100.0` whenever `room_hears >= 0.5` or `amp_on < 0.5`, preserving the exact sound of older v1..v5 projects and user presets without touching v6 saves that already contain `room_send_clean`. Factory presets 3 and 10 are updated to `roomSendClean = 100.0f`. A/B switching, preset save/load, and Undo/Redo all carry both parameters via `allIdsInOrder()`.
- **MIDI learn:** Clean. `MidiMap::numControls` is `28` with matching 28 entries in `midi::controls()`. Links persist by parameter ID string in `Split Mix MIDI.xml`, so inserting before `ab_morph` keeps existing user mappings intact. `MidiRouter::processMidi` remains lock-free and allocation-free.
- **UI and visual parity:** Clean. `ThrowFader` properly brackets gestures via `Param::drag()`/`Param::end()` (including on `setQuiet(true)`, touch-hold, and destruction), never jumps on Shift press or release mid-drag, resets on double-click and Option/Cmd-click (Alt/Ctrl on Windows/Linux), and glides smoothly during A/B morph without writing APVTS. Touch targets are 44 pt tall with zero overlap (2 pt clearance above Room's Flip and Power touch areas). Screenshots match the locked mockup across Light, Dark, Screen, Soft, Amp-off, and Room-off states.
- **Cross-platform compilers (MSVC/GCC):** Clean. Member initializer order matches declarations (`Engine::Unpredicted`, `Screen`, `ThrowFader`), float/double casts are explicit, and removed unused lambda captures in `Sheets.cpp` avoid unused-capture warnings.

## Must-Fix Findings

None.

## Warnings and Nice-to-Have Items

1. **Focus ring and Help highlight box on the Room send pills and throw bars (`src/ui/Screen.cpp:786-789`, `src/ui/Screen.cpp:153-160`, `src/ui/Widgets.cpp:56-62`):**
   - `cleanSendValue` and `ampSendValue` place `shape` at `y = 412..456` (`44 pt` tall) and `ThrowFader` places `shape` at `y = 456..500` (`44 pt` tall) to keep 44 pt non-overlapping touch zones. Because `Widget::paintFocusRing` and `HelpOverlay::paint` outline `box()`/`getShape()`, keyboard focus and Help mode draw an outline taller than the visible 19 pt pill (covering `"pre-fader"` in the header row) or extending past the bottom edge of the Room send panel (`y = 490`). Also, hovering `"pre-fader"` in Help mode hits `ampSendValue` and shows the Amp send help text.
   - Suggested follow-up (optional): override a visual focus/help rect helper (or draw `paintFocusRing` around `track()` in `ThrowFader` and `pillBox` in `sendPill`) while keeping `touchArea()` at 44 pt.

2. **Expand legacy v5 migration tests (`tests/HostTests.cpp:1675-1706`):**
   - `testPhase5cRoomThrows` tests v5 migration when `room_hears = 1` on the heard side. Adding quick checks for (a) v5 `amp_on = 0` with `room_hears = 0` migrating `room_send_clean` to `100%`, (b) v5 migration on an unheard Side B (`<SIDE>`), and (c) v6 state with `amp_on = 0` and `room_send_clean = 0%` staying at `0%` would lock down all migration branches.

3. **Stale comments referencing the old room feed (`src/engine/Engine.h:22`, `src/ui/Sheets.cpp:1027`):**
   - `src/engine/Engine.h:22` still says `clean alone if the amp is off`.
   - `src/ui/Sheets.cpp:1027` still mentions `what the room hears` in the settings section comment.

4. **Unused legacy `roomHears` plumbing (`src/PluginProcessor.h:206,302`, `src/PluginProcessor.cpp:179,1034`, `src/ui/Ui.h:84`, `src/ui/Ui.cpp:60`, `src/ui/Screen.cpp:982`):**
   - Keeping `room_hears` in `Parameters.cpp` is required for DAW compatibility, while `raws.roomHears`, `atomicParams.roomHears`, `ui::Params::roomHears`, and `p.roomHears.index()` in `Screen::stateSignature()` are no longer used by the engine or UI. Harmless to keep or trim later.

5. **Multi-button mouse edge case in `ThrowFader::mouseDown` (`src/ui/Widgets.cpp:1185-1202`):**
   - Matches `MorphFader`: middle-click is not ignored (no `isLeftButtonDown()` check), and a right-click while already holding left-click mid-drag opens the sheet without first clearing `pressed` and calling `param.end()`. Low risk in normal use, easy to harden alongside `MorphFader` in a future polish pass.

### Builder follow-up

All 5 items above were addressed before final validation:
1. `ThrowFader::paint()` now draws its keyboard focus ring tightly around `track().expanded (3.0f)`.
2. Added `HostTests` cases for v5 `amp_on = 0` migration, v5 unheard Side B `<SIDE>` migration, and v6 `amp_on = 0` + explicit `room_send_clean = 0%` non-overwrite.
3. Updated the stale comments in `src/engine/Engine.h` and `src/ui/Sheets.cpp`.
4. Removed unused `roomHears` plumbing from `PluginProcessor.h/.cpp`, `Ui.h/.cpp`, and `Screen.cpp` while keeping `room_hears` in `Parameters.h/.cpp`, golden files, and v1..v5 migration.
5. Hardened `ThrowFader::mouseDown` to end any active drag gesture before opening the popup sheet and ignore non-left mouse buttons.

---

# Post-5c Layout Changes Review (`00ad69e..c6fed0a`)

**Reviewed:** 2026-12-05 (separate reviewer agent with `juce-review`)
**Scope:** One head for every panel, Room send throws matching A/B Morph height, and the 4-look layout review (`src/ui/`, `design/mockup/`, `design/README.md`, `tests/UiTests.cpp`).
**Verdict:** Must-fix (3 UI/layout findings + 4 nice-to-have warnings; JUCE thread safety, APVTS gestures, lifetimes, HiDPI scaling, and core 4-look visual parity passed).

## Findings and resolution

| # | Finding | Severity | Status |
|---|---|---|---|
| 1 | `tilePage` `Learn` button (`src/ui/Sheets.cpp:496`) missed the 36 pt row-key height update (still 44 pt / radius 22 vs mockup's 36 pt / radius 18). | must-fix | Fixed (`rowKeyInset`, `rowKeyHeight`, `rowKeyRadius`, 4 pt slop). |
| 2 | 3 pt vertical touch-target overlap between panel-head controls (`morphValue`, `amp.flip`, `amp.power`, `room.flip`, `room.power`) and the 36 pt rows below them, shrinking reachable hit height to 41 pt. | must-fix | Fixed via asymmetric `Widget::setSlop(l, t, r, b)` in `Widgets.h/.cpp` + matching CSS `::before` insets in `design/mockup/kit.css` (rebuilt `built/*.html`). Added pairwise sibling touch-overlap audit to `tests/UiTests.cpp`. |
| 3 | Oversized keyboard focus rings and Help highlight boxes on `cleanSendValue`, `ampSendValue`, `ThrowFader`, and `MorphFader`; hovering `"pre-fader"` in Help mode hit `cleanSendValue`. | must-fix | Fixed via `Widget::focusBox()` / `focusRadius()` / `helpUsesFocusBox`, tight `19` pt visual bounds on `cleanSendValue`/`ampSendValue` with `25` pt top touch slop, and Help test on `"pre-fader"`. |
| 4 | Soft mode right padding on `morphValue` and send pills was 4/2 pt in C++ vs 9/8 pt in CSS. | nice-to-have | Fixed (`9.0f` / `8.0f` in `Screen.cpp`). |
| 5 | Pre-existing 1 pt overlap between `inputFader`/`outputFader` and `inputName`/`outputName`. | nice-to-have | Fixed (removed unnecessary 3 pt slop on 44 pt `inputName`/`outputName` in C++ and CSS). |
| 6 | Stale `.pl.demo .unit { height: 216px; }` and `Now 9.5.` comment in `design/mockup/kit.css`. | nice-to-have | Fixed (`214px` and `Now 8.5.`). |
| 7 | `testRules()` explicit checklist did not list the four Phase 5c Room send controls. | nice-to-have | Fixed in `tests/UiTests.cpp`. |

**Post-fix checks:** `python3 design/mockup/build.py` clean; `ctest --test-dir build` 4/4 passed (including pairwise touch-overlap checks across main screen and all 9 sheets); `scripts/install-local.sh` and `scripts/check-local.sh` passed (`pluginval` strictness 10 VST3 and AU SUCCESS, `auval` exited 0).
**Round 2 recheck (2026-12-05):** **Pass** (separate reviewer verified all 3 must-fix and 4 nice-to-have fixes with zero open findings).
