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
| Bitwig, CLAP, Mac mini | UADx Showtime 64 in Amp ("adds 0.7 ms"), Crystalline in Room, names under the bars. A knob linked to Showtime's Volume; Bitwig automation moved it (80% gave 8.2, then 30%). Saved, quit, reopened: both plugins and the link came back. The search box took typing. The crash test plugin was skipped, Bitwig stayed up. After the fix in `4e22685`, a real scan of 179 plugins skips only the crash test plugin. |
| Bitwig: a capture file from the web | "Helga B 6505+ Green ch - NoBoost.nam", a public capture from the web, loaded through Amp, From a file. Michael played it: "wow it played". Cab stayed on (2x12), as it should for a capture. |
| pluginval 1.0.4, strictness 10, in process, with its window tests (`scripts/check-local.sh`, on `986b804`) | VST3: SUCCESS. AU: SUCCESS. |
| `auval -v aumf Spmx Nmld` | AU VALIDATION SUCCEEDED. |
| Pictures | `screenshots/plugin/`: the three tabs, the scan, the skipped note, the knobs sheet, the Settings knobs group, the cab file, and the panel states (empty, missing, file, failed, plugin), both themes. `screenshots/mockup-bar-names.png`: the mockup's name under the bar. |
| GitHub Actions | Run 47003198476 (`bdc0920`): Mac, Windows and Linux passed. Windows took 50 minutes: the new hosting settings changed every file, so the cache missed. The next run shows the usual time. |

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
