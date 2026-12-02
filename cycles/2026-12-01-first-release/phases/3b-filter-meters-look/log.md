# Phase 3b log: Filter, meters and the look

**Built:** 2026-12-02. The mockup work is in commits `8f71e81` to `6aa08b0` (and `e6a921a` for the roadmap). The plugin code is `ec44a31`. This log and the pictures are in the commit after it.

## What's new in the plugin

- **A Filter knob in the Amp panel and in the Room panel**, like a DJ filter. The middle is off. Turn it up for a low cut (20 to 500 Hz), down for a high cut (20 kHz down to 1 kHz). The tile's name says which: Filter, Low cut or High cut. In the Amp, the low cut sits before the amp and the high cut after it. In the Room, both sit after the room.
- **A DAW shows "Amp filter" and "Room filter".** "Amp low cut" is gone.
- **Meters that read like meters:** green, then yellow from −12 dB, then red from −3 dB. A line holds the loudest moment for 1.4 seconds, and the number under the meter shows it.
- **Input and Output are faders** beside their meters. A touch never makes the level jump: the fader moves with your finger from where it is. Tap the name under a fader for exact steps.
- **The mix bars show the sound.** The pale part is the level you set; the bright part is that layer's sound right now. A muted bar turns gray.
- **A display across the top.** Scope shows the wave of each layer and the sound going out. Tap it for Blend: the last 8 seconds, split into the three layers. The window is now 960 by 736 at 100%.
- **The logo's three waves pulse with the three layers.**
- **A new look, Screen,** is the default: hard edges, keys on a lip, and the Mix panel and the display as screens where the layers glow. In the light theme those screens are charcoal. **Soft**, the look of phase 3, is the second choice in Settings, under Style.
- **Mute and Solo are round M and S buttons.** Input and Clean are green.
- **Fixed along the way:** the A and B chip sits in the middle of its groove, and the panels end 12 points above the bottom of the window (they ran past it).

## What was built

| Part | Files |
|---|---|
| The Filter's math | `src/engine/FilterMap.h` (new): side, amount, the two corners, and the way back from a typed frequency. Used by the parameters, the engine and the screen. |
| Parameters | `src/Parameters.*`: `amp_filter` "Amp filter" in the place of `amp_low_cut`, range −100 to +100, default 0, version hint 1; `room_filter` "Room filter" at the end, version hint 2 (`phase3bVersion`). Value text "Off", "Low cut 110 Hz", "High cut 1.8 kHz"; typed text read back (`filterFromText`). `filterHzText` is public for the screen. |
| Golden files | `tests/parameters.golden.txt` and `tests/au-order.golden.txt`, rewritten once with `SplitMixParameterTest ... --write`, on purpose (see below). |
| Engine | `src/engine/DspHelpers.h`: `CutFilter`. `AmpStage`: low cut before Drive, high cut after Cab. `RoomStage`: both after Tone. `Engine`: `takeLayerPeaks()` (three atomics, before the bars) and `readScope()` (a ring of 4 × 8192 relaxed atomic floats on the heap: Clean, Amp and Room as heard, and the output, all mono). `EngineParams`: `ampFilter`, `roomFilter` in place of `lowCutHz`. |
| Processor and window | `src/PluginProcessor.*`: the two filter parameters, the new feeds, `stateVersion` 2. `src/PluginEditor.*`: the Host's new calls, 960 by 736. |
| Theme | `src/ui/Theme.*`: a palette per style and theme (`palette (Style, dark)`), and `mixScreenPalette (dark)` for the Mix panel's screen. New colors for the Screen surfaces, the display, the value windows, green Clean, the bars' pale, bright and line colors, and the mute gray. |
| Surfaces | `src/ui/Shadows.*`: the `box::` functions draw by style (Soft shadows, or Screen's edges, top light line and lip); new `box::panel`, `box::darkScreen`, `box::glow`. |
| Parts | `src/ui/Widgets.*`: `Widget::pal()` and `onMixScreen`; `Tile` names by side and values in value windows; new `Fader`; new `Meter` (zones, segments in Screen, peak line, the number placed under the column); new `Display` (scope and blend). `src/ui/Ui.*`: the Filter in the control table, `controlName`, `drawValue` with `ValueTone`, the Host's new calls. |
| Mix bars | `src/ui/MixBars.*`: pale and bright parts, glow and segments in Screen, `setLive`, M and S, new places. |
| Screen | `src/ui/Screen.*`: the 960 by 736 layout, the display, the faders and their names, four tiles per panel, panels by style, the Mix screen, the logo's waves, the A and B groove. |
| Settings, help, icons | `src/ui/Sheets.cpp` (a Style row), `src/ui/LocalSettings.*` (the style, default Screen), `src/ui/Help.cpp` (copied from `H` in `kit.js` by script), `src/ui/Icons.*` (the Filter icon, a flat Clean line at 0%, the logo's wave strength). |
| Tests | `tests/EngineTests.cpp`: the Filter (map, cuts at 44.1 and 48 kHz, no change near the middle, no click through the middle), the layer peaks and the display feed. `tests/UiTests.cpp`: every place moved to the new layout, and new checks for the Filter tiles, faders, meters, bars, M and S, the display, the style and the A and B groove. `--shots` and `--cost` cover both styles. |
| Windows build | `.github/workflows/build.yml`: Ninja, the Visual C++ tools (`ilammy/msvc-dev-cmd@v1.13.0`) and sccache (`hendrikmuhs/ccache-action`, `variant: sccache`). |
| Mockup | `design/mockup/kit.css`, `kit.js`, the pages, and a new `6-styles` page. `design/README.md` rewritten for the new look. |
| Docs | `agent-os/product/tech-stack.md` (the Filter, styles, meters, the display feed, the build), `agent-os/product/roadmap.md`, the PRD's locked details. |

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 3 of 3 passed: the parameter list, the engine (91 of 91 checks), the screen (187 of 187). |
| Engine: the Filter | At 48 and 44.1 kHz, for the Amp and the Room: up cuts the lows by 26.6 to 27.8 dB and leaves the highs (0.00 dB); down cuts the highs by 23.6 to 24.8 dB and leaves the lows. Within the middle the output is the same sample for sample. A swept knob through the middle and back never steps more than the sine's own step. |
| Engine: odd rates and no allocation | Finite output at 1234.57 Hz to 384 kHz with both filters on. No memory taken while sound plays, with both filters moving every block. |
| Engine: the feeds | Each layer reports its level; it starts again from 0 once taken; the display's output line is the sound going out; the three layer lines add up to it (worst 0.0000000); a switched-off amp shows no level. |
| Screen | 187 checks: see `tests/UiTests.cpp`. |
| pluginval 1.0.4, strictness 10, in process, with its window tests, on the final build | VST3: SUCCESS. AU: SUCCESS. |
| `auval -v aumf Spmx Nmld` | AU VALIDATION SUCCEEDED. |
| Pictures | `screenshots/`: the plugin in both styles and both themes, 75%, 100% and 200%, every sheet, the states, Help, the blend, silence. `screenshots/compare.html` puts the mockup and the plugin side by side. |
| Mockup against plugin, 100%, measured on the parts that do not move (the display, the meters, the bars' tracks, the logo, the preset name and the Level match number left out) | Screen light: mean difference 3.0 of 255, 4.8% of pixels off by more than 24. Screen dark: 2.1 and 1.8%. Soft light: 2.1 and 1.6%. Soft dark: 1.9 and 1.6%. The differences are letter edges, the 1 point edge lines, and Unbounded's weight (see below). |
| The cost of drawing (`SplitMixUiTests --cost`, Mac mini) | A full redraw at 100%: 5.4 ms in Screen, 4.9 ms in Soft. At the top size (3840 by 2944 pixels) Screen keeps 3.9 MB of shadow pictures and Soft 40.5 MB. |
| GitHub Actions | See the end of this log. |

## Decisions the PRD did not settle

- **The Filter's middle** is a dead zone of 4 on the −100 to +100 knob, as in the mockup. Inside it nothing changes at all.
- **The Filter's sound:** 12 dB per octave, Q 0.707, no resonance. The corner glides over 50 ms on a log scale. The cut is mixed in and out over 30 ms, so the middle is truly flat and a move through it never clicks. The corner rests at 20 Hz or 20 kHz (or at 40% of the sample rate, if that is lower) while mixed out.
- **Where the Amp's high cut sits:** after Cab, the last thing in the amp layer, so it also tames a bright cabinet.
- **The parameter rename keeps its place:** `amp_filter` sits where `amp_low_cut` was, with version hint 1. `room_filter` follows the rule for new parameters: at the end, version hint 2.
- **An old project's "Amp low cut" is dropped.** JUCE ignores the unknown id; the Amp filter starts in the middle (flat). `stateVersion` is now 2, so a later version can tell.
- **Both meters go green, yellow and red.** The ideas page had the Out meter in the text color; the PRD's "Done when" asks for both.
- **The bars' bright part** is the layer's peak before its bar, on a scale of −60 to 0 dB, falling 27 dB a second like a meter. It shows nothing while the layer is muted, soloed out, switched off or bypassed.
- **The display:** Scope shows 25 ms of sound starting where the output rises through zero, so a steady note stands still. Loud and soft are squeezed together (the mockup's curve), so a quiet sound still shows. Blend keeps 240 columns of each layer's RMS (8 seconds at 30 updates a second). Which view shows is not saved.
- **The logo's waves** go from 30% to 100% of the way from the background to their color, from each layer's heard peak, rising at once and easing down.
- **Faders:** a touch moves the fader from where it is and never jumps (a jump on Output could reach +12 dB at once). No double tap reset: the reset is in the sheet, as on the mix bars.
- **Value windows** have the same box in both styles, so one layout serves both. In Soft they are plain small text.
- **Screen's panel names** use Unbounded Light, the only Unbounded weight bundled. The mockup draws Unbounded at 400, a little bolder.

## Where the work left the PRD, and why

- **The display across the top was "not included" in the PRD.** Michael chose to add it in the plan (2026-12-02). The PRD's phase 3b section was changed first.
- **Input and Output are faders, not tiles.** Michael asked during the mockup step. The mockup was changed first.
- **Michael picked Flat, then Screen.** Flat was removed from the kit; its pictures stay in `screenshots/candidate-flat-*.png`.
- **The light Screen look's screens and value windows are charcoal,** not near-black (Michael, twice the same day).
- **Small mockup fixes Michael found:** M and S buttons, the flat Clean icon at 0%, the A and B chip, and the gap at the bottom of the window. The last two were faults since phase 3, in the mockup and in the plugin.
- **A third look** (Screen with a light Mix panel) was Michael's idea. It is on the roadmap's "Later" list, not in this phase, which ships two looks.

## What the next phase needs to know

- **A new look** is a palette in `Theme.cpp` and a branch in the `box::` functions of `Shadows.cpp`. Parts never ask which style is on; they use `pal()`.
- **Parts on the Mix panel** set `onMixScreen = true` and get the screen's colors from `Widget::pal()`.
- **A new control** still needs a line in `control()` in `src/ui/Ui.cpp` and a help text in `kit.js`'s `H` (then copy it into `Help.cpp`).
- **Phase 4** adds the "In plugin" note for Size (`Tile::setQuiet` and the value text) and the panel states. The Room panel now has four tiles: Filter, Size, Distance and Tone.
- **Level match and the Filter:** Level match follows the Filter slowly (a few seconds), as it does Tone and Cab. A quick sweep of the Filter is heard as a sweep; a Filter left on a heavy cut is made up for after a few seconds. Michael may want it otherwise; it is asked at the gate.
- **The test rig** fakes the new feeds (`TestHost::layerPeaks`, a scope ring with three 220 Hz waves). `tapButton` scrolls a sheet before it taps (`showInSheet`), because the Style row pushed the extra outputs down.

## Not checked by the builder

- **The Filter by ear, in Bitwig.** Michael's to do. Bitwig needs a restart to load the new build (it is installed in `~/Library/Audio/Plug-Ins` for the VST3, AU and CLAP).
- **The display, the meters and the bars with real sound in a DAW.** The engine side is tested with noise; the screen side with a fake feed.
- **The screen in a DAW window,** and the space bar there. Not seen in phase 3 either.
- **Real touch,** on the Lenovo.
- **The Windows build time** until the GitHub run below finishes. The first run fills the cache, so the second run is the one that shows the usual time.

## Fixed after the review

Review round 1 (`review.md`) found 3 must-fix faults and 8 nice-to-haves.

| Finding | What changed |
|---|---|
| Must-fix: the blend got black stripes | One column per 1/30 second of sound that arrived, counted from the feed's sample count, not one per screen update. A tap that runs an extra update adds nothing. If more arrived than the feed holds (a big DAW block, a slow update), the missing part is counted at the average power of the part that is there, so the blend keeps time. The logo's waves keep their peaks for about 0.2 s through updates with no sound. |
| Must-fix: the bar glow made a new blurred picture for every height | The glow is a plain fade, 14 points above the bright part. No picture is stored. |
| Must-fix: the Windows cache never ran | `CMakeLists.txt` used any `ccache` it found, and that beat the workflow's sccache. Now ccache is used only when no other launcher was asked for. |
| Nice-to-have: the display redrew 30 times a second while silent | It redraws while there is sound, once more when it stops, and while old sound scrolls out of the blend. |
| Nice-to-have: an older project kept the open plugin's Filters | A project without a parameter loads it at its default, and parameters that are gone (`amp_low_cut`) are dropped from it (`SplitMixProcessor::setStateInformation`). A new screen test loads a made-up older project. |
| Nice-to-have: a wobbling finger nudged a fader | A fader moves only after 3 points of movement, and then from there, so it does not jump. |
| Nice-to-have: a bare "150" typed into a DAW gave the biggest low cut | A bare number bigger than the knob's range is a frequency: up to 750 is a low cut, above it a high cut. |
| Nice-to-have: the scope showed less than 25 ms above 48 kHz | The display reads 4096 samples, so it shows 25 ms up to 160 kHz. |
| Nice-to-have: the log did not say Room pan moved in Logic's AU order | It did move, from place 48 to 47, because the new id `amp_filter` sorts differently. No version has shipped, so no saved Logic project is hurt. It is part of the one-time exception. |
| Nice-to-have: phase 3's open finding 15 is not mentioned | Still open: a tap that stops a list still gliding after a flick also presses the control under the finger. Not touched in this phase. |
| Nice-to-have: Windows spends about 3 minutes on setup, and link-time optimisation is not cached | Left as is. LTO stays on, so the checks build what a release builds. Phase 6 can look at it with the release workflow. |

Also added after the review, at Michael's ask: **a tap on Level match hands its gain over.** Switched off, Output takes over the gain Level match was adding; switched on, Output gives it back. A message says so with the number, and the help texts for Level match and Output explain it. Output's range (−24 to +12 dB) can leave a small jump; the message then says how much. A DAW that automates the switch just switches. `Screen.cpp`, the matchButton's `onClick`. Screen tests check both ways, the limit, and automation.

After these: `ctest` 3 of 3, the screen 199 of 199 checks, no warnings.

## GitHub Actions

- Run 46952284350 (`ec44a31`): **Mac, Windows and Linux all passed** their tests and pluginval (the reviewer checked it). Windows took 34.5 minutes, but its cache never ran (fixed above).
- The run after the review fixes filled the Windows cache (run 46961199808, 32.5 minutes).
- Run 46967554579, started by hand on the warm cache: **Windows took 22 minutes** (20:49 to 21:11 UTC), Mac 4 and Linux 10.5. The goal was 25 minutes or less. Written after Michael's go, at the start of phase 4.
