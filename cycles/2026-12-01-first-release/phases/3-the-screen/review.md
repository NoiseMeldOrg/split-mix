# Review: Phase 3, The screen

**Reviewed:** 2026-12-02
**Verdict:** pass with nice-to-haves
**Rounds:** 2

Round 1 found a well built screen with two touch faults. Round 2 checked the fixes in commit `d1e74da`. Both must-fix faults are fixed in the code, and my own tests no longer break them. Nobody has put a finger on a real touch screen yet, so the Lenovo is still the last word. Five nice-to-haves stay open: two are Michael's to decide (4 and 13), one fix did not work (5), and two are small and new (14 and 15).

## What was checked

### Round 1 (commit `709f34f`)

- Brief items, against the PRD's phase 3 list:
  - The main screen, left to right: met. It matches the mockup in both themes at 100%.
  - Mix bars follow a touch on the track, a sweep and a scroll: met in the test rig. A stray touch does nothing: met. I tapped every third point of the whole Mix panel, 20,460 taps. No tap outside a track zone, a name, Mute, Solo or Level match changed anything.
  - Mix bars follow the arrow keys: built, and it works when a bar has the keyboard. In VST3 and CLAP on the Mac a bar can never get the keyboard (finding 4).
  - The name under a bar opens the layer's sheet (the 2026-12-01 decision that replaced the double tap): met.
  - Mute and Solo under each bar: met.
  - Input and Output tiles, meters and clip lights: met.
  - The button between the panels that says what the room hears: met.
  - Icons that redraw, and a value bubble: met. The icon drawing is the same math as `IC` in `kit.js`.
  - The three looks of a silent bar (muted, silenced by Solo, switched off): met, seen in the pictures.
  - The layer sheet and the tile sheet, with minus, plus and reset: met. MIDI Learn is drawn dim.
  - The header: Help, Settings and Bypass work. Undo, Redo, A, B, the preset bar and the name are drawn and do nothing: met.
  - Help mode: met. All 36 help texts are the same, letter for letter, as `H` in `kit.js`. Taps, right clicks, drags, scrolls, long presses and keys change nothing while Help is on.
  - Meters with one bar for mono and two for stereo: met.
  - Flip, the Low cut tile, the list of cabinets: met.
  - The Amp and Room panels (name, arrows, list, switch, tiles): met.
  - Light and dark, and the logo tap: met.
  - A window from 75% to 200% that remembers its size: met in the code and in the rig. Nobody has seen it in a real window yet.
  - The settings sheet (extra outputs, what the room hears, window size, theme): met.
  - The standalone app's device rows: built. I saw them drawn with no device. Nobody has run them with real devices.
- What the brief forbids:
  - No phase 4 or 5 feature works. The Your plugins and From a file tabs, Remove, Learn, presets, undo, A and B, and About are all inert.
  - No DAW parameter was added or changed. `tests/*.golden.txt`, `src/Parameters.*` and `src/StateReader.cpp` are untouched.
  - The audio callback gained four peak values and three switches, all atomics. No memory allocation, lock, file access or logging. Checked with the `juce-review` list.
  - No network code. `JUCE_USE_CURL=0` and `JUCE_WEB_BROWSER=0` stay.
  - The new font file (Outfit Light) is in `THIRD_PARTY.md`, and it carries its copyright and license records.
  - The mockup was changed first for the one new sentence. The five built pages differ from the old ones by exactly that sentence.
- "Done when":
  - A tap on a bar's name, number or icon changes no level: met.
  - A finger that drifts sideways does not change the next bar: met for a mouse and for one finger.
  - Matches `1-plugin.html` in both themes at 100%: met. Mean difference 1.9 of 255 per color, 1.5% of pixels differ by more than 24. Those are the builder's numbers and I measured the same. The differences are the preset name, text edges, the second meter bar and the page's rounded corners.
  - Every control changes the sound: every tile, bar, switch and button sets its own parameter and nothing else. Hearing it is Michael's check.
  - A one finger sweep sets all three bars: met.
  - Sharp at 75%, 100% and 200%: met in the pictures.
- Tests: `ctest --test-dir build --output-on-failure` - 3 of 3 passed (engine, ui, parameter_list). `SplitMixUiTests` prints 111 of 111.
- Are the UI test's checks real? Yes. Its touches go through JUCE's hit testing, so a tap on a gap really lands on nothing. It does not cover a second finger, a finger that scrolls, real touch input, or keyboard focus in a real window. The focus check only reads a flag.
- My own tests, kept outside the repo: 60 of 67 held. The 7 that broke are findings 2, 3 and 6. They also showed that every gesture reaches the DAW as one balanced begin and end, even when the window closes in the middle of a sweep.
- Sanitizers: the builder's 111 checks and my own, in a debug build with the address and undefined behaviour sanitizers. No report, no JUCE assertion, no leak.
- pluginval 1.0.4, strictness 10, with the GUI tests, on a fresh VST3 build: SUCCESS.
- Build: `cmake --build build` - passed. It recompiled five plugin files, so the builder's last plugin build was older than the committed code (finding 11).
- Screens: my own run of `SplitMixUiTests --shots` made 30 pictures. All 30 are the same, pixel for pixel, as the builder's pictures in `screenshots/`, so that folder is a true record. It holds the main screen at 75% (720 by 471), 100% (960 by 628) and 200% (1920 by 1256) in light and dark (`main-light-075.png`, `main-light-100.png`, `main-light-200.png`, and the same three with `dark`), the two `states-` pictures, bypass, Help, the bubble, and every sheet. I looked at each one, and at close crops of 75% and 200% for sharp text. I also rendered the mockup myself with a headless browser, for the main screen, each sheet, Help, bypass and the bar states, and laid each one over the plugin's picture.
- The builder's log: the test count, the cost table (17, 4 and 22 ms; 57, 9 and 84 ms; 203, 35 and 334 ms), the 20 saved pictures and their 2, 8 and 34 MB, and the mockup difference all check out. Finding 11 lists what does not.
- GitHub Actions, run 46902556344 for commit `709f34f`: passed on all three. Linux, Mac and Windows each built the plugin, ran the three tests and passed pluginval. The Mac job also checked the AU, and the Linux job ran clap-validator. The Windows job took 51 minutes (finding 13).

### Round 2 (commit `d1e74da`)

- Build: `cmake --build build` - nothing to do. The `build` folder already holds this commit, and the installed VST3 and AU are the same files, byte for byte.
- Tests: `ctest --test-dir build --output-on-failure` - 3 of 3 passed. `SplitMixUiTests` prints 122 of 122.
- Must-fix 1, checked against JUCE's code, not on a Windows machine:
  - VST3: the wrapper reads `usesWindowsMultiTouch()` and passes it to the window (`libs/JUCE/modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp:2009` and `:2016`). The editor now returns true (`src/PluginEditor.h:24`).
  - CLAP: the wrapper does not read it. JUCE calls `parentHierarchyChanged` on every child after it makes the window (`libs/JUCE/modules/juce_gui_basics/components/juce_Component.cpp:798`), and the editor then turns touch on for that window itself (`src/PluginEditor.cpp:43`).
  - Standalone: the same call finds the app's window and sets it there (`src/PluginEditor.cpp:41`). JUCE keeps the setting when it makes the window again (`libs/JUCE/modules/juce_gui_basics/windows/juce_TopLevelWindow.cpp:190`).
  - With touch on, a finger reaches the screen as a left button only. JUCE also throws away every click that Windows makes up from a touch, the long touch right click included (`libs/JUCE/modules/juce_gui_basics/native/juce_Windowing_windows.cpp:2817`). I found no other path from a long touch to a right click on a track. A right click with a real mouse still opens the sheet, as the mockup does.
- Must-fix 2: I ran my round 1 scroll test again, unchanged. All four cases that broke now hold. I then tried five more ways: scroll away and come back before lifting (on a row of choices and on a switch), a flick that scrolls with no drag event in between, a slide from one choice to the next with no scroll, and a plain tap after each. None set off a control, and the plain taps still work.
- My own tests after the fixes: 78 of 82 held. The 4 that broke are finding 5 (three checks) and the new finding 14 (one check). The 20,460 taps over the Mix panel still change nothing they should not.
- Sanitizers: the builder's 122 checks and my own again, address and undefined behaviour. No report, no JUCE assertion, no leak.
- pluginval 1.0.4, strictness 10, with the GUI tests: VST3 SUCCESS and AU SUCCESS, on the final build.
- Pictures: all 30 from my run are the same, pixel for pixel, as the committed ones. Against round 1 only the two Help pictures changed, which is the narrower message strip. So the new shadow images draw exactly as the old ones did.
- The fix commit touches no golden file, no parameter and nothing in `src/engine/`.
- The audio thread: the new fade uses three `juce::SmoothedValue`s, set up in `prepareToPlay` and stepped in `processBlock`. No allocation, lock, file access or logging.
- The log: rewritten. The test count, the two GitHub runs, the note about Core Graphics and the checker results on the final build all check out. Its cost table is a little slower than my run (I got 14, 3 and 17 ms; 46, 6 and 66 ms; 185, 21 and 258 ms; one meter 0.2, 0.3 and 0.8 ms; one bar 0.5, 1.1 and 3.6 ms), so it does not flatter. Two places say finding 5 is fixed, and it is not (see finding 5).
- GitHub Actions, run 46915209493 for commit `d1e74da`: passed on Mac, Windows and Linux, with the same steps as before. The Windows job took 51 minutes again.

## Findings

| # | Finding | Severity | Evidence | Status |
|---|---------|----------|----------|--------|
| 1 | On a Windows touch screen, a long touch on a bar's track opens the layer's sheet. JUCE 9 turns touch off on Windows unless the plugin asks for it, and Split Mix does not ask. Windows then turns each touch into mouse clicks, and a long touch becomes a right click. A right click on a track opens the sheet. This breaks the locked rule "a bar's track never opens a sheet on a long touch". A bar is also likely to wait for the finger to move or lift before it reacts, because Windows holds the click back while it decides. | must-fix | `libs/JUCE/BREAKING_CHANGES.md:603` ("Multi-touch is now disabled on Windows by default", with the fix: override `usesWindowsMultiTouch()`). `src/PluginEditor.h:12` has no such override. `src/ui/MixBars.cpp:97` opens the sheet on any right click. The CLAP wrapper on Windows never passes the setting on (`libs/clap-juce-extensions/src/wrapper/clap-juce-wrapper.cpp:2534`), and the standalone window needs `setUsingWindowsMultiTouch (true)`. Found by reading JUCE's code. Not run on Windows. | fixed. Round 2: `src/PluginEditor.h:24` returns true from `usesWindowsMultiTouch()`, and `src/PluginEditor.cpp:41` and `:43` ask the standalone window and the CLAP window. Traced through JUCE's code for VST3, CLAP and the standalone app (see Round 2 above). Not yet tried on a Windows touch screen |
| 2 | A finger that scrolls a sheet sets off the control it landed on. JUCE scrolls a list when a finger drags over it, and the list moves with the finger. So the finger is still over the same control when it lifts, and the control acts. Scrolling the settings can change the window size, the theme, what the room hears or an extra output. Scrolling the amp list picks another amp. A mouse does not do this. | must-fix | `src/ui/Widgets.cpp:82` (`Button::mouseUp`) and `src/ui/Widgets.cpp:523` (`Segmented::mouseUp`) act on every release and never ask whether the finger dragged. JUCE has `Viewport::isCurrentlyScrollingOnDrag()` for this. In my test, a finger on the Window size row that scrolled 60 points left the window at 200%. The same test flipped the theme, switched on the Amp output and changed the amp from number 0 to number 4. | fixed. Round 2: `Widget::touchStarted` and `Widget::listScrolled` (`src/ui/Widgets.cpp:31` and `:37`), used by `Button` (`:91`, `:104`) and `Segmented` (`:558`, `:566`). My round 1 test holds in all four cases, and five more attempts did not break it |
| 3 | Two fingers on two bars fight. The bars remember one touch only. With a finger on Clean and a second on Room, the first finger moved Room and left Clean alone. After the first finger lifted, the second did nothing. This cannot happen on Windows today because of finding 1. It will happen as soon as touch is turned on there, so fix it in the same change. It can happen on a Linux touch screen now. The mockup has the same fault. | nice-to-have | `src/ui/MixBars.cpp:328` (one `touch` for all three bars). My test: Clean stayed at 50 and Room went to 90. Two fingers on two tiles work. | fixed. Round 2: each finger has its own state (`src/ui/MixBars.cpp:342`). With two finger numbers, Clean went to 90 and Room stayed at 20, and the second finger still worked after the first lifted. Two crossing sweeps and five fingers leave no gesture open. One small fault is left: finding 14 |
| 4 | In VST3 and CLAP on the Mac the plugin can never get a key. With `EDITOR_WANTS_KEYBOARD_FOCUS FALSE`, JUCE makes the window refuse the keyboard. The space bar is safe there, but Tab, the arrow keys, M and S cannot work in Bitwig or in Reaper's VST3. They can work in the AU, the standalone app, Windows and Linux. The PRD lists the arrow keys for the bars. `tech-stack.md` says "in VST3 and AU the DAW keeps every key anyway", which is wrong for the AU and for Windows. Michael should decide whether keys in a DAW matter for version 1. | nice-to-have | `CMakeLists.txt:56`. `libs/JUCE/modules/juce_audio_plugin_client/detail/juce_VSTWindowUtilities.h:56` adds `windowIgnoresKeyPresses`. The CLAP wrapper calls the same function at `clap-juce-wrapper.cpp:2494`. `agent-os/product/tech-stack.md:83`. From reading. Not tried in a DAW. | open, left for Michael. Round 2: `tech-stack.md:84` and the log now say it correctly |
| 5 | With a sheet opened by a mouse or a finger, the Tab key walks through the covered main screen, not the sheet. A key press can then work a control under the dark veil. | nice-to-have | `src/ui/Sheets.cpp:666`: focus moves into the sheet only when a control already had it. From reading. It needs a real window to see. | open. Round 2: the fix does not work for a sheet opened with a mouse or a finger. The sheet layer now takes the keyboard (`src/ui/Sheets.cpp:636` and `:690`), but JUCE's Tab then leaves it. I followed JUCE's own steps (`Component::moveKeyboardFocusToSibling`) on the same tree as in a DAW: Tab goes from the sheet layer to the screen, and the next Tab to the Noise Meld logo button under the veil. Shift+Tab goes to the Out meter under the veil. Starting on Done, 40 Tabs stay inside the sheet, as in round 1. The log (lines 85 and 134) and `tech-stack.md:84` say Tab stays inside an open sheet. Giving the keyboard to Done in both cases would fix it |
| 6 | The standalone app's device lists are plain JUCE menus with rows 23 points tall. The touch rule asks for 44. | nice-to-have | `src/ui/Sheets.cpp:517`. Measured with the same font and menu look: 23 points. | fixed. Round 2: `src/ui/Sheets.cpp:520` asks for rows 44 points tall. With the same font and menu look, JUCE gives 44. I did not open a real menu |
| 7 | The saved shadow pictures cost more than the log says. Every draw copies each whole picture again, because they are kept as software images. A meter redraw also copies the pictures of the panels next to it, because a shadow is skipped only when the redrawn area is more than 80 points away. At 200% on a Retina screen one meter redraw takes about 3 ms, and both meters redraw 30 times a second while sound plays. That is close to a fifth of one processor core. One bar redraw takes 7.5 ms. At 100% on a Retina screen they take 0.8 and 1.9 ms. On Windows the same copy is an upload to the graphics card on every draw, and nobody has measured it. After real use the pictures also take 5, 15 and 55 MB, not 2, 8 and 34. | nice-to-have | `src/ui/Shadows.cpp:154` (`SoftwareImageType`) and `src/ui/Shadows.cpp:171` (`expanded (80.0f)`). `libs/JUCE/modules/juce_graphics/native/juce_Direct2DGraphicsContextImpl_windows.cpp:283` converts a software image on each draw. My timings: In meter 2.8 ms, Out meter 3.3 ms, bar 7.5 ms at 3840 wide. 42 pictures and 54.7 MB after pressing things and opening every sheet. | fixed. Round 2: the pictures are kept in the system's own image type (`src/ui/Shadows.cpp:169`), and a shadow is skipped unless it reaches into the redrawn area (`:185`). At 3840 wide one meter redraw now takes 0.8 ms (it took 2.8 to 3.3) and one bar 3.3 to 3.6 ms (it took 7.5). At 1920 wide: 0.3 and 1.1 ms. The pictures still take up to 55 MB at the top size, and Windows is still not measured. The log now says both |
| 8 | A long message at the top is wider than in the mockup. The mockup's strip is never more than 480 wide and wraps to two lines. The plugin's can be 600 wide on one line, so it also covers B and part of the name "split mix". | nice-to-have | `src/ui/Screen.cpp:669` and `src/ui/Screen.cpp:731`. In the Help pictures the strip starts at x 194 in the plugin and at 245 in the mockup. | fixed. Round 2: `src/ui/Screen.cpp:15`. The Help strip now starts and ends at the same points as in the mockup (x 245 to 714) and wraps the same way |
| 9 | Tiles, mix bars and the rows of choices have no name for a screen reader. The mockup names them ("Amp drive", "Clean level"). The log says they have a name. | nice-to-have | `src/ui/Widgets.cpp:143` and `src/ui/MixBars.cpp:16` never call `setTitle`. Log line 108. | fixed. Round 2: tiles (`src/ui/Widgets.cpp:165`), mix bars (`src/ui/MixBars.cpp:21`) and the rows of choices in `src/ui/Sheets.cpp` have names. The log is right now |
| 10 | An extra output switch turns its output on and off at once, with no fade. It can click while sound plays. | nice-to-have | `src/PluginProcessor.cpp:175`. | fixed. Round 2: `src/PluginProcessor.cpp:183` to `:205` fade each extra output over 30 ms, in and out. Nothing in it allocates or waits. The builder's new test passes |
| 11 | The log is not finished, and three of its lines are off. Its GitHub Actions part still says "(Added after the push.)". Its pluginval and auval results come from a plugin build older than the committed code: the installed plugins are from 09:16, and the source changed until 09:25. The cost table says "JUCE's software drawing", but on the Mac that test draws with Core Graphics, as a real window does. | nice-to-have | Log lines 61, 62, 67 and 122. My `cmake --build build` recompiled `Widgets.cpp`, `Screen.cpp`, `Sheets.cpp`, `PluginEditor.cpp` and `PluginProcessor.cpp` for the plugin. A fresh VST3 passes pluginval at strictness 10, and the Mac job on GitHub checked the AU of this commit. | fixed. Round 2: the log is finished and its numbers check out. The installed plugins are now the final build. Two sentences about finding 5 are wrong (see finding 5). The last line of the log, with the result of run 46915209493, is not committed yet |
| 12 | Both pairs of arrows count the amp list to know where to wrap. It works only while the amp list and the room list have the same number of sounds. | nice-to-have | `src/ui/Screen.cpp:391`. | fixed. Round 2: `src/ui/Screen.cpp:382` counts each panel's own list |
| 13 | The Windows job on GitHub now takes 51 minutes. It took 29 before this phase. The new screen test compiles JUCE and the amp engine once more, and the Windows job keeps no compiled files between runs. The repo is private, so these minutes are limited. | nice-to-have | Run 46902556344: Windows from 14:26 to 15:17 UTC, Linux 13 minutes, Mac 5 minutes. The step "Keep compiled files between runs" is skipped on Windows. `cycles/2026-12-01-first-release/summary.md` still says a run costs about 20 Windows minutes. | open, left for Michael. Round 2: run 46915209493 took 51 minutes on Windows again. `summary.md` has the new numbers |
| 14 | New in round 2. A second touch-down for a finger number that is already down forgets the bars that finger held. Their DAW gesture then stays open until the window closes. It needs an odd case to happen: JUCE gives the mouse and the first finger the same number 0, so a mouse button held on one bar plus a finger on another does it. A lost lift would too. Before the fix, every lift ended all three gestures. | nice-to-have | `src/ui/MixBars.cpp:350` (`*t = {}` with no `end()` for the old bars). My test: down on Clean, down on Room with the same number, one lift. The DAW saw 2 gestures begin and 1 end. | open |
| 15 | New in round 2. A tap that stops a list that is still gliding after a flick also sets off the control under the finger. The scroll check only looks at whether the list moved between this touch and its lift. Phones swallow such a tap. Small: the sheets scroll only a little. | nice-to-have | `src/ui/Widgets.cpp:37` (`listScrolled`). From reading. JUCE's list keeps gliding after the finger lifts (`libs/JUCE/modules/juce_gui_basics/layout/juce_Viewport.cpp:38`, a position with momentum). | open |

## Notes for the user

The plugins installed on the Mac mini are now the final build of `d1e74da`. You do not need to run `scripts/install-local.sh` before you test.

Both must-fix faults are fixed in the code. I checked the first against JUCE's own code and the second with made-up touches. Neither has met a real finger. On the Lenovo, with the Windows build from GitHub, try these three things first:

- Hold a finger still on a bar's track for two seconds. No sheet should open, and the bar should jump to the finger at once.
- Open Settings and scroll it with a finger that starts on the Window size row. Nothing should change.
- Put two fingers on two bars and move them. Each bar should follow its own finger.

Finding 4 is yours to decide. The plugin keeps its promise about the space bar on the Mac by never taking the keyboard at all in VST3 and CLAP. The price is that Tab and the arrow keys do nothing there. Finding 5 only matters where the keyboard does reach the plugin: the AU, the standalone app, Windows and Linux.

Finding 13 is also yours: the Windows build on GitHub takes 51 minutes of a limited budget.

Things only you can check at the gate:

- The real window in Bitwig and Reaper, in light and dark, at 75%, 100% and 200%. The pictures are drawn by the same code, but nobody has looked at a window on a screen.
- The space bar in Bitwig and Reaper after a click in the plugin.
- The standalone app: the device rows with your audio interface, the taller rows of their lists, and whether it still starts silent with a buffer of 0.
- The sound through each control, by ear. An extra output should now fade in when you switch it on.

For the coordinator: `log.md` has one changed line that is not committed (the result of run 46915209493).

My test program, its output, my pictures and my mockup renders are in a scratch folder that a reboot clears:

- `/private/tmp/claude-501/-Volumes-Dock-SSD-Source-Repos-NoiseMeldOrg-split-mix/d8d3d893-02fc-4df6-ac39-7f77a058df04/scratchpad/review/scratch/review.cpp`
- `/private/tmp/claude-501/-Volumes-Dock-SSD-Source-Repos-NoiseMeldOrg-split-mix/d8d3d893-02fc-4df6-ac39-7f77a058df04/scratchpad/review/scratch/run-round1.log`
- `/private/tmp/claude-501/-Volumes-Dock-SSD-Source-Repos-NoiseMeldOrg-split-mix/d8d3d893-02fc-4df6-ac39-7f77a058df04/scratchpad/review/scratch/run-round2.log`
- `/private/tmp/claude-501/-Volumes-Dock-SSD-Source-Repos-NoiseMeldOrg-split-mix/d8d3d893-02fc-4df6-ac39-7f77a058df04/scratchpad/review/shots2/`
- `/private/tmp/claude-501/-Volumes-Dock-SSD-Source-Repos-NoiseMeldOrg-split-mix/d8d3d893-02fc-4df6-ac39-7f77a058df04/scratchpad/review/mock/`

## Note from the builder, after round 2

The reviewer did not check this part.

- Finding 5: changed again in the commit after `d1e74da`. The sheet layer and the screen now catch the Tab key and send focus to Done. In a real window (the standalone app), sixteen Tabs stayed inside Settings when it was opened with the keyboard. The case of a sheet opened with the mouse has a test, and no real window check.
- Finding 14: fixed in the same commit, with a test.
- Finding 15: still open.
- The mouse tests in a real window were done after round 2. Their results are in `log.md`, under "Mouse tests in a real window".
