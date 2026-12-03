# Phase 4 log: Your own plugins and files

**Built:** 2026-12-02. Engine `af5c5fd`, hosting `9e710fb`, mockup `f233300`, screen `4017904`, then fixes from Bitwig in `bdc0920`, `4e22685`, `7781367` and `986b804`. This log and the pictures are in the commit after them. The approved plan is `plan.md` in this folder.

## What's new in the plugin

- **Your own plugins in the Amp and Room slots.** VST3 on every system, AU on the Mac. Tap the slot's name, then "Your plugins".
- **The Change list has three tabs:** Built in, Your plugins and From a file.
- **Your plugins** has a search box, "Used lately" and "All plugins". You can type in the search box in Bitwig too.
- **The first scan** starts when you first open "Your plugins". Each plugin is checked in a separate small program. A plugin that crashes or hangs while it is checked is skipped, and the DAW stays up. The end of the list names the skipped ones. "Look for plugins again" tries them once more.
- **The panel shows the plugin's maker and its delay** ("adds 0.7 ms"). "Open plugin" opens the plugin's own window, kept above the DAW.
- **The timing stays right.** Clean, Amp and Room line up, even when a plugin adds delay, up to 1 second per slot. The DAW is told the total.
- **An amp plugin turns Cab off,** and a message says so. Back to a built-in amp turns Cab on again. **A room plugin dims Size** ("In plugin").
- **The plugin's name shows under its mix bar.** The panel title stays Amp or Room.
- **Files:** an amp capture (`.nam`) in Amp, a room recording (WAV or AIFF) in Room, and a cab file (WAV or AIFF) in the Cabinet sheet. A copy of the file is saved inside the project.
- **Saved with the project:** the plugin and all its settings. On a computer without it, the name shows in red with "Not installed". Tap the name to replace it. Its settings are kept, so saving again loses nothing.
- **A plugin that crashed the DAW while the project opened** shows "It did not load" next time, instead of crashing again.
- **Eight knobs per slot for the DAW** ("Amp knob 1" to 8, "Room knob 1" to 8). Tap "Knobs for the DAW", tap Link, then move a control in the plugin. The DAW can then automate it, and a move in the plugin moves the DAW knob.
- **Level match follows Drive with an amp plugin too.** Split Mix measures the plugin in the background.
- **Fixed from phase 3 (finding 15):** a touch on a list that still glides only stops it. It no longer presses the control under your finger.

## What was built

| Part | Files |
|---|---|
| Scanner helper | `tools/scanner/Scanner.cpp` and `Info.plist` (new): `SplitMixScanner --scan <format> <id> <result file>`. One plugin per launch. A crash handler exits at once; Windows crash boxes are off. An AUv3 is scanned on a thread while the message loop runs. It writes a `.part` file, then moves it. No Dock icon on the Mac. |
| Plugin list | `src/host/PluginList.*` (new): JUCE's `KnownPluginList` with a custom scanner that runs the helper, 4 at once, 30 s each, a retry after a crash, a unique result file per check. The list file, "Used lately" per slot, "not measured" plugins, `find()` for a saved plugin, the effects-only filter. |
| One slot's plugin | `src/host/HostedSlot.*` (new): load (now or posted for an AUv3), prepare, the lock-free hand-off to the audio thread, the play head, saved state, the load pedal, the measuring copy, the knob links, the plugin window. |
| Plugin window | `src/host/PluginWindow.*` (new). |
| Slots interface | `src/host/Slots.h` (new): what the screen asks of the processor. |
| Engine | `src/engine/External.h` (new); `EngineParams` (`ampSource`, `roomSource`, `cabFileLoaded`, plugin delays); `DspHelpers.h` (`TapDelay`, `SwapBox`); `AmpStage` (user capture voice, cab file as Cab 4, the user's plugin); `RoomStage` (room file, the user's plugin); `Engine` (delay lines, alignment, the dip, the worker for files); `AmpCurve.*` (new: the level curve and `measureCurve`, taken out of `BuiltInSounds`); `UserSounds.*` (new: reading and checking user files). |
| Processor | `src/PluginProcessor.*`: two slots, files, state version 3 (`SMX1`, XML, binary parts), `readProject()`, the delay timer, plugin tails, Cab off and back. |
| Screen | `src/ui/Screen.*` (panel states, maker and delay, Open plugin, Size "In plugin", messages); `src/ui/Sheets.*` (the three tabs, search, scan progress, skipped note, knobs sheet, Settings group "Knobs for your own plugins", cab file rows); `src/ui/Widgets.*` (`SearchBox`, `GlidingList`, tile notes); `src/ui/MixBars.cpp` (name under the bar); `src/ui/KeyMonitor*` (new, Mac key monitor); `src/PluginEditor.*` (file chooser, key monitor, closing plugin windows). |
| Mockup | `design/mockup/kit.js` and `kit.css`: the skipped note, the name under the bar. `design/mockup/shot.py` and `measure.py` (new) for pictures and places. |
| Build | `CMakeLists.txt`: hosting on, the `SplitMixScanner` target, its copy and signing into each bundle, the test plugins, `SplitMixHostTests`. `.github/workflows/build.yml`: `tools/scanner/**` in the path filters. |
| Tests | `tests/HostTests.cpp` (new, 80 checks); `tests/plugins/TestDelay.cpp` and `BadModule.cpp` (new test plugins: a known delay, a crash, a hang); `tests/EngineTests.cpp`; `tests/UiTests.cpp` (232 checks). |
| Scripts | `scripts/check-local.sh` (new): pluginval 1.0.4 at strictness 10 on the VST3 and AU, then auval. |
| Docs | `agent-os/product/tech-stack.md` (a new "Hosting the user's plugins" section, user files, delays, scripts), `agent-os/product/roadmap.md` (the plugins page, Gumroad), the PRD (Stretch and plugin folders for phase 5), `AGENTS.md` (save what you work out). |

## Checks run

| Check | Result |
|---|---|
| `ctest --test-dir build` on the Mac | 4 of 4 passed: the parameter list (unchanged), the engine (91 checks), the screen (232), the host (80). No warnings. |
| Host: the scan | The crash and hang test plugins are skipped and remembered; the test program stays up. A second scan takes under 2 s. "Look for plugins again" skips them again. A deleted skipped plugin leaves the note. A missing helper skips nothing and says why. |
| Host: timing | A click through a 64-sample plugin: clean and amp land together at 2064, as one click. A change to 256 is lined up and told to the DAW. A room plugin's delay adds to the amp's (2320). No memory taken while sound plays through two plugins. |
| Host: save and links | A project with two plugins, their settings and a knob link reopens the same. The link works both ways. A missing plugin keeps its state through a save. The load pedal marks a plugin that crashed. |
| Host: files | Four example captures from NAM's own repo: WaveNet and LSTM play; the two slimmable ones are refused with a message. A room file and a cab file survive a save. |
| Real impulse responses | `SplitMixHostTests --ir-folder "/Volumes/Win-D$/Impulse Responses"`: 1973 of 1980 files load. The 7 refused are silent (all zeros). |
| Bitwig, CLAP, Mac mini | UADx Showtime 64 in Amp ("adds 0.7 ms"), Crystalline in Room, names under the bars. A knob linked to Showtime's Volume; Bitwig automation moved it (80% gave 8.2, then 30%). Saved, quit, reopened: both plugins, their settings and the link came back. Michael did not do a careful A/B listen of the sound before and after the reopen. The search box took typing. The crash test plugin was skipped, Bitwig stayed up. After the fix in `4e22685`, a real scan of 179 plugins skips only the crash test plugin. |
| Bitwig: a capture file from the web | "Helga B 6505+ Green ch - NoBoost.nam", a public capture from the web, loaded through Amp, From a file. Michael played it: "wow it played". Cab stayed on (2x12), as it should for a capture. |
| pluginval 1.0.4, strictness 10, in process, with its window tests (`scripts/check-local.sh`, on `986b804`) | VST3: SUCCESS. AU: SUCCESS. |
| `auval -v aumf Spmx Nmld` | AU VALIDATION SUCCEEDED. |
| Pictures | `screenshots/plugin/`: the three tabs, the scan, the skipped note, the knobs sheet, the Settings knobs group, the cab file, and the panel states (empty, missing, file, failed, plugin), both themes. `screenshots/mockup-bar-names.png`: the mockup's name under the bar. |
| GitHub Actions | Run 47003198476 (`bdc0920`): Mac, Windows and Linux passed; Windows took 50 minutes, because the new hosting settings changed every file. Run 47015264556 (`2f37a9a`): Windows passed in 15 minutes, but Mac and Linux failed in the screen test (review finding 1, fixed below). |

## Decisions the PRD did not settle

These are also in `plan.md`. The main ones:

- **Effects only.** Instruments, MIDI-only plugins and Split Mix itself never show. One entry per plugin: when a plugin comes as VST3 and AU, the VST3 shows.
- **When it scans:** never when the window opens (pluginval opens it many times). The first time "Your plugins" opens, then only new or changed files.
- **A panel with nothing playing** (empty, missing, failed) acts as switched off. With the amp not playing, the room hears the clean sound. The DAW's Amp on and Room on keep their values.
- **The built-in choice parameters do nothing while a plugin or file is loaded.** DAW automation never unloads the user's plugin.
- **Mono or stereo applies to the user's amp too.** Mono feeds one channel and sums the output.
- **Drive into a user plugin:** Drive 0 is no change. A user capture gets the built-in amp's input level, and its output is measured on load like the built-ins.
- **Drive compensation** (Michael: "what is best for the mixer"): a second copy measures the plugin in the background, again 1.5 s after its controls stop moving. If that fails or takes over 10 s, Level match uses its 3 s catch-up for that plugin.
- **Files are copied into the project** (Michael), gzip'd, as binary parts of the state. ConvNet and slimmable captures are refused with a message, because they take memory or a lock while sound plays.
- **Size limits:** a room file up to 12 s, a cab file up to 1 s (longer ones fade out at the cut). Files over 64 MB are refused.
- **The cab file is level matched** to the built-in 2x12, so a change of cabinet does not jump.
- **The maker's name drops a trailing note in brackets** ("Universal Audio (UADx)" shows "Universal Audio"), so the delay fits on the panel.
- **The search box has no focus ring.** Michael saw the ring cut off at the left; the caret shows it is in use.

## Where the work left the PRD, and why

- **The plugin's name under its mix bar.** Michael asked (2026-12-02). The mockup was changed first (`f233300`).
- **Stretch for room recordings and user plugin folders** were asked for during this phase. Both went into the PRD's phase 5, not here. Stretch takes the Room panel's Tone tile; "Room tone" stays a DAW parameter.
- **The skipped note** at the end of the plugin list was added to the mockup first.

## What the next phase needs to know

- **New DAW parameters** (Stretch: "Room stretch") go at the end with a higher version hint. `ctest` guards the list.
- **The Room panel's Tone tile** becomes Stretch in phase 5. Size and Stretch act on the room's recording; with a room plugin, Size is dimmed ("In plugin"), and Stretch should be too.
- **User plugin folders** (phase 5): `PluginList::Options::vst3Folders` already takes extra folders; the setting is not built.
- **The plugin list file** is `~/Library/Application Support/Noise Meld/Split Mix plugins.xml` on the Mac. Delete it to start the scan again from nothing.
- **A test with a plugin in Bitwig:** the first click on a plugin window often only brings the window forward. Click again. A screen-text tool on this Mac takes Command-Shift-G, so in a file box type `~` to get the "go to" line. In Bitwig's file box, Command-A and Return did not reach the box from `cliclick`; ask Michael to pick a file.
- **The Gumroad link** for the About box comes in phase 5 (open question in `summary.md`).

## Not checked by the builder

- **Windows and Linux in real use.** The tests and pluginval run there in GitHub Actions; no plugin was loaded in a DAW there.
- **Reaper.** Only Bitwig (CLAP) was used.
- **The VST3 and AU versions in a DAW.** The search box key monitor was seen in the CLAP only.
- **Level match by ear** with an amp plugin while Drive moves.
- **Real touch** on the Lenovo.

## Known small issues

- **A plugin window can open behind Split Mix's window** after a click in Bitwig. Clicking it brings it forward.
- **A long maker name** still cuts off the delay text on the panel.

## Fixed after the review

Review round 1 (`review.md`) found 5 must-fix faults and 11 nice-to-haves. All 5 must-fix and 10 of the nice-to-haves are fixed. Finding 8 is fixed in part.

| Finding | What changed |
|---|---|
| 1, must-fix: the search box was thrown away when the quick check ended | When the check ends, the rows are filled again in place (`Sheets.cpp`, the plugins tab's `onSync`). The box keeps its text and the keys. New screen test: type, let the check end, and the box is the same one, still typing. The screen and host tests print each line at once (`std::unitbuf`), so a crash shows where it was. The screen and host tests passed 5 runs in a row. |
| 2, must-fix: the skipped list was read and changed on two threads | The scan works on a private copy of the list and hands its results over in one step, under `PluginList::lock`, at the end. Every reader copies under the same lock. Gone plugins are collected first, then removed. During a check the screen shows the list as it was. |
| 3, must-fix: the load pedal was cleared too early | The line now stays through `setStateInformation`, `prepareToPlay` and the first 8 blocks (or 5 s with no sound, for a stopped DAW). Each line carries a token, and lines of loads under way in this DAW do not count, so the same plugin can load in both slots at once (that broke the save test at first). A load that never finished, an unload and a normal close remove the line. New host test: the line is there while the plugin starts and gone once it has played. |
| 4, must-fix: a knob link sent the plugin's own move back to it | The timer records the value it gives the DAW knob before it moves it, and the audio thread never sends that value back. The plugin's own gesture begins and ends the DAW knob's gesture; a move with no gesture of its own ends after 300 ms of rest. New host test, with sound on its own thread: a 40-step drag never jumps back, and the DAW sees one gesture. |
| 5, must-fix: project file parts were unpacked with no size limit | `unpack` reads in 64 KB chunks and stops past 64 MB (the part is then treated as missing). `readImpulse` refuses rates above 768 kHz and more than 8 channels, and reads only the one or two channels it uses. |
| 6: a change of a plugin's delay cut the sound | The sound fades out over 10 ms, the plugin is prepared again, then it fades back in. If no sound runs, the change goes ahead after 200 ms. |
| 7: `swapOutAndWait` prepared a plugin the audio thread still held | It now says whether the audio thread let go. If not, the timer tries again on its next tick, and a prepare from another thread tries again 20 ms later. |
| 8: "not measured" was remembered forever | A timeout is no longer remembered (only a copy that could not be made, or no usable curve). "Look for plugins again" clears the list. Left as is: the second copy is still made on the message thread during a project's load. |
| 9: a restored project kept the old plugin's curve | `restoreSlots` clears it when the amp's plugin changes. |
| 10: a late file read won over a later choice | Each slot (and the cab file) has a request number. A read that ends after another file, a plugin, Built in, Remove or a project's load is dropped. |
| 11: the scanner blamed plugins for its own faults | Only a crash (exit 3, a signal, a Windows exception) or a hang skips a plugin. Exit 2 or 4 means "not checked", and the list says the checker could not save what it found. A missing helper also checks nothing and skips nothing. |
| 12: the project was marked changed right after it opened | For 1.5 s after a project's load, the plugin's own change calls refresh the saved settings but do not tell the DAW. |
| 13: Level match compared the input with later layers | Level match now measures against the trimmed input as late as the layers (`Engine::inputLate`). With no plugin delay nothing changes. |
| 14: a delay over 1 s was cut without a word | The panel says "adds 1.4 s, too long to line up". |
| 15: two small thread slips | `rate` and `offline` are atomics. A prepare from another thread no longer touches `owned`: it holds the slot silent and asks the message thread. `getTailLengthSeconds` reads the slots' atomics, not `sources`. |
| 16: the host tests played on the message thread | `play()` runs the blocks on a thread of their own while the main thread runs the message loop. The allocation check still passes. |

A slip made and caught while fixing finding 8 (not in round 1's code): the new `Measurer::run` moved the curve away before it checked it, so every measure counted as failed. The host test caught it before the commit.

Review round 2 found finding 4 still open and three new ones:

| Finding | What changed |
|---|---|
| 4, must-fix: the echo was still there | The DAW knob holds values snapped to its 0.1 step, and the check compared the plugin's raw value. The timer now stores the knob's snapped value (`convertTo0to1 (convertFrom0to1 (value))`). The drag test now uses steps between the knob's marks; with the old line put back for one run, it fails. |
| 17, must-fix: the plugin's last move was skipped forever | The skip is one-shot: the audio thread takes the stored value with an `exchange` on the knob's next change, whatever it is. New host test: the DAW moves the knob away and back to the plugin's last value, and the plugin follows both times. |
| 18: a load in another DAW process looked like a crash | Each pedal line holds its process id. A line counts as a crash only when it is not this process's load under way and its process is gone (Bitwig can host plugins one per process). An older line with no id still counts. |
| 19: the log blamed round 1's code for the curve slip | Corrected above: the slip was made and caught during the fixing. |

The save test then failed 4 times in 6 runs: the DAW knob's move of Gain, which JUCE's host side sends to a VST3 through a cache it flushes 60 times a second, landed after the test's next setting (made on the message thread, which JUCE sends at once). Split Mix itself never sets a plugin's control from the message thread; the test does, to stand in for a move in the plugin's window. The test now waits 200 ms and plays a moment of sound before it saves; 10 runs in a row passed. In a DAW this needs an automation move and a move in the plugin's window within about 16 ms of each other, where either value winning is fine. The reviewer judged it a test-only issue (round 3).

After round 1 and round 2: `ctest` 4 of 4. The screen test has 237 of 237 checks, the host test 87 of 87, the engine test 91 of 91, and there are no warnings. The screen and host tests passed 3 more runs in a row. pluginval (VST3 and AU, strictness 10) and auval passed on `3618c60`.
