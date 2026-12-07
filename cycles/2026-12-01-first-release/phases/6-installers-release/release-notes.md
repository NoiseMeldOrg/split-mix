# Split Mix 1.0.0

First public release of **Split Mix** by Noise Meld: a free, open source audio plugin (AGPLv3) that splits one synth into three phase-aligned layers (**Clean**, **Amp**, and **Room**) and mixes them back together.

## Highlights

- **Three parallel layers with automatic alignment:** Clean, Amp, and Room stay sample-aligned across built-in models, user files, and third-party plugins (including Kaiser-windowed sinc resampling when host and capture sample rates differ).
- **Built-in sounds ready out of the box:** 6 neural amp captures, 3 speaker cabinets, and 6 real room impulse responses (all dry spikes removed, unit-energy normalized).
- **Host your own plugins and files:** load VST3 (Mac, Windows, Linux) and AU (Mac) effects inside Amp and Room with crash-isolated out-of-process scanning, 8 linkable DAW knobs per slot, and self-contained project recall for `.nam`, `.wav`, and `.aiff` files.
- **Performance-ready controls:** touch-first mix bars with sweep gestures, one-knob DJ Filters on Amp and Room, Room **Stretch** (50% to 200%), independent pre-fader **Room Send** throws for Clean and Amp, and adaptive **Level match** that keeps loudness steady without pumping.
- **A/B morph with true reverb spillover:** morph smoothly between two complete rigs (even different hosted plugins) while ringing reverb tails spill over naturally instead of cutting off.
- **Two styles, two themes:** **Screen** (default) and **Soft**, each in Dark (the start look) and Light, scalable from 75% to 200%, plus built-in Help mode (`?`), presets, per-side undo/redo, and MIDI learn.
- **Opt-in local CLI and MCP control (`splitmix-ctl`):** inspect meters, move controls, switch A/B, load slots, and adjust hosted plugin parameters from scripts or AI agents over local-only OS IPC. Split Mix never goes online.

## Downloads

| Platform | Package | Formats included |
|---|---|---|
| **macOS 11+ (Apple silicon & Intel)** | `Split-Mix-1.0.0-macOS.pkg` | VST3, AU, CLAP, Standalone, `splitmix-ctl`, Uninstaller |
| **Windows (x64)** | `Split-Mix-1.0.0-Windows-x64-Setup.exe` | VST3, CLAP, Standalone, `splitmix-ctl`, Uninstaller |
| **Linux (Debian/Ubuntu x86_64)** | `split-mix_1.0.0_amd64.deb` | VST3, CLAP, LV2, Standalone, `splitmix-ctl` |
| **Linux (Portable x86_64)** | `Split-Mix-1.0.0-Linux-x86_64.tar.gz` | VST3, CLAP, LV2, Standalone, `splitmix-ctl`, `install.sh` / `uninstall.sh` |

Verify downloads against `SHA256SUMS.txt`.

## License and support

Split Mix is free and open source under AGPLv3. Support Noise Meld at [noisemeld.gumroad.com/l/split-mix](https://noisemeld.gumroad.com/l/split-mix).
