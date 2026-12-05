# Phase 5c plan: Independent Clean and Amp room throw faders

**Goal:** Replace the binary "Room hears" switch between the Amp and Room panels with a **Room send** panel holding two independent pre-fader horizontal throw faders: **Clean** (green, 0% default) and **Amp** (orange, 100% default). Users can dial exact pre-fader room feeds, throw dub-style reverb sends live, automate both from the DAW, MIDI-learn both, and morph both across A/B.

## Decisions locked with Michael (2026-12-05)

1. **Placement:** Right below `AMP` in place of the `"Room hears the amp  pre-fader"` strip. Window stays `960 x 736`. `AMP` and `ROOM` trim from `244 px` to `224 px` each (removing spare blank space between the model name pill and the four tiles), turning the `36 px` strip into a **`338 x 80 px` Room send panel** with `10 px` gaps above and below (`224 + 10 + 80 + 10 + 224 = 548 px`).
2. **Defaults:** **Amp 100%, Clean 0%** so existing presets and the Default sound stay identical, and Clean is ready to throw up into the room at any time.
3. **When `AMP` is switched off:** Simply dim the Amp throw bar (since the amp is off) and leave the Clean throw bar wherever the user set it, with no hidden auto-routing. When `ROOM` is switched off, dim the entire Room send panel and show `"Room is off"` on the right.

## Exact layout coordinates (from `design/mockup/measure.py`)

- `AMP` panel: `(140, 176, 338, 224)` -> header row `y = 184`, selector row `y = 221`, four tiles `y = 273.5`.
- `ROOM SEND` panel: `(140, 410, 338, 80)` -> header row `(153, 418, 312, 16)` (`↓ ROOM SEND` left, `pre-fader` / `Room is off` right).
  - Clean throw (`send_clean`): `(153, 437, 150, 43)` -> top label/value row `y = 437..456`, horizontal track `(153, 461, 150, 18)`.
  - Amp throw (`send_amp`): `(315, 437, 150, 43)` -> top label/value row `y = 437..456`, horizontal track `(315, 461, 150, 18)`.
- `ROOM` panel: `(140, 500, 338, 224)` -> header row `y = 508`, selector row `y = 545`, four tiles `y = 597.5`.

## Build plan

1. **Parameters, golden lists, presets, and MIDI learn:**
   - Keep `room_hears` in place in `src/Parameters.cpp` (IDs never change).
   - Append two new parameters at the end with `phase5cVersion = 5`:
     - `53 | room_send_clean | v5`: `"Room send clean"`, `0%..100%`, step `0.1%`, default `0.0%`.
     - `54 | room_send_amp | v5`: `"Room send amp"`, `0%..100%`, step `0.1%`, default `100.0%`.
   - Append those 2 lines to `tests/parameters.golden.txt` and `tests/au-order.golden.txt` (55 parameters total).
   - Update `src/Presets.cpp` factory presets that previously set `room_hears = 1` to set `room_send_clean = 100.0f`.
   - Bump `MidiMap::numControls = 28` in `src/Midi.h/.cpp` to include `room_send_clean` and `room_send_amp` (continuous CC learn).
2. **State version 6 & v1..v5 migration (`src/PluginProcessor.h/.cpp`):**
   - Bump `stateVersion = 6`.
   - Add `roomSendClean` and `roomSendAmp` to `AtomicParams` and `RawParams`, synced in `captureRawParams()`, `readParams()`, and `syncAtomicParams()`.
   - On state/preset load when `room_send_clean` / `room_send_amp` are absent (older v1..v5 DAW projects or user presets), migrate `room_hears == 1` to `room_send_clean = 100.0f` and `room_send_amp = 100.0f`.
3. **DSP engine (`src/engine/EngineParams.h`, `src/engine/Engine.h/.cpp`):**
   - Replace `bool roomHearsClean` in `SideEngineParams` with `float roomSendClean = 0.0f; float roomSendAmp = 1.0f;` (linear gain `0..1`).
   - Interpolate `roomSendClean` and `roomSendAmp` linearly in `lerpSide()` for smooth A/B morphing.
   - Smooth `feedAmp` toward `eff.ampOn ? eff.roomSendAmp : 0.0f` and `feedClean` toward `eff.roomSendClean` (20 ms click-free smoothing).
   - Update `roomPower` in Level match to track `sa * sa * g * g + sc * sc` (floored at `0.01f`, fast attack ~30 ms and tail-aware release so pulling a throw down to 0% never over-scales a ringing reverb tail).
4. **UI (`src/ui/Ui.*`, `src/ui/Widgets.*`, `src/ui/Screen.*`, `src/ui/Sheets.cpp`, `src/ui/Help.cpp`):**
   - Add `roomSendClean` and `roomSendAmp` to `ui::Params`, `ui::control()`, and `Control::Kind::percent`.
   - Add a reusable `ThrowFader` widget in `src/ui/Widgets.h/.cpp` matching the locked mockup: colored track fill (`cleanM`/`ampM`, dimmed to `muteFill` when disabled), crisp `10 x 18` handle with center hairline, direct click/drag throws, incremental Shift fine drag (zero jump), double-click and Option/Cmd-click reset to default (`0%` / `100%`), scroll wheel, keyboard arrows/Home/End, right-click and touch-hold sheet, floating value bubble, and `setDisplayReal()` override for live A/B morphing.
   - Update `Screen` to render the `ROOM SEND` panel (`(140, 410, 338, 80)`), place both `ThrowFader` bars and their clickable value pills (`cleanSendValue`, `ampSendValue`) opening the standard control sheet (`-`/`+`, Reset, MIDI learn), update `unitTop = { 176.0f, 500.0f }` and tile y-offsets, and drive both throws live during A/B morphing in `Screen::tick()`.
   - Remove the obsolete `"The room hears"` segmented control from `SettingsPage` in `src/ui/Sheets.cpp`.
   - Update `src/ui/Help.cpp` with `send_clean`, `send_amp`, and updated `pwr_amp` help text.
5. **Tests, review, and validation:**
   - Update `tests/EngineTests.cpp` for independent Clean/Amp throws, Amp-off behavior (Clean throw still feeds Room, Amp throw silenced, no hidden auto-routing), A/B morphing of throws, and dub-throw Level match stability.
   - Update `tests/HostTests.cpp` for state v6 save/reload and v5 `room_hears = 1` migration.
   - Update `tests/UiTests.cpp` for the new coordinates, throw dragging/reset/MIDI sheet, Amp-off/Room-off dimming, A/B mid-morph live display, and capture plugin screenshots.
   - Run an independent `juce-review`, fix any findings, run `ctest`, `scripts/install-local.sh`, `scripts/check-local.sh` (`pluginval` strictness 10 VST3 & AU + `auval`), push to `main`, and verify Mac, Windows, and Linux CI green.
