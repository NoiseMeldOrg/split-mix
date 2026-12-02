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
| Built-in amp | Neural Amp Modeler Core (MIT), with Eigen, pinned at `d3189ed` in `libs/NeuralAmpModelerCore`, built with `NAM_SAMPLE_FLOAT` | Plays amp captures (`.nam` files). Open source, and the same files work in many other tools. Every built-in voice is loaded and warmed up in `prepareToPlay`, on both channels, so a voice change never loads anything while sound plays. Use plain WaveNet or LSTM captures: NAM's ConvNet and Slimmable models take memory or a lock on every block (NAM issues #350, #349). |
| Amp rate conversion | AudioDSPTools' ResamplingContainer (Lanczos, A = 12) around the capture | Captures run at 48 kHz. At 48 kHz there is no delay; at 44.1 kHz it is 27 samples, at 96 kHz 42. The delay is reported and the clean sound waits (Michael's choice, 2026-12-01). |
| Built-in room | `juce::dsp::Convolution`, zero latency | Plays a recording of a room (an impulse response). Size shortens how long it rings by reshaping the response's decay (100% is the full recording); the level is kept with JUCE's normalising. |
| Cabinet | `juce::dsp::Convolution`, zero latency, after the amp and its Tone | The same engine as the room. Off is the convolution's own 50 ms crossfade to dry. |
| New impulse responses | Built on a worker thread, handed to the audio thread through a one-slot mailbox (`dsp::IrMailbox`), loaded there with `loadImpulseResponse (AudioBuffer&&)` | JUCE's convolution must be loaded from the thread that processes it; a load from the message thread is a data race. |
| Stereo amp | Two copies of the amp, one per side | A neural amp works in mono. Stereo uses twice the computer power, so the user chooses it. |
| Low cut | A 12 dB per octave high-pass (`StateVariableTPTFilter`) before the amp, mixed in and out so Off is really off | It keeps the amp tight and leaves the low end to the Clean layer. |
| Bypass | The dry sound, delayed by the plugin's own delay, with a short fade | So bypass stays in time and never clicks. |
| Tone controls | A tilt: a low shelf and a high shelf around 800 Hz, ±6 dB at the ends, one after the amp and one after the room | One control that goes from darker to brighter. |
| Pan and Width | Width scales the side signal (mid and side), then an equal-power balance pan: unity on both sides at the centre | A mono amp has no side signal, so Width does nothing to it, as the design says. |
| Extra outputs | Three optional stereo buses, Clean, Amp and Room, off by default. Each carries exactly what its layer adds to the main mix (Michael's choice, 2026-12-01) | In AU all buses are always on (JUCE), in CLAP all ports are always stereo; both are fine. |
| Plugins loaded in the slots | VST3 on every system, AU on the Mac, through JUCE's hosting classes | CLAP and LV2 hosting are out of version 1. |
| Plugin scan | In a separate process | A plugin that crashes while it is scanned must not take the DAW down. |

Sound rules that the code must keep:

- The audio callback never waits: no memory allocation, no locks, no files, no network, no logging.
- The clean path is delayed to match the amp path, and the total delay is reported to the DAW. Both update when a loaded plugin changes its delay.
- The built-in amp and room add no delay at 48 kHz. At other rates the amp's rate conversion adds a small, reported delay.
- Input trims the sound before the split. Drive changes only the level into the amp.
- The room is fed from the amp before the Amp bar (pre-fader).
- Every level change is ramped over about 30 ms, so a tap on a bar never clicks. The same goes for Flip, Bypass, and a jump between A and B.
- Level match must not pump. It moves slowly, holds its gain while no sound comes in, and ignores Mute and Solo.
- **How Level match measures (phase 2):** it K-weights (a high shelf and a high-pass, as in ITU-R BS.1770) the trimmed input and each layer after Flip, Width and Pan, before its bar. It keeps slow averages (3 s) of the input's power, each layer's power, and the cross-power of each pair of layers, and predicts the mix's power from those and the bars, sample by sample, with the bars' own 30 ms ramps. So a bar move is matched at once (within 0.2 dB), and correlated layers (clean and amp) are counted right. The amp is measured per unit of its expected gain: at start-up each voice's level curve and its correlation with the clean sound are measured with noise, through the K-weighting and the default cabinet (`BuiltInSounds::calibrate`). Each sample, the expected gain for the current Drive (with Drive's own ramp) and the amp's own input level (5 s average; a mono amp hears both sides halved) comes from that curve. The room hears the amp, so it gets the same expected gain, eased over 0.1 s. So a Drive move is matched at once, squeezing included, and the slow average only corrects what the curve gets wrong. Other changes inside a layer (Tone, Cab, Size) are matched within a few seconds. The gain is the square root of input power over mix power, limited to +24 dB of boost and 40 dB of cut. Tried and rejected: a 0.25 s average (pumped 7 dB with stop-start hits) and passing Drive on as a plain gain (a crunchy amp at Drive +24 then dropped 10 dB). Code: `src/engine/LevelMatch.*`, `Engine::processChunk`. Tests: `tests/EngineTests.cpp`.
- Amp captures are made at one sample rate. Convert when the DAW runs at another.

## Building the sound engine

- The engine (`src/engine/`) has no JUCE plugin code in it, so the tests and the renderer build it on its own.
- NAM's model types register themselves from static objects. In the plugin, JUCE puts the code into a static library, and the linker dropped those files: the plugin crashed with "No config parser registered for architecture: WaveNet" while the tests worked. `BuiltInSounds.cpp` now registers WaveNet, LSTM and Linear by hand when they are missing. Run pluginval on the plugin itself, not only the tests, after any change to how NAM is built.
- The test sounds are made by `tools/test-sounds/` and listed in `design/content-permissions.md`.

## Identity

These never change. Saved projects in every DAW find Split Mix by them.

| What | Value |
|---|---|
| Bundle id and CLAP id | `com.noisemeld.splitmix` |
| Manufacturer code, plugin code | `Nmld`, `Spmx` |
| AU type | `aumf`, a music effect, because Split Mix takes MIDI for MIDI learn |
| LV2 URI | `https://noisemeld.com/plugins/split-mix` |
| CLAP parameter values | normalized 0 to 1 (clap-juce-extensions' default; "Use JUCE parameter ranges" stays off) |

## Parameters

- The ids, names, ranges and order are in `src/Parameters.cpp`. The rules are at the top of `src/Parameters.h`.
- A new parameter goes at the end and gets a version hint higher than every earlier one. Logic finds AU parameters by their place in a list sorted by version hint.
- `getNumPrograms()` stays 1. With more, the VST3 adds a "Program" parameter. Presets are Split Mix's own files.

## Screen

| Piece | Choice | Why |
|---|---|---|
| Drawing | JUCE components with vector drawing (candidate) | The mockup's icons are simple paths that redraw from a value. The same math moves to C++. |
| Soft shadows | Drawn once into images for each theme and window size, then reused (candidate) | Blurred shadows are slow when drawn on every frame, and JUCE has no inner shadow of its own. Meters, fills and icons are drawn on top as plain shapes. Phase 3 measures the cost. |
| Fonts | Outfit and Unbounded, bundled | Both have the SIL Open Font License. |
| Scaling | One layout at 960 by 628, scaled from 75% to 200%. Only the sizes that fit on the screen are offered. | Matches the mockup, and gives big targets on a touch screen. |
| Keyboard focus | Taken only when the user tabs in | A plugin that takes focus on a click can swallow the DAW's space bar. |

## Building and checking

| Piece | Choice | Why |
|---|---|---|
| Automatic builds | GitHub Actions, on Mac, Windows and Linux | Every change is built on all three. |
| Plugin check | pluginval 1.0.4 at strictness 5 on every build (VST3, and the AU on the Mac), `auval` for the AU, clap-validator 0.4.1 for the CLAP on Linux | Free tools that load a plugin the way a strict DAW does. Locally, the phase 1 build also passed pluginval at strictness 10. |
| Parameter guard | `tests/ParameterListTest.cpp`, run by `ctest` on every build | It compares the parameter list, and the order Logic sees for the AU, with `tests/*.golden.txt`. Saved automation depends on both. |
| Test machines | Mac mini M2 Pro (Bitwig, Reaper), Lenovo (Windows), Dell (Debian) | Michael's own machines. |

## Installers

| System | Choice |
|---|---|
| Mac | A signed `.pkg` that Apple has checked (notarized), for Apple silicon and Intel |
| Windows | An installer program (Inno Setup is the candidate), signed through Azure Artifact Signing |
| Linux | A `.deb` for Debian and Ubuntu, and a plain archive, both with the LV2 version |

Each installer comes with a way to uninstall.

Secrets for signing live in GitHub's secret store and in environment variables: `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`, `AZURE_TENANT_ID`, `AZURE_CLIENT_ID`, `AZURE_CLIENT_SECRET`. Never in a file.

Signing is set up in phase 6. The repo goes public once the Mac and Windows installers are signed and the plugin works.
