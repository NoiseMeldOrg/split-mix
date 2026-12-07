# Split Mix

A free, open source audio plugin by Noise Meld. It plays one synth three ways at once: clean, through a guitar amp, and through a room. Three mix bars blend the layers back into one sound.

It is the studio trick that the engineer Gareth Jones brought to Depeche Mode's records in 1983 and 1984. The name comes from the "Split Mix" of Never Let Me Down Again (1987), and the logo's loudspeaker is a nod to the horn on the sleeves of that year. The story, with sources, is in `agent-os/product/background.md`.

## Status

Version 1.0.0 is out (2026-12-06). Split Mix ships with its sound engine (6 built-in amps, 3 cabinets, 6 rooms, Stretch, DJ filters, alignment, and Level match), touch-first screen in Screen and Soft styles (light and dark), crash-isolated hosting for your own VST3 and AU plugins plus NAM/IR files, presets, per-side undo/redo, A/B crossfader with true reverb spillover, independent pre-fader Clean and Amp room sends, MIDI learn, and opt-in local CLI and MCP control (`splitmix-ctl`). See `docs/user-guide.md` for how to use it.

## Download and install

Installers for **macOS** (universal `.pkg`, Apple silicon and Intel, macOS 11+), **Windows** (x64 Setup `.exe`), and **Linux** (`.deb` for Debian/Ubuntu and portable `.tar.gz`) are on the [GitHub Releases](https://github.com/NoiseMeldOrg/split-mix/releases) page.

- **Formats:** VST3, AU (Mac), CLAP, LV2 (Linux), and Standalone app, plus the `splitmix-ctl` CLI and MCP tool.
- **User guide:** `docs/user-guide.md`
- **Support:** Split Mix is free and open source. You can support Noise Meld on [Gumroad](https://noisemeld.gumroad.com/l/split-mix).
- **Faults and ideas:** open an [issue](https://github.com/NoiseMeldOrg/split-mix/issues). `CONTRIBUTING.md` says what to put in it and how to send a change. For a security fault, see `SECURITY.md`.

## Where things are

| Place | What is in it |
|---|---|
| `src/` | The plugin's code: parameters, processor, session, undo/redo, presets and MIDI learn. |
| `src/control/` | Opt-in local IPC control bridge (Unix sockets on Mac/Linux, Named Pipes on Windows). |
| `src/engine/` | The sound: the three layers, the amp, the room, Stretch, alignment and Level match. |
| `src/host/` | Hosting your own plugins: scanner list, slots, A/B switch and plugin windows. |
| `src/ui/` | The screen: the mix bars, the tiles, the sheets, Help, About and Licenses. |
| `tests/` | The tests: the DAW parameter list, the sound engine and the screen. |
| `tools/` | `splitmix-ctl` (local CLI and MCP server), the plugin scanner, the renderer, and test sound scripts. |
| `resources/` | The fonts, the logo and the test sounds built into the plugin. |
| `libs/` | JUCE, the CLAP add-on and the amp engine, as git submodules. |
| `design/mockup/built/` | The design as web pages you can open and use. Start with `1-plugin.html`. |
| `design/` | The UI bible (`ui-bible.md`), mockup source, logo file, and sound permissions. |
| `packaging/` | Mac `.pkg`, Windows Inno Setup, Linux `.deb`/`.tar.gz` scripts, and release verification. |
| `docs/` | The user guide (`user-guide.md`), audio DSP bible (`dsp-bible.md`), and system architecture (`architecture.md`). |
| `cycles/` | One dated folder per job, with the plan, the phase briefs, the logs and the reviews. |
| `agent-os/product/` | The mission, the roadmap, the tech stack, and the story behind the plugin. |
| `AGENTS.md` | The rules for any agent working here. |
| `CONTRIBUTING.md` | How to report a fault, ask for a feature or send a change. |
| `SECURITY.md` | How to report a security fault in private. |
| `THIRD_PARTY.md` | Every part made by someone else, with its license. |

## Build it

You need CMake 3.22 or newer, a C++20 compiler, and on Mac and Linux, Ninja.

```
git clone --recurse-submodules https://github.com/NoiseMeldOrg/split-mix.git
cd split-mix
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

To save pictures of the screen, in both themes and with every sheet open:

```
build/SplitMixUiTests_artefacts/Release/SplitMixUiTests --shots pictures
```

On a Mac, `scripts/install-local.sh` copies the plugins into `~/Library/Audio/Plug-Ins` and the app into `~/Applications`. On Linux, the libraries JUCE needs are listed in `libs/JUCE/docs/Linux Dependencies.md`.

Already cloned without the submodules? Run `git submodule update --init --recursive`.

## See the design

```
open design/mockup/built/1-plugin.html
```

To change the design, edit the files in `design/mockup/`, then run `python3 design/mockup/build.py`.

## What it runs on

Mac (macOS 11+, Apple silicon and Intel), Windows (x64), and Linux (x86_64, glibc 2.35+), as VST3, AU (Mac), CLAP, LV2 (Linux), and a standalone app. Split Mix never goes online.

Split Mix is free. You can support Noise Meld on [Gumroad](https://noisemeld.gumroad.com/l/split-mix).

## License

The code is under the GNU Affero General Public License, version 3. See `LICENSE`.

The names Split Mix and Noise Meld, and their logos, are not covered by that license. Please do not use them for a changed version of the plugin.
