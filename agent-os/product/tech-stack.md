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
| Built-in amp | Neural Amp Modeler Core (MIT), with Eigen | Plays amp captures (`.nam` files). Open source, and the same files work in many other tools. |
| Built-in room | Convolution, with JUCE's own module (candidate) | Plays a recording of a real room (an impulse response, a `.wav` file). It is the closest thing to a room mic. |
| Cabinet | Convolution with short speaker recordings (candidate) | The same engine as the room, placed after the amp. It also plays the user's own cab file. |
| Stereo amp | Two copies of the amp, one per side | A neural amp works in mono. Stereo uses twice the computer power, so the user chooses it. |
| Low cut | A high-pass filter before the amp (candidate) | It keeps the amp tight and leaves the low end to the Clean layer. |
| Bypass | The dry sound, delayed by the plugin's own delay, with a short fade | So bypass stays in time and never clicks. |
| Tone controls | A simple tilt filter, one after the amp and one after the room (candidate) | One control that goes from darker to brighter. |
| Plugins loaded in the slots | VST3 on every system, AU on the Mac, through JUCE's hosting classes | CLAP and LV2 hosting are out of version 1. |
| Plugin scan | In a separate process | A plugin that crashes while it is scanned must not take the DAW down. |

Sound rules that the code must keep:

- The audio callback never waits: no memory allocation, no locks, no files, no network, no logging.
- The clean path is delayed to match the amp path, and the total delay is reported to the DAW. Both update when a loaded plugin changes its delay.
- The built-in amp and room add no delay.
- Input trims the sound before the split. Drive changes only the level into the amp.
- The room is fed from the amp before the Amp bar (pre-fader).
- Every level change is ramped over about 30 ms, so a tap on a bar never clicks. The same goes for Flip, Bypass, and a jump between A and B.
- Level match must not pump. It moves slowly, holds its gain while no sound comes in, and ignores Mute and Solo. How it measures loudness is for phase 2 to choose and to write down here.
- Amp captures are made at one sample rate. Convert when the DAW runs at another.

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
