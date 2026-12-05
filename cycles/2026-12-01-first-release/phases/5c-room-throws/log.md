# Phase 5c log: Independent Clean and Amp room throw faders

**Built:** 2026-12-05. The approved plan is `plan.md` in this folder.

## What's new in the plugin

- **Room send panel between Amp and Room.** Replaces the old binary `"Room hears the amp"` switch with a dedicated `ROOM SEND` panel (`pre-fader`) holding two side-by-side horizontal throw faders: **Clean** (green, `0%` default) and **Amp** (orange, `100%` default). The window stays `960 x 736`, with all four Amp and Room tiles staying aligned column for column.
- **Fast dub-style reverb throws, DAW automation, and MIDI learn.** Click or drag either throw bar for instant pre-fader throws into the room (moving or muting the Clean or Amp mix bars never cuts a throw), hold Shift for fine drag, double-click or Option-click to reset to default (`0%` / `100%`), or tap either value pill (or right-click / press-and-hold the track) for exact steps, Reset, and MIDI learn.
- **Two new DAW parameters at the end.** **"Room send clean"** (`room_send_clean`, parameter 54) and **"Room send amp"** (`room_send_amp`, parameter 55) are appended with version hint 5. Legacy `room_hears` stays in place for DAW parameter stability, and older v1 to v5 projects/presets saved with `"Amp and clean"` (or with the Amp off) migrate `room_send_clean` to `100%` automatically.
- **Clear off states and live A/B morphing.** Turning `AMP` off dims only the Amp throw bar while leaving the Clean throw wherever you set it (no hidden auto-routing). Turning `ROOM` off dims both throws and notes `"Room is off"`. Both throws glide smoothly across A/B morphs in audio and on screen.

## What was built

| Part | Files |
|---|---|
| Mockup & design docs | `design/mockup/kit.css`, `design/mockup/kit.js`, `design/mockup/1-plugin.body.html`, `2-logo-colors-sound-path.body.html`, `3-controls-and-slots.body.html`, `4-daw-midi-gestures.body.html`, `design/README.md`, rebuilt `design/mockup/built/*.html`. Mockup screenshots in `screenshots/mockup-*.png`. |
| DAW parameters, presets & MIDI | `src/Parameters.h`, `src/Parameters.cpp` (`phase5cVersion = 5`, `room_send_clean` 0% default, `room_send_amp` 100% default), `tests/parameters.golden.txt` and `tests/au-order.golden.txt` (+2 appended lines each, 55 parameters total), `src/Presets.cpp` (factory presets updated to `room_send_clean = 100%`), `src/Midi.h`, `src/Midi.cpp` (`numControls = 28`, continuous CC learn for both throws). |
| Engine & Processor | `src/engine/EngineParams.h` (`roomSendClean`, `roomSendAmp`), `src/engine/Engine.h`, `src/engine/Engine.cpp` (smoothed pre-fader throws, A/B morph interpolation, asymmetric 30 ms attack / tail-aware release `roomPower` with `0.01f` floor so pulling throws to 0% during long tails never over-scales Level match), `src/PluginProcessor.h`, `src/PluginProcessor.cpp` (state version 6, v1 to v5 migration on heard side, unheard `<SIDE>`, and presets, per-side `AtomicParams`). |
| UI | `src/ui/Ui.h`, `src/ui/Ui.cpp`, `src/ui/Widgets.h`, `src/ui/Widgets.cpp` (`ThrowFader` with colored track fill, crisp handle, zero-jump Shift drag, double-click/Option-click reset, touch-hold/right-click sheet, live A/B morph display override), `src/ui/Screen.h`, `src/ui/Screen.cpp` (`ROOM SEND` panel `(140, 410, 338, 80)`, non-overlapping 44 pt touch zones for value pills and throw bars, Amp-off and Room-off dimming), `src/ui/Sheets.cpp` (removed obsolete `"The room hears"` row from Settings), `src/ui/Help.cpp` (`send_clean`, `send_amp`, updated `pwr_amp`). |
| Tests | `tests/EngineTests.cpp` (`testRoomThrows`: 0%/0% silence, 6 dB throw scaling, pre-fader isolation, A/B morph blend, dub-throw Level match stability), `tests/HostTests.cpp` (`testPhase5cRoomThrows`: v6 save/reload on A and B, v5 `room_hears=1` and `amp_on=0` migration on both sides, v6 non-overwrite, MIDI learn, factory preset check), `tests/UiTests.cpp` (Phase 5c coordinates, drag/Shift/reset/sheet/dimming/morph checks, `room-throw-*.png` shots). |

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 4 of 4 passed: `engine`, `ui` (321/321), `host`, `parameter_list` (55 parameters, 2 new lines appended). Zero compiler warnings. |
| `scripts/check-local.sh` | `pluginval` 1.0.4 strictness 10: VST3 SUCCESS, AU SUCCESS. `auval -v aumf Spmx Nmld`: AU VALIDATION SUCCEEDED. |
| Independent review (`review.md`) | Verdict: Warnings only (zero must-fix issues). All 5 follow-up items addressed and re-verified. |
| Pictures | Mockup shots (`screenshots/mockup-*.png`) and plugin shots (`screenshots/plugin/*.png`) compared side by side across Dark, Light, Soft, active throw, and Amp-off states. |

## After the review: one head for every panel (2026-12-05)

Michael looked at the screen and said: "a lot of the layouts for the section headings and paddings are all different. let's be consistent". Then: "the scope is different obviously", so the display was left alone.

What was wrong, measured in the mockup: the middle of a panel's name sat 27 points under the panel's top edge in In, Mix and Out, 24 in Amp and Room, 21 in A/B Morph and 16 in Room send. The name started 17 from the left edge in five panels and 15 in two. "pre-fader" sat at the right, where the other panels have keys and values. The gaps between the panels were 12, but 10 around Room send.

What changed, mockup first and then the plugin:

- One head rule for In, A/B Morph, Amp, Room send, Room, Mix and Out. It is written in `design/README.md` ("The head of a panel"). In the mockup it is `.ph` in `design/mockup/kit.css`; in the plugin it is `headRow` in `src/ui/Screen.cpp`.
- Room send is 88 tall (was 80). Amp and Room are 218 tall each (were 224). All gaps between panels are 12.
- "pre-fader" is now a note after the name, like "Built in" in Amp and Room.
- Flip is 28 tall (was 32), so it fits on the name's line. Its touch area is still 44.
- The In and Out bars are 8 taller and the mix bars 12 taller, because every body now starts 41 under its panel's top edge.
- In the Soft style every panel name has the text color. Four were gray and three were not.

Files: `design/mockup/kit.css`, `design/mockup/kit.js`, `design/mockup/built/*.html`, `design/README.md`, `src/ui/Screen.cpp`, `src/ui/MixBars.cpp`, `tests/UiTests.cpp` (new places for the test taps only).

Checks: `ctest` 4 of 4 (`ui` 321 of 321), and `scripts/check-local.sh` ended with no failure (pluginval strictness 10 on the VST3 and the AU, and auval). No separate reviewer looked at this change. The old pictures are in `screenshots/before-heads/`; the pictures in `screenshots/` and `screenshots/plugin/` are new.

## After the review: the throws are as tall as the morph slider (2026-12-05)

Michael asked: "can we make the vertical height of the room sends the same vertical height as the morph slider?"

- A throw's track is 26 tall (was 18), and its handle is 12 by 26 (was 10 by 18): the A/B Morph slider's own sizes.
- Room send is 92 tall (was 88). Amp and Room are 216 each (were 218): the tiles are 5.5 under the name row (were 6.5), and the values are 10 above the bottom edge (were 11).
- In the plugin both sliders now use one handle and one corner size (`paintSliderHandle` and `sliderTrackRadius` in `src/ui/Widgets.cpp`). This also set the morph track's corners to 8 in the Screen style, as in the mockup. They were 13 in the plugin since phase 5b.

Files: `design/mockup/kit.css`, `design/mockup/kit.js`, `design/mockup/built/*.html`, `design/README.md`, `src/ui/Widgets.cpp`, `src/ui/Widgets.h`, `src/ui/Screen.cpp`, `tests/UiTests.cpp` (new places for the test taps only).

Checks: `ctest` 4 of 4 (`ui` 321 of 321). `scripts/check-local.sh`: pluginval strictness 10 on the VST3 SUCCESS and on the AU SUCCESS, and auval "AU VALIDATION SUCCEEDED". No separate reviewer looked at this change.

## After the review: a layout review of all four looks (2026-12-05)

Michael asked: "please review the layout in both screen and soft and light and dark and make changes that you recommend. I see some of the controls are too close to each other in the soft mode, and there may be other issues". While it ran he added: "is the spacing consistent in the places it should be? spacing between headings and the controls below them the layout should be consistent as much as possible, or in ways that matter".

How it was reviewed: sharp pictures of the mockup in all four looks (`shot.py --scale 2`), cut into close-ups, and every gap measured with `measure.py`. The layout is the same in every look, so a fault shows in all four. Soft shows it most, because its soft shadows fill a small gap.

What was found, and what was done:

| Found | Done |
|---|---|
| The name row was 5.5 from the tiles under it. Flip and the switch were 5 from the name row. | The name row's keys are 36 tall (were 44), with a 44 touch. Now 8 above the row and 8.5 under it. |
| The Level match switch was 5 from the mix bars. | The body of every panel starts 44 under the top edge (was 41). |
| The mix bars were 8 apart, and in Soft their shadows joined. The tiles were 10 apart. | The bars are 14 apart and the tiles 13, 14 and 13. Both rows now go from edge to edge of the panel's inside, as the name row does. |
| The space under a heading was not the same everywhere: 11 in most panels, 15 in A/B Morph, 3 in Room send. | 11 in all seven. For this the A/B Morph panel and the display are 90 tall (were 96), Room send is 102 (was 92), Amp and Room are 214 (were 216), Mix is 554 (was 548). |
| The In and Out bars were 83 wide, 2.5 wider than the panel's inside, on half pixels. | 78 wide, on whole pixels. Their meter columns are 4 apart, as on the mix bars. |
| The name under a mix bar was 4 under it; under an In or Out bar, 6. | 6 on all five. |
| The A/B slider row and the name row had gaps of 8 and of 6. | 8 in both. The slider and the name key are both 208 wide, one over the other. |
| In a sheet, raised keys one above the other were 2 apart (minus and plus, "8 knobs", "Link"). | Raised keys in a sheet's rows are 36 tall with a 44 touch: 10 apart. |
| In a sheet, a group's name, its notes and its rows started 6, 8 and 14 in. | All start 14 in. |

Looked at and left alone: the display's own label (Michael: "the scope is different obviously"), the header, the size of the tiles, M and S (4 apart in a pair on purpose), and the space under the last thing in a panel (9 or 10 in the short panels, 13 in In, Mix and Out).

Files: `design/mockup/kit.css`, `design/mockup/kit.js`, `design/mockup/built/*.html`, `design/README.md`, `src/ui/Screen.cpp`, `src/ui/MixBars.cpp`, `src/ui/Sheets.cpp`, `tests/UiTests.cpp` (new places for the test taps only).

Checks: `ctest` 4 of 4 (`ui` 321 of 321). `scripts/check-local.sh`: pluginval strictness 10 on the VST3 SUCCESS and on the AU SUCCESS, and auval "AU VALIDATION SUCCEEDED". No separate reviewer looked at this change. Pictures: `screenshots/` and `screenshots/plugin/` are new; `screenshots/before-layout-review/` holds the four looks as they were.

## Not checked by the builder

- **Live Bitwig and Reaper check (fresh VST3, AU, CLAP, and Standalone installed locally):**
  1. Perform live Clean and Amp dub throws into a long hall reverb while automating or muting the Clean and Amp mix bars to confirm pre-fader throws feel responsive and Level match stays smooth on the tail.
  2. Test MIDI learn on `Room send clean` and `Room send amp` from a hardware fader/knob.
  3. Test morphing A to B between an Amp-only room send and a Clean-only room send.
- **Windows and Linux in a real DAW**, and **real touch** on the Lenovo (CI verifies builds and unit tests on all three platforms).
