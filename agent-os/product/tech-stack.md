# Tech stack

Decided on 2026-12-01, before any code. Phase 1 pinned the versions on the same day. A line marked "candidate" is a first choice, not a decision: the phase that needs it confirms it and updates this file.

## Core

| Piece | Choice | Why |
|---|---|---|
| Language | C++20 | What JUCE and the amp engine are written in. |
| Framework | JUCE 9.0.6, under AGPLv3, a git submodule in `libs/JUCE` | The only framework that loads other plugins on Mac, Windows and Linux. The open source license costs nothing. |
| Build | CMake 3.22 or newer, with Ninja on Mac and Linux | JUCE's own build system, and it works on all three systems. |
| Formats made | VST3, AU (Mac only), CLAP, LV2 (Linux only), and a standalone app | CLAP comes through clap-juce-extensions, pinned to commit `3837f4a6ed` in `libs/clap-juce-extensions`, because JUCE 9.0.6 still cannot make CLAP by itself. JUCE makes LV2 and the standalone app from the same code. |
| Mac | Apple silicon and Intel in one file, macOS 11 or newer | |
| Channels | Mono in with mono out, mono in with stereo out, stereo in with stereo out | So it loads on a mono track and on a stereo track. |
| Code license | AGPLv3 | Chosen by Michael on 2026-12-01. A paid, closed version later needs a JUCE license. |

## Sound

| Piece | Choice | Why |
|---|---|---|
| Built-in amp | Neural Amp Modeler Core (MIT), with Eigen, pinned at `d3189ed` in `libs/NeuralAmpModelerCore`, built with `NAM_SAMPLE_FLOAT`, `maxAmpBlock = 256` | Plays amp captures (`.nam` files). Only the active built-in voice (2 mono models) lives in RAM; switching voice loads the replacement off-thread via `IrWorker` and swaps through `SwapBox` on a 15 ms dip-to-zero, keeping RSS around 85 MB. Precomputed trim, silence offset, and level curves live in `BuiltInSounds.cpp` (`SplitMixRender --dump-curves` regenerates them). A 5 Hz 1st-order DC blocker removes capture DC offset. Use plain WaveNet or LSTM captures: NAM's ConvNet and Slimmable models take memory or a lock on every block (NAM issues #350, #349). |
| Amp rate conversion | Custom Kaiser-windowed linear-phase polyphase sinc resampler (`src/engine/SincResampler.h`, `beta = 9.2`, 256 phases, cutoff `0.91 * min(1, outRate/inRate)`) | Captures run at 48 kHz. At 48 kHz there is no delay; at 44.1 kHz it is 39 samples, at 96 kHz 75. Over 100 dB ultrasonic rejection and 0.000 to 0.001 sample parallel alignment error across 44.1 to 192 kHz. |
| Built-in room | `juce::dsp::Convolution`, zero latency, `Normalise::no` with 48 kHz reference energy normalization in `RoomStage::shapeRoom()` | Plays a recording of a room (an impulse response). Size shortens how long it rings by reshaping the response's decay (100% is the full recording); Stretch (phase 5, 50% to 200% on a log2 scale, capped at 12 s output) plays the recording slower or faster by scaling its source sample rate. Custom pre-normalization keeps room level identical across 44.1, 48, 88.2, and 96 kHz host rates and all Stretch values. |
| Cabinet | `juce::dsp::Convolution`, zero latency, after the amp and its Tone | The same engine as the room. Off is the convolution's own 50 ms crossfade to dry. |
| New impulse responses | Built on a worker thread, handed to the audio thread through a one-slot mailbox (`dsp::IrMailbox`), loaded there with `loadImpulseResponse (AudioBuffer&&)` | JUCE's convolution must be loaded from the thread that processes it; a load from the message thread is a data race. |
| Stereo amp | Two copies of the amp, one per side | A neural amp works in mono. Stereo uses twice the computer power, so the user chooses it. |
| Filter (phase 3b) | One knob per panel, like a DJ filter, mapped in `src/engine/FilterMap.h`: the middle (within 4 of 0, on −100 to +100) is flat, up is a low cut from 20 to 500 Hz, down a high cut from 20 kHz to 1 kHz, both on a log scale. Each half is a `dsp::CutFilter`: a 12 dB per octave state variable filter, Q 0.707, its corner gliding in 50 ms, mixed in and out over 30 ms so the middle is truly flat. Amp: the low cut before Drive, the high cut after Cab. Room: both after its Tone. | The low cut keeps the amp tight and leaves the low end to Clean; the high cut tames the fizz the amp makes. Phase 1's "Amp low cut" became "Amp filter" before any release (the one exception to the parameter rule). |
| Bypass | The dry sound, delayed by the plugin's own delay, with a short fade | So bypass stays in time and never clicks. |
| Tone controls | A tilt: a low shelf and a high shelf around 800 Hz, ±6 dB at the ends, one after the amp and one after the room | One control that goes from darker to brighter. |
| Pan and Width | Width scales the side signal (mid and side), then an equal-power balance pan: unity on both sides at the centre | A mono amp has no side signal, so Width does nothing to it, as the design says. |
| Extra outputs | Three optional stereo buses, Clean, Amp and Room, off by default. Each carries exactly what its layer adds to the main mix (Michael's choice, 2026-12-01) | In AU all buses are always on (JUCE), in CLAP all ports are always stereo; both are fine. |
| Plugins loaded in the slots | VST3 on every system, AU on the Mac, through JUCE's hosting classes. Effects only: instruments, MIDI-only plugins and Split Mix itself are left out. | CLAP and LV2 hosting are out of version 1. |
| Plugin scan | In a separate process. See "Hosting the user's plugins" below. | A plugin that crashes while it is scanned must not take the DAW down. |
| User files (phase 4) | Amp captures (`.nam`, WaveNet, LSTM and Linear only), room recordings (WAV or AIFF, up to 12 s) and cab files (WAV or AIFF, up to 1 s, level matched to the built-in 2x12). Read in `src/engine/UserSounds.*`. A copy of each file is saved inside the project. | Michael's choice, 2026-12-02: a project still plays on another computer. |

Sound rules that the code must keep:

- The audio callback never waits: no memory allocation, no locks, no files, no network, no logging.
- The clean path is delayed to match the amp path, and the total delay is reported to the DAW. Both update when a loaded plugin changes its delay. Up to 1 s per slot (`Engine::maxSlotDelaySeconds`). Clean has two taps: the amp's delay for the room's feed, the amp's plus the room's for the Clean layer. The Amp layer waits for the room. Bypass's dry sound and the Drive value used for the amp's curve wait too. A change of delay dips the sound for about 30 ms.
- The built-in amp and room add no delay at 48 kHz. At other rates the amp's rate conversion adds a small, reported delay.
- Input trims the sound before the split. Drive changes only the level into the amp.
- The room is fed from the amp before the Amp bar (pre-fader).
- Every level change is ramped over about 30 ms, so a tap on a bar never clicks. The same goes for Flip, Bypass, and a jump between A and B.
- Level match must not pump. While nothing changes it measures slowly (3 s). After a change it cannot calculate it catches up in about half a second of sound. It holds its gain while no sound comes in, and ignores Mute and Solo.
- **How Level match measures (phase 2):** it K-weights (a high shelf and a high-pass, as in ITU-R BS.1770) the trimmed input and each layer after Flip, Width and Pan, before its bar. It keeps slow averages (3 s) of the input's power, each layer's power, and the cross-power of each pair of layers, and predicts the mix's power from those and the bars, sample by sample, with the bars' own 30 ms ramps. So a bar move is matched at once (within 0.2 dB), and correlated layers (clean and amp) are counted right. The amp is measured per unit of its expected gain: at start-up each voice's level curve and its correlation with the clean sound are measured with noise, through the K-weighting and the default cabinet (`BuiltInSounds::calibrate`). Each sample, the expected gain for the current Drive (with Drive's own ramp) and the amp's own input level (5 s average; a mono amp hears both sides halved) comes from that curve. The room hears the amp, so it gets the same expected gain, eased over 0.1 s. So a Drive move is matched at once, squeezing included, and the slow average only corrects what the curve gets wrong. Other changes inside a layer cannot be calculated, and get a catch-up (next point). The gain is the square root of input power over mix power, limited to +24 dB of boost and 40 dB of cut. Tried and rejected: a 0.25 s average (pumped 7 dB with stop-start hits) and passing Drive on as a plain gain (a crunchy amp at Drive +24 then dropped 10 dB). Code: `src/engine/LevelMatch.*`, `Engine::processChunk`. Tests: `tests/EngineTests.cpp`.
- **How Level match catches up (2026-12-04):** Michael heard that it "seems to take a long time of hearing the sound before it adapts to changes": with only the 3 s averages, a change it cannot calculate needed 4 to 8 s of sound. Now the engine tells Level match about each such change (`LevelMatch::soundChanged`). The list is `Engine::Unpredicted`: Tone, Cab, both Filters, Size, Stretch, Pan, Width, Flip, the amp and room choices, a panel on or off, what the room hears, a new response or capture arriving from the background worker (`getSwapCount` in the amp and room stages), Drive on an amp with no level curve, and `EngineParams::soundStamp`. The processor makes `soundStamp` from what the engine cannot see (`readParams`): a slot change, A or B, a setting inside the user's plugin, a DAW knob that turns one (`HostedSlot::getSoundChangeCount`). At a change Level match keeps the numbers it has, measures the new sound from nothing as an even average (the time it averages over grows with the sound heard, up to the usual 3 s), and lets the kept numbers leave with a 0.25 s time constant. So the level is within 1 dB after 0.2 to 0.5 s for the tiles, and after about 1 s for a 12 dB change. Sound, not time, drives it: a change made in silence is caught up with when the sound returns. Changes that never rest (an LFO on a Filter) are chased for 4 s only; then they count as a part of the sound, and Level match catches up once when they have rested for 1 s. The gain glides to each chunk's new numbers over that chunk, so it has no step at a chunk's start. The price: for about a second after a change, with stop-start hits in a pushed amp, the gain can move up to about 4 dB (1.5 dB with no change), also when the change did nothing to the level. Tried and rejected: all averages at 0.3 s for one second after a change (it moved 5 dB there and was slower to be right). `SplitMixEngineTests --level-match` runs only the Level match tests, to try its numbers; `tests/HostTests.cpp` (`testLevelMatchIsTold`) checks that the processor tells the engine.
- Amp captures are made at one sample rate. Convert when the DAW runs at another.

## Building the sound engine

- The engine (`src/engine/`) has no JUCE plugin code in it, so the tests and the renderer build it on its own.
- NAM's model types register themselves from static objects. In the plugin, JUCE puts the code into a static library, and the linker dropped those files: the plugin crashed with "No config parser registered for architecture: WaveNet" while the tests worked. `BuiltInSounds.cpp` now registers WaveNet, LSTM and Linear by hand when they are missing. Run pluginval on the plugin itself, not only the tests, after any change to how NAM is built.
- The test sounds are made by `tools/test-sounds/` and listed in `design/content-permissions.md`.

## Hosting the user's plugins (phase 4)

The code is in `src/host/`. Tests: `tests/HostTests.cpp`, with three test plugins in `tests/plugins/` that are built only for the tests and never shipped.

| Piece | Choice | Why |
|---|---|---|
| The scanner helper | `tools/scanner/`, a small console app (`SplitMixScanner`) that checks one plugin per launch and writes what it found to a result file with a unique name. It sits in every bundle: `Contents/Helpers` on the Mac, beside the plugin's binary elsewhere. On the Mac it has an Info.plist with `LSUIElement`, so it shows no Dock icon, and the build signs it ad hoc, then the bundle again. Under Rosetta it runs through `/usr/bin/arch -x86_64`. | A crash or a hang kills only the helper. |
| The scan | `PluginList` runs up to 4 helpers at once. A check gets 30 s, then the helper is killed. A crash gets one retry (a busy system can fail once). A crash or a time-out marks the file as skipped. A missing helper skips nothing and says why. One scan at a time on the computer (an InterProcessLock). The list is `Noise Meld/Split Mix plugins.xml` in the user's settings folder. | First real scan, 2026-12-02: a shared result file made 10 good plugins look like crashes. Each check now has its own file. |
| When it scans | Never when the window opens. The first time the user opens "Your plugins", then only new or changed files. "Look for plugins again" checks the skipped ones once more. | pluginval opens the window many times. |
| Handing a plugin to the audio thread | `HostedSlot` makes the instance on the message thread and prepares it before use. The audio thread finds it through an atomic pointer and marks it "in use"; a timer deletes an old one only after the audio thread lets go. A playing instance is never prepared or released: for a reload or a delay change it is swapped out, prepared, and swapped back. | No lock and no delete on the audio thread. |
| Drive compensation for an amp plugin | A second copy, made on the message thread and run on a worker thread, measures the plugin's level curve (as `measureCurve` does for the built-in voices). It measures again 1.5 s after the plugin's own controls stop moving. If no copy can be made, or it takes over 10 s, the plugin is remembered as "not measured"; a Drive move is then a change Level match cannot calculate, and it catches up as for a Tone move (about half a second). | Michael's choice, 2026-12-02: "what is best for the mixer". |
| Knob links | Eight DAW knobs per slot ("Amp knob 1" and so on, phase 1 ids). A link is made by moving a control in the plugin. DAW to plugin on the audio thread (VST3 through JUCE, AU through `AudioUnitSetParameter`). Plugin to DAW through atomics and a timer, with a gesture. A change goes the other way only when it is bigger than 0.0015, so the two never fight. | So the DAW can automate the user's plugin. |
| Saved state | Version 5 (phase 5b): `SMX1`, then XML (`heard="A\|B"`, `presetName`, `presetEdited`, `sameAmpUnlinked`/`sameRoomUnlinked`, optional `<SIDE>` for the unheard side), then deduplicated binary parts (the files, gzip'd, and each plugin's state). Version 4 projects with `heard="B"` initialize `ab_morph` to 100%, others to 0%; version 3 and older load as Side A only; pre-phase-4 loads with built-in slots. A missing plugin keeps its saved state, so saving again loses nothing. | |
| Load pedal | `Noise Meld/Split Mix loading.txt` names a plugin while it loads from a project. If the DAW crashed during that load, the plugin opens as "It did not load" next time. | So one bad plugin does not crash every reopen. |
| Custom plugin folders (phase 5) | `<FOLDERS>` in `Split Mix plugins.xml` (`PluginList::addUserFolder` / `removeUserFolder`). Appended to default VST3 scan folders (preserving `Options::vst3Folders` test isolation); removing a folder prunes cached plugins unique to it. | Lets users keep VST3 plugins in custom paths. |
| Search box on the Mac | While the box is in use, an NSEvent local monitor (`src/ui/KeyMonitor_mac.mm`) takes the keys meant for our window and feeds them to the box. Command shortcuts pass, except paste and select all. | `EDITOR_WANTS_KEYBOARD_FOCUS` is `FALSE`, so the VST3 and CLAP windows refuse keys. Checked in Bitwig CLAP, 2026-12-02. |
| Signing note for phase 6 | The helper needs `com.apple.security.cs.disable-library-validation` when it is notarized, or it can load no one else's plugins. | |

## Presets, undo, A and B, and MIDI (phase 5)

| Piece | Choice | Why |
|---|---|---|
| A and B morph (phase 5b) | DAW parameter `"A/B morph"` (`ab_morph`, version hint 4, 0% to 100%, MIDI learnable) with two fixed-lifetime `Side` structs (`sides[0..1]`), lock-free `AtomicParams` per side, and dual-slot stages in `Engine` (`amp[2]`, `roomStage[2]`, `ampPad[2]`, `roomPad[2]`). Continuous parameters blend directly (Stretch in log2 space); switches cross over at 50% through existing 30 ms smoothers. Identical non-plugin slots share stage 0 (zero extra RAM/CPU, zero +3 dB bump); identical hosted plugins with matching unlinked state crossfade linearly while linked DAW knobs slide smoothly without echoing back to APVTS; different amps/rooms crossfade at equal power (`cos`/`sin`) after per-side latency padding and only run Side B while `0 < morph <= 1`. Side B copies lazily on first tap or first morph move. | Automating `ab_morph` never writes back to the other 52 DAW parameters, never shifts latency or timing, and costs zero extra CPU at 0% or 100%. |
| Undo and redo | `src/History.*`, 60 steps per side. Message-thread gesture listener (`audioProcessorParameterChanged` sets only an atomic for preset Edited), 500 ms single-control coalescing, nestable `beginGroup`/`endGroup`, full slot + plugin state snapshots. Ignores Bypass, extra outputs, MIDI links, settings and plugin-window knob moves. | Audio-thread automation stays lock-free and never pollutes Split Mix's undo history. |
| Presets | `src/Presets.*`, `src/Session.h`. SMX1 payload with `<SplitMixPreset presetVersion="1">` (A and B, no Bypass or extra outputs). Full XML/range/decimal-comma validation before mutating state. Cross-platform name validation, atomic temp write + byte-count check + single rename, safe rename, platform Trash (Windows `IFileOperation` recycle-only sink) + clickable Delete undo toast. Stored in `~/Library/Audio/Presets/Noise Meld/Split Mix` (Mac) or `Documents/Noise Meld/Split Mix/Presets` (Windows/Linux). 10 built-in presets; in-memory edited snapshots kept when stepping away and back. | Prevents half-written files, silent permanent deletion or corrupt preset loads from breaking the live sound. |
| MIDI learn | `src/Midi.*`. Shared `MidiMap` (`SharedResourcePointer`, `Noise Meld/Split Mix MIDI.xml` under `InterProcessLock`, 1 s mtime poll, lock-free `16 x 128` atomic tables) plus per-instance `MidiRouter` (zero locks/allocations in `processBlock`, audio-thread rising-edge press counter so fast presses under 33 ms never drop, 300 ms gesture rest, 5 s Learn hint). Continuous controls learn CC 0 to 119 only; Mute, Solo and Cab learn CC rising edge or Note-On vel > 0. | Track 1's MIDI never drives Track 2's Split Mix; synth notes on the track never hijack Learn on knobs or faders. |
| Room Stretch | DAW parameter `"Room stretch"` (`room_stretch`, version hint 3, 50% to 200% log2, 100% center) replaces the Room panel's Tone tile while `"Room tone"` stays a DAW parameter. | Lets users stretch or shrink room recordings without breaking saved automation for Room tone. |
| About and Licenses | `src/ui/Links.h` and `src/ui/Licenses.*`. `SplitMixUiTests` reads `THIRD_PARTY.md` (`SPLIT_MIX_THIRD_PARTY`) and checks every shipped part appears in the Licenses sheet. | Keeps the in-app license list in sync with `THIRD_PARTY.md`. |

## Identity

These never change. Saved projects in every DAW find Split Mix by them.

| What | Value |
|---|---|
| Bundle id and CLAP id | `com.noisemeld.splitmix` |
| Manufacturer code, plugin code | `Nmld`, `Spmx` |
| AU type | `aumf`, a music effect, because Split Mix takes MIDI for MIDI learn |
| LV2 URI | `https://noisemeld.com/plugins/split-mix` |
| CLAP parameter values | `CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE` (discrete steps for booleans and choices, normalized 0 to 1 for continuous params) | Gives CLAP hosts like Bitwig discrete choice/toggle stepping while keeping continuous ranges smooth. Choice lists (`amp_cab`, `amp_model`, `room_model`) are padded to 16 slots before 1.0 so adding future sounds never shifts VST3/CLAP steps. |

## Parameters

- The ids, names, ranges and order are in `src/Parameters.cpp`. The rules are at the top of `src/Parameters.h`.
- A new parameter goes at the end and gets a version hint higher than every earlier one. Logic finds AU parameters by their place in a list sorted by version hint.
- `getNumPrograms()` stays 1. With more, the VST3 adds a "Program" parameter. Presets are Split Mix's own files.

## Screen

Confirmed in phase 3 (2026-12-02). The code is in `src/ui/`.

| Piece | Choice | Why |
|---|---|---|
| Drawing | JUCE components with vector drawing. `Screen` lays every part out once on the mockup's 960 by 736 grid (628 until phase 3b), with places measured in the mockup. Both styles share the one layout. | The mockup's icons are simple paths that redraw from a value. `Icons.cpp` holds the same math in C++. |
| Styles (phase 3b) | A theme is a palette (`Theme.cpp`): light or dark, times Screen (the default) or Soft. The five `box::` functions in `Shadows.cpp`, plus `box::panel` and `box::darkScreen`, draw every surface by the palette's style; the parts never ask which style is on. The Mix panel is a dark screen in the Screen style, and its parts use `mixScreenPalette()` (`Widget::onMixScreen`). The style is a setting on this computer. | Another look later is a palette and a branch in the box functions, not a change to the parts. |
| Soft shadows | Each shadow is blurred once into an image, for its size, its colors and the screen's pixel scale, and reused (`Shadows.cpp`). The image is kept in the system's own image type, so it is not copied on every draw. Fills, icons and text are drawn on top as plain shapes. | Blurred shadows are slow, and JUCE has no inner shadow of its own. Measured in phase 3 on the Mac: a full redraw of 1920 by 1256 pixels takes 8 ms with the saved images and 88 ms without them. |
| Shadow room | A part's bounds are bigger than the shape the user sees, and every part is a direct child of `Screen`. | A raised tile's shadow falls up to 30 points outside the tile. A parent would cut it off. |
| Fonts | Outfit (300, 400, 500, 600) and Unbounded Light, bundled as TTF | Both have the SIL Open Font License. |
| Scaling | One layout at 960 by 736. The window applies one scale transform, from 75% to 200%. Only the sizes that fit on the screen are offered. | Matches the mockup, and gives big targets on a touch screen. Text and icons stay sharp at every size, because they are drawn as shapes. |
| Touch | On Windows the window asks for real touch input (`usesWindowsMultiTouch`, and the same call on the standalone and CLAP windows). Each finger on the mix bars has its own state. A control inside a list that scrolled under the finger does not count the release as a tap. | JUCE 9 leaves touch off on Windows by default. Windows then turns a long touch into a right click, which would open a sheet from a bar's track. |
| Values | The screen polls the parameters 30 times a second (`Screen::tick`) and redraws what changed. A drag sets its parameter through the DAW, as one gesture. | It follows automation, a loaded project and the DAW's own panel with no listener on the audio thread. |
| Keyboard focus | A click never gives a control the keyboard. When the window gets the keyboard, the screen itself takes it and uses no key, so the space bar goes on to the DAW. The Tab key then steps into the controls, and stays inside an open sheet. `EDITOR_WANTS_KEYBOARD_FOCUS` stays `FALSE`. | A plugin that takes focus on a click can swallow the DAW's space bar. With that setting, JUCE makes the VST3 and CLAP windows on the Mac refuse the keyboard altogether: the DAW keeps every key there, and Tab and the arrow keys do nothing. They can work in the AU, in the standalone app, and on Windows and Linux. Seen working in the standalone app on the Mac (2026-12-02). Not yet tried in a DAW. |
| Settings on this computer | Theme, style and window size, in `Noise Meld/Split Mix.settings` in the user's settings folder (`LocalSettings`) | They are the same in every project, so they are not saved with the DAW project. |
| Extra output switches | Three on and off values saved with the project, not DAW parameters. An output plays when the DAW shows it and its switch is on. | Michael's choice, 2026-12-02. In AU and CLAP the outputs are always there, so the switch is the only way to turn one off. |
| Meters | The engine keeps the loudest sample of each channel in four atomics. The screen takes them 30 times a second. Green, yellow from −12 dB, red from −3 dB; a peak line holds 1.4 s, then falls 30 dB a second. Since 2026-12-04 the In and Out bars draw their meters inside the track: `Fader` draws, `Meter` keeps the levels and the number under the name (`src/ui/Widgets.*`). In the Screen style the lit part is clipped to rows with a path, so the gaps show what is behind. | Nothing on the audio thread waits. |
| Bars and display (phase 3b) | The engine keeps the loudest sample of each layer as it is heard in the mix (after its bar, Mute, Solo, Level match and Output; none while bypassed), left and right, in six more atomics, for the mix bars' meters (2026-12-04; before that one value per layer, before its bar). All five bars draw their meter and handle with the same two functions, `drawBarMeter` and `drawBarHandle` in `src/ui/Widgets.cpp`, from a `MeterLevels`. The engine also writes the newest samples of Clean, Amp and Room as heard and of the output, in mono, into a ring of 4 × 8192 relaxed atomic floats on the heap. The screen reads 2048 of them 30 times a second for the scope (starting where the output rises through zero) and keeps 8 s of each layer's RMS for the blend. | No lock and no allocation on the audio thread. A sample the screen catches while it is written shows as at most one pixel. |

## Building and checking

| Piece | Choice | Why |
|---|---|---|
| Automatic builds | GitHub Actions, on Mac, Windows and Linux, all with Ninja. ccache on Mac and Linux, sccache on Windows (with the Visual C++ tools set up by `ilammy/msvc-dev-cmd`). | Every change is built on all three. Phase 3b moved Windows off the Visual Studio generator, which took 42 minutes to build with no cache. |
| Plugin check | pluginval 1.0.4 at strictness 5 on every build (VST3, and the AU on the Mac), `auval` for the AU, clap-validator 0.4.1 for the CLAP on Linux | Free tools that load a plugin the way a strict DAW does. Locally, the phase 1 build also passed pluginval at strictness 10. |
| Parameter guard | `tests/ParameterListTest.cpp`, run by `ctest` on every build | It compares the parameter list, and the order Logic sees for the AU, with `tests/*.golden.txt`. Saved automation depends on both. |
| Screen test | `tests/UiTests.cpp`, run by `ctest` on every build | It builds the screen with no window and sends it touches: the mix bar rules, every control, the sheets and Help mode. With `--shots <folder>` it saves pictures of the screen, and with `--cost` it times the drawing. |
| Host test | `tests/HostTests.cpp`, run by `ctest` on every build | Scans test plugins that crash and hang, loads one with a known delay, checks timing, saving, links and user files. `SplitMixHostTests --ir-folder <folder>` reads a whole folder of impulse responses and says which ones Split Mix refuses. |
| Local checks | `scripts/check-local.sh` runs pluginval 1.0.4 at strictness 10 on the VST3 and the AU, and `auval`. Run `scripts/install-local.sh` first. | Before a phase is called done. |
| Mockup pictures | `design/mockup/shot.py` takes pictures of the mockup in headless Chrome (`--theme`, `--style`, `--state`, `--js`). `design/mockup/measure.py` prints where the mockup's parts are. | So a later agent does not work this out again. |
| App icon | `design/assets/make_icons.py` makes the standalone app's icon from the mockup's own drawing (`IC.appIcon` in `kit.js`), in headless Chrome: `resources/icons/split-mix-1024.png` (`ICON_BIG`) and `split-mix-32.png` (`ICON_SMALL`, two waves). JUCE takes the smaller picture for every size it covers, so the small drawing serves 16 and 32 pixels. JUCE makes the icon file when cmake configures: run cmake again after new pictures. The icon also goes into the VST3 and AU bundles. | The logo has one source. The plugin's own copy is `icons::logo` in `src/ui/Icons.cpp`. |
| Test machines | Mac mini M2 Pro (Bitwig, Reaper), Lenovo (Windows), Dell (Debian) | Michael's own machines. |
| Local CLI and MCP (phase 5d) | `splitmix-ctl` (`tools/ctl/Main.cpp`) talks to each running Split Mix instance over owner-only local IPC (`src/control/LocalIpc.*`, `LocalControl.*`: Unix sockets in `/tmp/splitmix-<uid>/` on Mac and Linux, local Named Pipes on Windows). Off by default behind Settings -> Local control (or `SPLIT_MIX_LOCAL_CONTROL=1`). Run `splitmix-ctl list` for CLI use or `splitmix-ctl mcp` as a stdio MCP server. | Zero network ports, zero firewall prompts, zero audio-thread work; works across multiple tracks and inside sandboxed DAW plugin hosts. |

## Installers

| System | Choice | Notes |
|---|---|---|
| Mac | Universal (`arm64` + `x86_64`) signed, notarized, and stapled `.pkg` (`packaging/macos/package.sh`) | Signed with `Developer ID Application` (inside-out: `SplitMixScanner` with `scanner.entitlements`, `splitmix-ctl`, VST3/AU/CLAP bundles, `Split Mix.app` with `standalone.entitlements`) and `Developer ID Installer` (`productsign`), notarized with `xcrun notarytool` (`--notary-profile` locally or App Store Connect API key in CI). Includes `Uninstall Split Mix.command`. |
| Windows | Inno Setup 6 x64 `.exe` (`packaging/windows/split-mix.iss`), signed through Azure Artifact Signing | Basic tier ($9.99/mo, 5,000 signings/mo, free RFC 3161 timestamping, SmartScreen verified publisher, reusable across all Noise Meld / Bensolutions LLC Windows plugins, apps, installers, DLLs, and scripts). Uses passwordless GitHub OIDC (`azure/login` + `azure/artifact-signing-action`, no `AZURE_CLIENT_SECRET`, no `environment:` key on the job). |
| Linux | Debian/Ubuntu `.deb` (`packaging/linux/build-deb.sh`) and portable `.tar.gz` (`packaging/linux/build-tarball.sh`), built in `ubuntu:22.04` (`glibc <= 2.35`) | Both include VST3, CLAP, LV2, Standalone, `splitmix-ctl`, `SplitMixScanner`, and clean uninstall (`apt remove split-mix` or `uninstall.sh`). |

Each installer comes with a way to uninstall while preserving user presets and local settings.

### The first start (2026-12-06)

- A new install opens dark, and shows one short text at the top for ten seconds: how to get help. The controls work at once. The code is `src/ui/LocalSettings.cpp` (`getTheme`, `firstStartPending`, `finishFirstStart`), `Screen::firstStartStep` (run by the screen's clock) and `firstStartHint` in `src/ui/Help.cpp`. The rule is in `design/ui-bible.md`.
- The first start is done after the text was on a window that shows for two seconds. An earlier version marked it done the moment a window showed. In the test on the Latitude that version wrote `firstStartDone`, and Michael saw nothing in Bitwig. Two causes fit, and neither is proven: Bitwig made the plugin window, threw it away and made it again, or the standalone app (opened to look at the menu icon) had the first start before Bitwig. The two-second rule covers the first cause. For the second: the first start is one time for each computer, in whatever window comes first, so in a test open the DAW first.
- An earlier version also turned Help mode on at the first start. It was dropped the same day: with Help on the controls do not move, and a new user can take that for a broken plugin.
- The settings file remembers the first start under `firstStartDone`. To see the first start again: quit the DAW and the standalone app, then delete that line from `Split Mix.settings`, or move the file away.
- `scripts/check-local.sh` runs `pluginval` with its window tests, and that can use up the first start on the Mac mini without anyone seeing it.
- To see the first start on the Latitude without touching its real settings, start the standalone app with a throwaway home folder on its screen, from the Mac: `ssh` in, set `DISPLAY` and `XAUTHORITY` from the desktop session (read them from `/proc/<pid of plasmashell>/environ`), run `HOME=/tmp/x /usr/bin/split-mix`, and take a picture with `import -window root`.

### Where Split Mix keeps its own files (2026-12-06)

- One folder for the settings, the MIDI map, the plugin list and the loading note, from one function: `splitmix::settingsFileOptions()` in `src/SettingsFolder.h`. Mac: `~/Library/Application Support/Noise Meld`. Windows: `%APPDATA%\Noise Meld`. Linux: `~/.config/Noise Meld`.
- On Linux, JUCE alone puts `folderName` straight into the home folder. The first build of 1.0.0 did that (`~/Noise Meld`); it was found on the Latitude before anything was published, so there is no code that moves old files.
- Presets are the user's own files and live elsewhere (`Presets::defaultFolder`).

### Linux menu icon (found in the install test, 2026-12-06)

- The menu icon is named `com.noisemeld.splitmix`, never `split-mix`. KDE Plasma looks for `split-mix` in its own Breeze theme first, falls back to Breeze's `split` icon (two arrows), and never reaches our picture in `hicolor`. A name with dots has no such fallback.
- The `hicolor` theme on Debian 13 has no `1024x1024` folder, so a picture there is never used. `design/assets/make_icons.py` makes nine sizes (16 to 512) in `resources/icons/linux/`, and `packaging/linux/build-deb.sh` installs them.
- To see which picture a desktop picks, on the Linux PC: `QT_QPA_PLATFORM=offscreen kiconfinder6 com.noisemeld.splitmix`.
- Bitwig's `.deb` does not install on Debian 13 until the 32-bit parts are turned on: `sudo dpkg --add-architecture i386`, then `sudo apt update`, then `sudo apt install <the .deb>`. Discover only says "Update Issue".

### Azure Artifact Signing setup notes (Phase 6)

- **Account layout:** Resource group `noisemeld-signing-rg`, Artifact Signing Account `noisemeld-signing`, region `East US` (`https://eus.codesigning.azure.net`), Basic tier ($9.99/mo).
- **Required RBAC roles (even for Subscription Owners):**
  - Assign your own user account **`Artifact Signing Identity Verifier`** on the Artifact Signing Account (Access control IAM -> Add role assignment) before `+ New identity` becomes enabled under **Identity validations**.
  - Assign the GitHub Actions OIDC Entra app service principal **`Artifact Signing Certificate Profile Signer`** on the Artifact Signing Account so CI can sign without passwords.
- **Identity validation (organization, Public Trust), as it went on 2026-12-06:**
  - The request goes to **In Progress**, then **Action Required**: the person named in the request passes a Verified ID check with the Microsoft Authenticator app.
  - Microsoft then emails "Request for additional documents". It wants one paper that ties the company to its domains: an assignment letter, a Whois record, a domain invoice, or a website page. There are 3 upload tries. Each file is a `.pdf` or `.docx` under 5 MB, and each paper must be less than 12 months old.
  - The registrar invoices name the person, not the company, so they are not enough alone. We uploaded one PDF under the document type "Assignment letter from an authorized representative of the organization": a signed letter from the company's President, then the two registrar invoices, then the newest state annual report, which shows the same person and address.
  - About 10 minutes after the upload, Microsoft Vetting Services (`maccount@microsoft.com`) emailed "Action needed: Verify your email account with Microsoft" to the primary email of the request. Michael clicked **Verify email address** (the link lasts 7 days).
  - Result: passed. Microsoft emailed "Artifact Signing identity validation status" (Validation Pass) about 35 minutes after the upload and 25 minutes after the email check, all on 2026-12-06. The portal then shows **Completed**.
  - Next in the portal: **Certificate profiles**, **+ Create**, **Public Trust**, name `noisemeld-public`, pick the validated identity. The secret `AZURE_SIGNING_PROFILE` holds that name.
  - To make such a PDF again: write the letter as HTML, print it with `"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --no-pdf-header-footer --print-to-pdf=letter.pdf file:///path/letter.html`, join the papers with `pdfunite`, and sign page 1 in Preview. Keep the letter and the company papers out of this repo: they hold a home address.
- **First signed run:** release run `47677992962` (2026-12-06) signed the six Windows program files and the installer. The certificate from Azure lasts 3 days, which is normal: the timestamp keeps the signature good. To see the signer's name from the Mac, run `python3 packaging/windows/show-signer.py <file.exe>`; it must show `Bensolutions LLC`.
- **Secrets (never in files):**
  - Windows CI (GitHub Actions secrets): `AZURE_CLIENT_ID`, `AZURE_TENANT_ID`, `AZURE_SUBSCRIPTION_ID`, `AZURE_SIGNING_ENDPOINT`, `AZURE_SIGNING_ACCOUNT`, `AZURE_SIGNING_PROFILE`.
  - macOS CI (GitHub Actions secrets): `APPLE_DEVELOPER_ID_APPLICATION_CERT_BASE64`, `APPLE_DEVELOPER_ID_APPLICATION_CERT_PASSWORD`, `APPLE_DEVELOPER_ID_INSTALLER_CERT_BASE64`, `APPLE_DEVELOPER_ID_INSTALLER_CERT_PASSWORD`, `APPLE_NOTARY_KEY_BASE64`, `APPLE_NOTARY_KEY_ID`, `APPLE_NOTARY_ISSUER_ID`. Locally on the Mac mini, use the login keychain certs plus `--notary-profile`.

Signing is set up in phase 6. The repo goes public once the Mac and Windows installers are signed and the plugin works.
