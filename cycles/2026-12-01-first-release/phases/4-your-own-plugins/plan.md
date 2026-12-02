# Phase 4 plan: Your own plugins and files

## Context

Phase 4 of `cycles/2026-12-01-first-release`. The two slots (Amp and Room) open up: a user can load their own VST3 (any system) or AU (Mac) plugin, an amp capture (.nam), a room recording (.wav) or a cab file (.wav). Today the slots hold only built-in sounds, the Change list's "Your plugins" and "From a file" tabs are dim, and JUCE hosting is off.

Done when (PRD): in Bitwig on the Mac mini, Michael loads UADx Showtime 64 in the amp slot and Crystalline in the room slot, saves, closes and reopens the project, and hears the same sound. He links a knob to the amp's gain and automates it from Bitwig. A capture file downloaded from the web plays in the amp slot. A plugin known to crash on scan is skipped without taking Bitwig down.

A separate Plan agent checked a first draft against the code and JUCE's source. Its 12 findings are folded in below.

## Michael's answers (2026-12-02)

1. A loaded file (capture, room recording, cab file) is **copied inside the project**.
2. The search box **takes keys while you type**, also in VST3 and CLAP on the Mac.
3. **Drive compensation:** "do what is best for the mixer". So Level match measures the user's amp plugin (below).
4. **Gumroad:** Split Mix goes on a Gumroad page, free, pay what you want. For phases 5 and 6.

## Choices the agent makes (go in the log)

- **Plugin window:** a separate window per slot, kept above the DAW, titled "Split Mix, Amp: <name>". It closes with Split Mix's own window.
- **What the list shows:** effects only, VST3 everywhere and AU on the Mac. Instruments and Split Mix itself never show.
- **When it scans:** never when the window opens (pluginval opens it many times). A first scan starts when the user first opens "Your plugins"; after that, opening the tab checks only new or changed plugins, and "Look for plugins again" checks all, skipped ones too.
- **A panel with nothing playing** (empty, missing, could not load) acts as switched off: its layer is silent, its bar says Off, Level match makes up, and with the amp not playing the room hears the clean sound. The DAW's Amp on and Room on keep their values.
- **The built-in choice parameters** do nothing while a plugin or file is loaded. Automation never unloads the user's plugin.
- **Mono or stereo amp** applies to the user's amp plugin and capture file too: Mono feeds one channel and sums the output.
- **Drive into a user plugin:** Drive 0 is unity (no change), −24 to +24 dB around it. A user capture gets the built-in amp's input level (Drive 0 puts a 0 dBFS synth at −24 dBFS into it), and its output trim is measured on load, as for the built-in voices.
- **Drive compensation for the user's amp plugin:** the plugin plays at once. A second copy, made on the message thread and run on a worker thread, measures its level curve in the background (with its delay allowed for, at the DAW's rate, no cab, after 1 s of warm-up). While the plugin's window is open the copy is kept, and it measures again 1.5 s after the plugin's own controls stop moving. If a copy cannot be made or takes over 10 s, the plugin is remembered as "not measured" and Level match uses the slow 3 s catch-up for it. The room slot is not measured.
- **Delay:** kept in time up to 1 second per slot. Clean has two taps: the amp's delay for the room's feed, the amp's plus the room's for the Clean layer. The Amp layer waits for the room. Bypass's dry sound waits for the total. The Drive value used for the amp's curve waits with the Amp layer. A change dips the sound for about 30 ms. The DAW is told the total from a message-thread timer, only when it changed. The reverb plugin's tail is added to the tail time reported.
- **Missing:** the name (in red, "Not installed") is the Replace button, as in the mockup. The saved plugin state is kept, so saving again loses nothing.
- **A plugin that crashed the DAW while loading** reopens as "It did not load" next time (a small "load pedal" file), instead of crashing on every reopen.
- **Knob links:** two-way, saved by the plugin's parameter id. A DAW move of "Amp knob 3" turns the linked control; turning the control in the plugin's window moves "Amp knob 3", so the DAW can record it. A change goes the other way only when it is bigger than the knob's own step, so the two never fight.
- **Files in the project:** compressed (gzip) and kept as a binary part of the saved state, not as text. The panel warns when one file is over 20 MB. Capture files with ConvNet or Slimmable models are refused with a message (they take memory or a lock while sound plays).
- **Phase 3's open touch fault 15** is fixed here, because the plugin list is long.
- **One mockup change first:** a line at the end of the plugin list, "N plugins were skipped, because they crashed while they were checked."

## How it is built

### 0. Housekeeping (first commit)
- Phase 3b log: the Windows build took 22 minutes in run 46967554579 (goal: 25 or less).
- `summary.md` Decisions: Michael's answers above, including Gumroad (free, pay what you want; the About box's Support button and the README link there; installers stay on GitHub too; this answers "which service takes the gifts" and replaces "no pay box"). Michael's model is Riverflux Audio (`riverfluxaudio.com/relic`): a page on its own site whose Download button goes to a free Gumroad listing.
- `agent-os/product/roadmap.md` "Later": a plugins page on the Noise Meld website (a job for the website repo).
- `summary.md` Open questions, for phase 6: the Mac scanner helper must be signed with `com.apple.security.cs.disable-library-validation`, or once notarized it can load no one else's plugins.

### 1. Mockup (first, per AGENTS.md)
- `design/mockup/kit.js` `picker()`: the skipped line. Rebuild with `design/mockup/build.py`.

### 2. Scanner helper
- New `tools/scanner/Scanner.cpp`: a console app linked to `juce_audio_processors_headless` (`addHeadlessDefaultFormatsToManager`), with a message loop. One plugin per launch: it scans "format + id" (an AUv3 off the main thread while the loop runs) and writes `PluginDescription` XML to a result file named on its command line. A crash handler exits at once; on Windows, `SetErrorMode` stops crash dialogs.
- Placed in each bundle: `Contents/Helpers` on the Mac (VST3, AU, CLAP, standalone), beside the binary in the VST3 bundle and LV2 folder elsewhere. Found from `File::currentExecutableFile` (the plugin's own file on all three systems); single-file CLAP on Windows and Linux falls back to the VST3 bundle in the standard folders. Under Rosetta it is started with `arch -x86_64`.
- New `src/host/PluginList.*`: JUCE's `KnownPluginList` and `PluginDirectoryScanner` with a `CustomScanner` that runs the helper through `juce::ChildProcess`, up to 4 at once, waits 30 s, then kills it. A crash or a timeout returns false, so JUCE blacklists that file. A missing helper, a failed launch or a cancel returns true (no blacklist). List in `Noise Meld/Split Mix plugins.xml` beside the settings file, under a cross-process lock. "Used lately" per slot in `LocalSettings`. Tests use a temporary list.
- `CMakeLists.txt`: `PLUGINHOST_VST3 TRUE` and `PLUGINHOST_AU TRUE` in `juce_add_plugin` (and the same for `SplitMixUiTests`); the `SplitMixScanner` target; post-build copies. `.github/workflows/build.yml`: add `tools/scanner/**` to both path filters.

### 3. Engine (still no JUCE plugin code in `src/engine/`)
- New `src/engine/External.h`: the interface the engine calls on the audio thread for a slot that holds a user plugin.
- `EngineParams`: `ampSource`, `roomSource` (built in, plugin, file, nothing).
- `Engine`: delay lines for 1 s per slot, sized at prepare; the two clean taps, the Amp layer's wait, dry, the delayed Drive; the dip on a change. Prepare skips rebuilding the amp voices when the sample rate is unchanged (CLAP restarts the plugin on every delay change).
- `AmpStage`: a user capture voice (two `nam::DSP`, its own resampler) handed over through a two-way mailbox, so the old one is deleted off the audio thread; the cab file as Cab choice 4; the user plugin in place of the capture (Filter low cut, Drive, plugin, Tone, Cab, Filter high cut).
- `RoomStage`: a room file as the room's response (Size works; its ring time measured on load); a user plugin in place of the convolution (Distance, plugin, Tone, Filter).
- New `src/engine/UserSounds.*`: reading and checking user files, and the level measurement taken out of `BuiltInSounds.cpp` (`measureLevel`, `calibrate`) with delay, rate and cab as arguments.
- Level match: the amp's curve from the built-in voice, the user capture, the measured plugin, or a flat curve.

### 4. Plugin side
- New `src/host/HostedSlot.*`: one slot's plugin.
  - Creates the instance on the message thread: at once for most formats, posted for an AUv3 or when called from another thread.
  - Before prepare: only the main buses, stereo or else mono, prepared at 1024 samples, its buffer sized for the larger of its inputs and outputs, its MIDI buffer reserved.
  - Hands it to the audio thread with a pointer swap and an "in use" mark (sequentially consistent atomics, no lock). Old instances go on a list that a timer deletes once the audio thread has let go. A live instance is never prepared, released or reset: for a reload or a delay change it is swapped out, prepared again and swapped back.
  - Gives the plugin a play head from a per-block copy of the DAW's, plus the chunk's offset. Passes on offline rendering.
  - Keeps a copy of the plugin's saved state, made on the message thread. A save from another thread, or during a load, uses that copy.
  - Knob links: the plugin's own change callbacks only write atomics; a timer moves the DAW knob with a gesture. On the audio thread a DAW knob change sets the plugin's parameter (VST3 through JUCE; AU through `AudioUnitSetParameter`).
  - The measuring copy for the amp slot.
- `SplitMixProcessor`: two slots; the slots, links and files in the saved state (`stateVersion` 3: XML plus gzip'd file parts); `setStateInformation` loads slots on the message thread or posts there; the delay timer; an older project loads with built-in slots. No new DAW parameters.
- New `src/host/PluginWindow.*`: the plugin's own window.

### 5. Screen
- `src/ui/Screen.cpp` units: the seven panel states, the top line (maker and delay, "From a file", "Not installed", "It did not load"), Open plugin, arrows only for built in, Size "In plugin", Cab off on a user amp plugin with its message, and Cab back on return.
- `src/ui/Sheets.cpp`: the Change list's three tabs (search, used lately, all plugins, the scan with progress, the skipped line, Look for plugins again, Knobs for the DAW, Remove); the file tab (native file chooser); the cab sheet with the user's cab file; the knobs sheet; the knobs group in Settings.
- New search box widget (drawn by us, with its own caret). On the Mac, while it is in use, a key monitor takes key presses meant for our window only and feeds them to the box; Command shortcuts pass, except paste and select all. It is removed when the list closes, on a tap elsewhere, and when the window closes. Tried first in Bitwig, CLAP and VST3.
- Fault 15: a touch that lands while a list still glides only stops it.
- Help texts from `H` in `kit.js` for every new control (`src/ui/Help.cpp`).

### 6. Tests
- Test plugins, built only with the tests and never shipped: "Split Mix Test Delay" (JUCE; a known delay, a gain control, a reload), and two tiny hand-written VST3 modules with no JUCE and no `moduleinfo.json`, one that crashes and one that hangs when loaded (JUCE would otherwise read the manifest and never load them).
- New `tests/HostTests.cpp`: scan a folder with all three (crash and hang skipped and remembered, the test stays up, a short timeout); load the delay plugin into a processor; timing with a click; a delay change; save and restore its state, a knob link both ways; a missing plugin's state survives a save; a file part survives a save.
- `tests/EngineTests.cpp`: the two clean taps and the Amp wait with an external processor, user capture, room file, cab file, refused capture types, no memory taken while sound plays.
- `tests/UiTests.cpp`: panel states, the Change list tabs, search, knobs sheet, fault 15.
- `ctest` still guards the parameter list unchanged.

### 7. Docs
- `agent-os/product/tech-stack.md` (hosting, scanner, delays, state format, the measurement), `THIRD_PARTY.md` if a part is added, the phase log, `summary.md`.

## Verification

- `ctest --test-dir build`: parameter list, engine, screen, host.
- pluginval 1.0.4 at strictness 10 on the VST3 and AU, and `auval -v aumf Spmx Nmld`.
- Mac mini, Bitwig (CLAP and VST3) with the `bitwig-control` skill, Michael watching: Showtime in Amp, Crystalline in Room, save, close, reopen, same sound; link a knob to Showtime's gain and automate it; Drive moves stay matched; a .nam file from the web in Amp; the crash test plugin skipped with Bitwig still up (installed for the test, removed after). The search box takes typing in the CLAP and VST3, and the space bar works in Bitwig after the list closes. A short check in Reaper (VST3 and AU).
- GitHub Actions green on Mac, Windows and Linux.
- Then `log.md`, a separate reviewer agent with `juce-review` writes `review.md`, fixes, and stop for Michael's go.
