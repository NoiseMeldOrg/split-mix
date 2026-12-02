# Phase 3 log: The screen

**Built:** 2026-12-02. Main commit `709f34f`. The fixes after review round 1 are in `d1e74da`. The fixes after round 2 and the mouse tests are in the commit after that.

## What's new in the plugin

- Split Mix has its real screen: In, the Amp panel above the Room panel, Mix and Out, as in the mockup, in light and dark.
- The three mix bars follow a touch on the track. One finger sideways across the bars sets all three. A touch on a bar's icon, name, number or the gaps changes no level.
- Mute and Solo sit under each bar. A silent bar shows why: muted, silenced by another layer's Solo, or switched off.
- The name under a bar opens the sheet for that layer: exact steps for level, pan and width, and a reset.
- Every tile works: Input, Output, Low cut, Drive, Tone, Cab, Size, Distance and Tone. Drag up or down, scroll, double tap to reset. Press and hold, or right click, opens its sheet with minus, plus and reset. Cab moves one step per tap.
- Each icon redraws as its value changes, and a small bubble shows the value while a control moves.
- The Amp and Room panels show the sound's name. The arrows step through the built-in sounds, and a tap on the name opens the list. Each panel has its on and off switch and its Flip button.
- The button between the panels says what the room hears. A tap adds the clean sound.
- The In and Out meters work: one bar for a mono sound, two for stereo, with a clip light. A tap on a meter clears its light.
- Level match has its switch, and a small number shows the gain it adds.
- Help works: tap ?, then tap or point at anything to read what it does. Nothing changes while Help is on.
- Settings work: window size (75% to 200%, only the sizes that fit), theme (light, dark, follow the computer), what the room hears, and a switch for each extra output.
- A tap on the Noise Meld logo switches light and dark.
- The window size and the theme are remembered on this computer.
- In the standalone app, Settings starts with the sound and MIDI devices.
- Undo, Redo, A and B, the preset bar and the name are drawn. They do nothing yet.

## What was built

| Part | Files |
|---|---|
| The screen | `src/ui/Screen.*`: the layout on the 960 by 628 grid, the header, the panels, the 30 Hz clock (`tick`), Help mode, the value bubbles and the message strip |
| Mix bars | `src/ui/MixBars.*`: the three bars, the touch rules, the name, Mute and Solo under each |
| Parts | `src/ui/Widgets.*`: `Widget` (the base), `Button`, `Tile`, `Meter`, `Segmented` |
| Sheets | `src/ui/Sheets.*`: one layer, one tile, the cabinets, choose a sound, the settings |
| Soft shadows | `src/ui/Shadows.*`: blurs each shadow once into an image and reuses it |
| Icons | `src/ui/Icons.*`: `IC` from `design/mockup/kit.js` in C++ |
| Colors and fonts | `src/ui/Theme.*`; `resources/fonts/Outfit-Light.ttf` is new (weight 300, for the big number in a tile's sheet) |
| Shared helpers | `src/ui/Ui.*`: `Param` (one DAW parameter), `Control` (name, step and value text), `Host` (what the screen needs from outside) |
| Help texts | `src/ui/Help.*`: `H` from `kit.js` |
| Settings on this computer | `src/ui/LocalSettings.*` |
| Standalone devices | `src/ui/Devices.*`: the rows of the settings sheet, and the fix for a buffer of 0 samples |
| The window | `src/PluginEditor.*`: holds the screen, scales it, and is the screen's `Host` |
| Meters | `src/engine/Engine.*`: `takePeaks`, four atomics written once per block |
| Extra output switches | `src/PluginProcessor.*`: `isExtraOutputOn`, `setExtraOutputOn`, saved with the project |
| Tests | `tests/UiTests.cpp`: 124 checks, run by `ctest`. Also saves pictures (`--shots`) and times the drawing (`--cost`) |
| Docs | `agent-os/product/tech-stack.md` (the Screen part is confirmed), `README.md`, `THIRD_PARTY.md` |
| Mockup | `design/mockup/kit.js`: one sentence added to the extra outputs note. The pages were rebuilt. |

No DAW parameter was added or changed. `tests/*.golden.txt` are untouched.

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 3 of 3 passed: the parameter list, the engine, and the screen (124 of 124 checks). |
| Screen test: mix bars | Taps on the icon, the gaps and around the buttons leave the levels at 70, 60 and 35. A tap on a name opens its sheet and changes no level. Three drags down the Amp bar with 30, 34 and 38 points of sideways drift move only Amp. A finger that ends over the Room bar still moves only Amp. A sweep at half height sets all three to 50, and a sweep along the top sets all three to 99. A sweep that jumps over the middle bar still sets it. Two quick taps reset nothing. A long touch opens no sheet. |
| Screen test: tiles | Drag, double tap, scroll, press and hold (550 ms), right click, Cab's steps (never the cab file), and a tile of a panel that is off. |
| Screen test: every control | Both switches, both Flips, the arrows, both lists, Mono and Stereo, the button between the panels, Level match, Bypass, the logo, the meters' clip lights, every sheet's minus, plus and reset, and every setting. |
| Screen test: Help | A tap on each of 35 places shows its own text. Drags, sweeps and scrolls change nothing. |
| Screen test: rules | Every control on the main screen and in each sheet is at least 44 points tall, counting its touch area. No control takes keyboard focus from a click. |
| Screen test: extra outputs | Through `processBlock` with all buses on: silent with the switches off; the Clean switch plays on outputs 3 and 4 only; a switch fades in; a saved project brings the switches back. |
| Screen test: touch (added after the review) | Two fingers on two bars each keep their own bar. A finger that lands on a control and scrolls a sheet changes nothing, and a plain tap after it still works. Every gesture reaches the DAW begun once and ended once. |
| Pictures | `screenshots/`: the main screen at 75%, 100% and 200% in both themes, each sheet, Help, bypass, the bar states and a mono meter. `screenshots/compare.html` puts the mockup and the plugin side by side. |
| Mockup against plugin, 100%, light | Mean difference 1.8 of 255 per color; 1.5% of pixels differ by more than 24. The differences are the preset name, text edges and the rounded window corners of the web page. |
| pluginval 1.0.4, strictness 10, with the GUI tests, on the final build | VST3: SUCCESS. AU: SUCCESS. |
| `auval -v aumf Spmx Nmld`, on the final build | AU VALIDATION SUCCEEDED |
| GitHub Actions | See the end of this log. |

## The cost of the shadows

Measured on the Mac mini with `SplitMixUiTests --cost`, after the review fixes. The test draws the screen into an image with no window. On the Mac that uses Core Graphics, as a real window does. Windows and Linux are not measured.

| Pixels | Example | First full draw | Later full draws | With no saved images | One meter | One bar |
|---|---|---|---|---|---|---|
| 960 by 628 | 100% on a plain screen | 18 ms | 3 ms | 22 ms | 0.3 ms | 0.5 ms |
| 1920 by 1256 | 100% on a Retina screen, or 200% on a plain one | 57 ms | 8 ms | 88 ms | 0.4 ms | 1.3 ms |
| 3840 by 2512 | 200% on a Retina screen | 196 ms | 27 ms | 355 ms | 1.2 ms | 4.4 ms |

The saved images make a full redraw 7 to 13 times cheaper. A full redraw is rare: it happens on a tap that changes a state. A meter redraws its own area 30 times a second while sound plays, and a bar redraws while a finger moves it.

The 20 saved images of the main screen take 2 MB at 960 by 628, 8 MB at 1920 by 1256 and 34 MB at 3840 by 2512, while the window is open. Pressed shapes and the sheets add more: the reviewer counted 42 images and 55 MB at the top size after opening every sheet.

## Decisions the PRD did not settle

- **The screen polls the parameters** 30 times a second and redraws what changed. The plan named JUCE's `ParameterAttachment`. Polling follows automation and a loaded project with no listener, and a drag still reaches the DAW as one gesture (`Param::drag` and `Param::end`).
- **Every part is a direct child of `Screen`,** and its bounds are bigger than its visible shape. A soft shadow falls outside its tile, and a parent would cut it off. `Widget::place` takes the visible shape; `Widget::box` gives it back.
- **Extra output switches:** saved as `extraOutClean`, `extraOutAmp` and `extraOutRoom` on the state's root. They start off. A project made in phase 2 with an extra output on in the DAW is silent there until its switch is on.
- **Keyboard focus:** the screen takes the keyboard when the window gets it, and uses no key. The Tab key steps from there into the controls, in the order of the sound, and stays inside an open sheet. A click never gives a control focus. In Help mode a key on a focused control shows its text. On the Mac, the VST3 and CLAP windows refuse the keyboard altogether (JUCE does this while `EDITOR_WANTS_KEYBOARD_FOCUS` is `FALSE`), so Tab and the arrow keys do nothing there.
- **Meters:** the loudest sample per channel. The bar falls about 27 dB a second, and the number holds each peak for about 0.7 s. The scale runs from -60 to +6 dB. The clip light turns on when a sample goes over full scale.
- **The number beside Level match** is hidden while Level match is off or the plugin is bypassed.
- **A sound chosen from the list turns its panel on.**
- **Scroll wheel:** one notch moves a bar or a tile about 3%. Arrow keys move 2%, Page Up and Page Down 10%.
- **Window size:** a size fits when 960 by 628 times the size, plus 60 points for the title bar, fits on the display the window is on. A saved size that does not fit falls back to the biggest that does. The saved value is kept.
- **Settings file:** `Noise Meld/Split Mix.settings` in the user's settings folder, shared by every Split Mix window in one program.
- **Later-phase items inside the sheets** are drawn dim and do nothing: the Your plugins and From a file tabs, Remove the amp, and MIDI Learn. Settings leaves out MIDI control, the knobs and About until their phase.
- **The preset bar shows "Default".**
- **Standalone device rows** follow what JUCE offers: channel pairs or single inputs, the output and the input device (two lists on the Mac), the driver on Windows and Linux, sample rate, buffer, and each MIDI controller on or off.
- **A dashed outline** for a bar that is switched off: 4 points on, 4 off.
- **Touch on Windows** is asked for in `PluginEditor` (see "Fixed after the review").
- **An extra output switch fades** over 30 ms.

## Where the work left the PRD or the mockup

- **The PRD's phase 3 list says "a double tap on the name under a bar resets it".** A later decision (2026-12-01) made the name a button that opens the layer's sheet, and the mockup shows that. The sheet has the reset. The build follows the mockup.
- **The extra outputs note** in Settings has one new sentence: "Your DAW must show the extra outputs too." The mockup was changed first and rebuilt.
- **The mockup's second meter bar** is drawn a little lower than the first. In the plugin each bar shows its own channel.
- **The mockup's window has rounded corners.** A plugin window is a rectangle.

## Mouse tests in a real window

Done on the Mac mini on 2026-12-02, after the review, with the mouse and the keyboard driven by the agent while Michael waited. The app was the final build of that moment. Pictures: `screenshots/real-window-*.png`.

| Test, in the standalone app | Result |
|---|---|
| The window | It shows the whole screen, sharp, at 100% (`real-window-standalone-100.png`). |
| A click on Mute, a drag on the Amp bar with sideways drift | Mute lit and Clean turned gray. Amp went to 79%, and Room stayed at 35%. |
| One sweep across the three bars | Clean, Amp and Room all went to 50%. |
| Settings, with real devices | Input 1, Outputs 1 and 2, "Microsoft Teams Audio, Mac mini Speakers", 48 kHz, 128 samples. The buffer was not 0 (`real-window-settings-devices.png`). |
| The buffer list | It opens inside the window, with rows 44 points tall and a check mark on the current size. A pick of 256 samples showed "256 samples, 5.3 ms" (`real-window-device-list.png`). |
| Window size | The screen offered 75%, 100% and 125% on the 1920 by 1080 display. 125% made the window 1200 by 785 and the text stayed sharp (`real-window-125.png`). 100% brought it back. |
| The logo, and Help | A click on the logo switched to dark. With Help on, the pointer over Drive showed its text and an outline (`real-window-dark-help.png`). |
| The Tab key | From the screen, Tab stepped to the logo button and showed its focus ring. Nine more Tabs reached the Input tile, and the up arrow moved Input to +2.0 dB (`real-window-keyboard-focus.png`). |
| A sheet with the keyboard | Space on the gear opened Settings with focus on Done. Sixteen Tabs stayed inside the sheet and came round to Done again. Escape closed it. |
| A screen reader's view | macOS reported the focused parts by name: "Switch between light and dark" (a button), "Input", "Settings", "Sound comes in from". |

What the mouse tests found:

- **macOS asked for the microphone three times** in one run of the app: at the start, and again each time the buffer size changed. Each time the app waited for the answer. This is a development build with no signing identity. Check it again in phase 6 with the signed app.
- **At 125% the window grew off the right edge of the display,** because it keeps its top left corner. The size fits the display, but the window is not moved.
- **Bitwig still showed the old window** (the plain phase 1 page) for a new Split Mix on a test track. Bitwig keeps a plugin's code in memory until its plugin host restarts, and the files on disk were replaced while it ran. Bitwig was not restarted, because Michael's project had unsaved changes. So the screen was not seen in Bitwig.

## Not checked by the builder

- **The screen in a DAW window.** Not in Bitwig (see above) and not in Reaper. It needs one restart of Bitwig. pluginval opened and closed the window in its own tests.
- **The space bar in a DAW** after a click in the plugin window. The design keeps it for the DAW (see Keyboard focus), but nobody has pressed it yet.
- **A change of window size in a DAW.** The DAW must resize its own window around the plugin. Seen only in the standalone app.
- **Real touch.** Michael tests on the Lenovo with a touch monitor, with the Windows build from GitHub. The touch fixes after the review were made from JUCE's code and from made-up touches. Nobody has put a finger on a screen yet.
- **The fix for a buffer of 0 samples.** The app started with 128 samples, so the fix had nothing to do.
- **Sound by ear** through the new controls.

## What the next phase needs to know

- A new control needs a line in `control()` in `src/ui/Ui.cpp` (name, step, value text) and a help text in `src/ui/Help.cpp`. Then `Tile` works with it.
- Phase 4 turns on the dim parts of the Choose sheet (`choosePage` in `Sheets.cpp`), adds the cab file to `cabinetPage`, and adds the panel states "your plugin", "from a file", "empty", "missing" and "could not load" to `Screen::unitName` and `Screen::unitNote`. `Tile` has `setQuiet`; the "In plugin" note for Size needs a small addition there.
- Phase 5 adds MIDI Learn (`addSteps` and `tilePage` draw the dim links), presets (`presetBar`), Undo, Redo, A and B (`undoButton`, `redoButton`, `compare`) and About (`nameButton`). All are marked `inert` in `Screen::build`.
- Level match after a Cab or Tone change still takes a few seconds to settle (phase 2, known limit). It is easier to hear now, because Cab steps with a tap.
- The shadow images could take less memory as nine slices (corners, edges and a middle). Not needed today.
- `SplitMixUiTests --shots <folder>` is the fast way to see a change to the screen. No DAW is needed.

## Fixed after the review

The reviewer's first round found 2 must-fix faults and 11 nice-to-haves (`review.md`). Fixed in the commit after `709f34f`:

| Finding | What changed |
|---|---|
| 1. A long touch on a bar opened the layer's sheet on a Windows touch screen | The window now asks Windows for real touch input: `usesWindowsMultiTouch()` returns true for VST3 and LV2, and `parentHierarchyChanged` asks the standalone window and the CLAP window. JUCE 9 leaves touch off by default, and Windows then turns a long touch into a right click. |
| 2. A finger that scrolled a sheet set off the control it landed on | `Widget::touchStarted` remembers where the list was, and `Widget::listScrolled` tells a scroll from a tap. `Button` and `Segmented` use both. New tests scroll the settings and the amp list with a finger. |
| 3. Two fingers on two bars fought | Each finger has its own state in `MixBars` (up to four). A bar's DAW gesture ends when the last finger that set it lifts. |
| 5. Tab walked through the main screen under an open sheet | The sheet layer takes the keyboard when a sheet opens, and gives it back to the screen when it closes. |
| 6. The standalone app's device lists had rows 23 points tall | The lists now have rows 44 points tall. |
| 7. The saved shadow images were copied on every draw | They are kept in the system's own image type. A shadow is skipped unless it really reaches into the area being redrawn. On the Mac one meter redraw at the top size fell from about 3 ms to 1.2 ms. |
| 8. A long message was wider than in the mockup | The strip is never wider than 480 points, and wraps. |
| 9. Tiles, bars and rows of choices had no name for a screen reader | They have one now. |
| 10. An extra output switch could click | It fades over 30 ms. |
| 11. The log was unfinished | This log: the checker results are from the final build, and the cost table says what draws. |
| 12. Both arrow pairs counted the amp list | Each pair counts its own list. |

After review round 2 (verdict: pass with nice-to-haves), two more small findings were fixed in the commit after `d1e74da`. The reviewer has not checked these two:

| Finding | What changed |
|---|---|
| 5, again. The first fix did not keep Tab inside a sheet opened with the mouse | The sheet layer and the screen now catch the Tab key themselves and send focus to Done (`SheetLayer::keyPressed`, `Screen::keyPressed`). In the real window, Tab stayed inside the sheet when it was opened with the keyboard. The mouse case is covered by a test only. |
| 14. A second touch-down for a finger that was already down left a DAW gesture open | `MixBars::down` finishes the old touch first. A new test checks it. |

Finding 15 stays open: a tap that stops a list still gliding after a flick also sets off the control under the finger.

Left open, for Michael at the gate:

- **4. Keys in a DAW on the Mac.** In VST3 and CLAP the plugin never gets a key. The space bar is safe. Tab, the arrow keys, M and S do nothing there.
- **13. The Windows build on GitHub takes 51 minutes,** up from 29. The screen test compiles JUCE and the amp engine once more, and the Windows job keeps no compiled files between runs.

## GitHub Actions

- Run 46902556344 (`709f34f`): **Mac, Windows and Linux all passed.** Each job built the plugin, ran the three tests and passed pluginval at strictness 5 on the VST3. The Mac job also passed `auval` and pluginval on the AU; the Linux job passed clap-validator. Time per job: Mac 5 min, Linux 13 min, Windows 51 min.
- Run 46915209493 (`d1e74da`, the fixes after the review): **Mac, Windows and Linux all passed,** with the same steps. The run took 51 minutes in all, and the Windows job is the long one.
- Run 46935110269 (`4bcd99e`, the fixes after round 2): started at 12:56 on 2026-12-02. Its result was not known when this log was written. Check it with `gh run list --limit 1`.
