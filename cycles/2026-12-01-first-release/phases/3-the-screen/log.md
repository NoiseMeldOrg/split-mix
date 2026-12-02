# Phase 3 log: The screen

**Built:** 2026-12-02.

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
| Tests | `tests/UiTests.cpp`: 111 checks, run by `ctest`. Also saves pictures (`--shots`) and times the drawing (`--cost`) |
| Docs | `agent-os/product/tech-stack.md` (the Screen part is confirmed), `README.md`, `THIRD_PARTY.md` |
| Mockup | `design/mockup/kit.js`: one sentence added to the extra outputs note. The pages were rebuilt. |

No DAW parameter was added or changed. `tests/*.golden.txt` are untouched.

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 3 of 3 passed: the parameter list, the engine, and the screen (111 of 111 checks). |
| Screen test: mix bars | Taps on the icon, the gaps and around the buttons leave the levels at 70, 60 and 35. A tap on a name opens its sheet and changes no level. Three drags down the Amp bar with 30, 34 and 38 points of sideways drift move only Amp. A finger that ends over the Room bar still moves only Amp. A sweep at half height sets all three to 50, and a sweep along the top sets all three to 99. A sweep that jumps over the middle bar still sets it. Two quick taps reset nothing. A long touch opens no sheet. |
| Screen test: tiles | Drag, double tap, scroll, press and hold (550 ms), right click, Cab's steps (never the cab file), and a tile of a panel that is off. |
| Screen test: every control | Both switches, both Flips, the arrows, both lists, Mono and Stereo, the button between the panels, Level match, Bypass, the logo, the meters' clip lights, every sheet's minus, plus and reset, and every setting. |
| Screen test: Help | A tap on each of 35 places shows its own text. Drags, sweeps and scrolls change nothing. |
| Screen test: rules | Every control on the main screen and in each sheet is at least 44 points tall, counting its touch area. No control takes keyboard focus from a click. |
| Screen test: extra outputs | Through `processBlock` with all buses on: silent with the switches off; the Clean switch plays on outputs 3 and 4 only; a saved project brings the switches back. |
| Pictures | `screenshots/`: the main screen at 75%, 100% and 200% in both themes, each sheet, Help, bypass, the bar states and a mono meter. `screenshots/compare.html` puts the mockup and the plugin side by side. |
| Mockup against plugin, 100%, light | Mean difference 1.8 of 255 per color; 1.5% of pixels differ by more than 24. The differences are the preset name, text edges and the rounded window corners of the web page. |
| pluginval 1.0.4, strictness 10, with the GUI tests | VST3: SUCCESS. AU: SUCCESS. |
| `auval -v aumf Spmx Nmld` | AU VALIDATION SUCCEEDED |
| GitHub Actions | See the end of this log. |

## The cost of the shadows

One full redraw of the whole screen, with JUCE's software drawing, on the Mac mini (`SplitMixUiTests --cost`):

| Pixels | Example | First draw | Later draws | With no saved images |
|---|---|---|---|---|
| 960 by 628 | 100% on a plain screen | 18 ms | 4 ms | 21 ms |
| 1920 by 1256 | 100% on a Retina screen, or 200% on a plain one | 52 ms | 9 ms | 82 ms |
| 3840 by 2512 | 200% on a Retina screen | 202 ms | 33 ms | 333 ms |

The saved images make a redraw 5 to 10 times cheaper. A full redraw is rare: it happens on a tap that changes a state. A moving bar or a meter redraws only its own area. While the window is open, the 20 saved images take 2 MB at 960 by 628, 8 MB at 1920 by 1256 and 34 MB at 3840 by 2512.

## Decisions the PRD did not settle

- **The screen polls the parameters** 30 times a second and redraws what changed. The plan named JUCE's `ParameterAttachment`. Polling follows automation and a loaded project with no listener, and a drag still reaches the DAW as one gesture (`Param::drag` and `Param::end`).
- **Every part is a direct child of `Screen`,** and its bounds are bigger than its visible shape. A soft shadow falls outside its tile, and a parent would cut it off. `Widget::place` takes the visible shape; `Widget::box` gives it back.
- **Extra output switches:** saved as `extraOutClean`, `extraOutAmp` and `extraOutRoom` on the state's root. They start off. A project made in phase 2 with an extra output on in the DAW is silent there until its switch is on.
- **Keyboard focus:** the screen takes the keyboard when the window gets it, and uses no key. The Tab key steps from there into the controls, in the order of the sound. A click never gives a control focus. In Help mode a key on a focused control shows its text.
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

## Where the work left the PRD or the mockup

- **The PRD's phase 3 list says "a double tap on the name under a bar resets it".** A later decision (2026-12-01) made the name a button that opens the layer's sheet, and the mockup shows that. The sheet has the reset. The build follows the mockup.
- **The extra outputs note** in Settings has one new sentence: "Your DAW must show the extra outputs too." The mockup was changed first and rebuilt.
- **The mockup's second meter bar** is drawn a little lower than the first. In the plugin each bar shows its own channel.
- **The mockup's window has rounded corners.** A plugin window is a rectangle.

## Not checked by the builder

- **The real window on a screen.** Michael was working on the Mac mini on 2026-12-02, so no mouse work was done: not in Bitwig, not in Reaper, not in the standalone app. pluginval opened and closed the window in its own tests, and the pictures come from the same drawing code.
- **The space bar in a DAW** after a click in the plugin window. The design keeps it for the DAW (see Keyboard focus), but nobody has pressed it yet.
- **Tab into the controls** in a DAW and in the standalone app.
- **The standalone app's device rows with real devices,** and the fix for the buffer of 0 samples. A new build makes macOS ask for the microphone again, and only Michael can answer that.
- **Real touch.** Michael tests on the Lenovo with a touch monitor, with the Windows build from GitHub.
- **A screen reader.** Buttons have a name and a press action. Tiles, bars and meters have a name only.
- **Sound by ear** through the new controls.

## What the next phase needs to know

- A new control needs a line in `control()` in `src/ui/Ui.cpp` (name, step, value text) and a help text in `src/ui/Help.cpp`. Then `Tile` works with it.
- Phase 4 turns on the dim parts of the Choose sheet (`choosePage` in `Sheets.cpp`), adds the cab file to `cabinetPage`, and adds the panel states "your plugin", "from a file", "empty", "missing" and "could not load" to `Screen::unitName` and `Screen::unitNote`. `Tile` has `setQuiet`; the "In plugin" note for Size needs a small addition there.
- Phase 5 adds MIDI Learn (`addSteps` and `tilePage` draw the dim links), presets (`presetBar`), Undo, Redo, A and B (`undoButton`, `redoButton`, `compare`) and About (`nameButton`). All are marked `inert` in `Screen::build`.
- Level match after a Cab or Tone change still takes a few seconds to settle (phase 2, known limit). It is easier to hear now, because Cab steps with a tap.
- The shadow images could take less memory as nine slices (corners, edges and a middle). Not needed today.
- `SplitMixUiTests --shots <folder>` is the fast way to see a change to the screen. No DAW is needed.

## GitHub Actions

(Added after the push.)
