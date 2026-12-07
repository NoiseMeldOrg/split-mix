# Split Mix Architecture and Design Document

The system architecture reference for Split Mix and a blueprint for future Noise Meld plugins. Read alongside `design/ui-bible.md` (visual/touch rules) and `docs/dsp-bible.md` (real-time DSP rules).

---

## 1. Module boundaries

Split Mix separates cleanly into five layers with strict one-way dependencies:

```
  tools/ctl (splitmix-ctl CLI + MCP)          tools/scanner (SplitMixScanner)
               |                                          |
        (Local IPC: Unix socket / Named Pipe)      (Subprocess + XML)
               v                                          v
  +-------------------------------------------------------------------+
  |  src/PluginProcessor.*  (DAW bridge, APVTS, A/B sides, state v6)  |
  |   |-- src/Parameters.*    (56 fixed DAW parameters + golden test) |
  |   |-- src/History.*       (Per-side undo/redo snapshots)          |
  |   |-- src/Presets.*       (Factory + user .splitmix files)        |
  |   |-- src/Midi.*          (Lock-free MIDI CC/Note learn + router) |
  |   |-- src/control/*       (Opt-in LocalIpc + LocalControl)        |
  |   |-- src/host/*          (PluginList, HostedSlot, PluginWindow)  |
  |   \-- src/engine/*        (Pure DSP: Engine, Amp, Room, LevelMatch)|
  +-------------------------------------------------------------------+
               ^
               | (Abstract interfaces: Host, Slots, Session)
  +-------------------------------------------------------------------+
  |  src/PluginEditor.*  -->  src/ui/*  (Screen, Widgets, Sheets)     |
  +-------------------------------------------------------------------+
```

### Dependency rules

- `src/engine/` never includes anything from `src/ui/`, `src/host/`, `src/control/`, or `PluginProcessor.h`. It talks to hosted plugins strictly through the tiny `ExternalProcessor` interface (`src/engine/External.h`).
- `src/ui/` never reaches into `SplitMixProcessor` directly; it talks through `ui::Host`, `host::Slots`, and `Session` interfaces so `SplitMixUiTests` can exercise the entire screen headlessly.
- `tools/ctl/` links only `juce::juce_core` plus `src/control/LocalIpc.cpp` so `splitmix-ctl` stays tiny, fast, and runnable without audio or GUI libraries on Mac, Windows, and Linux.
- `tools/scanner/` links only `juce::juce_audio_processors_headless` so plugin scanning crashes never bring down a DAW.

---

## 2. Threading model

Split Mix uses five well-defined execution contexts:

| Thread | Owns | Allowed work | Forbidden work |
|---|---|---|---|
| **Audio thread** (`processBlock`) | `Engine`, `HostedSlot::process()`, `MidiRouter` lock-free FIFO push | Pure DSP, relaxed/acquire-release atomics, reading pre-allocated buffers | Any allocation, lock, disk I/O, IPC, UI call, or blocking wait |
| **Message thread** (DAW GUI / main loop) | `APVTS` edits, `Screen::tick` (30 Hz), `PluginProcessor::timerCallback` (30 Hz), `HostedSlot` load/unload/windows, `History`, `Presets`, `LocalControl` command dispatch | Plugin creation/destruction, UI drawing, short `LocalSettings` reads, `callAsync` targets | Long disk scans, synchronous file reads, blocking waits on audio/IPC threads |
| **IR worker thread** (`Engine::IrWorker`) | Rebuilding stretched/resampled room and cab impulse responses, lazy built-in amp loading | Memory allocation, FFT/IR resampling, atomic mailbox swap to audio thread | Touching APVTS, UI components, or holding locks held by audio thread |
| **File reader pool** (`SplitMixProcessor::fileReader`, 1 thread) | Reading and validating user `.nam`, `.wav`, `.aiff` files | Disk reads, format decoding, zstd/zlib compression for project state; posts result to message thread with request-id guard | Mutating processor/engine state directly |
| **Plugin scanner & IPC threads** (`PluginList` scanner, `IpcServer`) | Spawning `SplitMixScanner` child processes; accepting local IPC connections | Blocking subprocess waits, socket/pipe `poll()`/`WaitForMultipleObjects`, posting `callAsync` to message thread with `DispatchGate` shutdown wakeup | Touching processor/APVTS directly from worker thread |

### Key lifecycle guarantees

1. **Deferred plugin retirement (`HostedSlot`):** Swapping out a hosted plugin atomically replaces the `current` pointer, moves the old `Live` wrapper into `retired`, and only deletes it on the message-thread timer once `inUse` proves the audio thread is no longer inside it.
2. **Shutdown deadlock prevention (`LocalControl`):** `~SplitMixProcessor()` destroys `localControl` first. `LocalControl::stopServer()` marks `DispatchGate::shuttingDown = true`, notifies `gate->cv` before calling `server.stop()`, and waits for `inDispatch == 0` so neither toggle-off nor off-message-thread destruction can deadlock or dangle.
3. **Async callback safety:** Every `FileChooser` callback captures `juce::Component::SafePointer<SheetPage>`; every processor background job checks `std::shared_ptr<std::atomic<bool>> alive` and drops superseded file loads by generation counter.

---

## 3. Parameter and state architecture

### Parameter stability (`src/Parameters.cpp`)

- **55 DAW parameters** in fixed order, guarded by `SplitMixParameterTest` against `tests/parameters.golden.txt` and `tests/au-order.golden.txt`.
- **Never rename, reorder, or remove** an existing parameter ID or name after Phase 1.
- New parameters always append at the end with a strictly higher JUCE version hint (`firstVersion = 1`, `phase3bVersion = 2`, `phase5Version = 3`, `phase5bVersion = 4`, `phase5cVersion = 5`) so Logic AU ordering never shifts.
- Choice parameters (`amp_cab`, `amp_model`, `room_model`) are padded to `choiceCapacity = 16` slots with `CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE` so adding new built-in sounds in future releases never shifts VST3/CLAP normalized step values.

### A/B sides and morph synchronization

- `SplitMixProcessor` owns two `Side` structs (`sides[0]` = A, `sides[1]` = B). Side B is created lazily on first tap or first morph movement.
- APVTS always reflects the currently edited side (`heardSide`). The non-edited side stores its parameter values in `Side::params` (message thread) and mirrors them into lock-free `Side::AtomicParams` (read by the audio thread during A/B morph).
- During a side switch or project/preset restore, `liveParamSide` is set to `-1` (barrier) so the audio thread reads both sides from `AtomicParams` while APVTS is rewritten atomically on the message thread, eliminating half-written frames.

### Project and preset serialization (state version 6)

- Binary envelope: XML tree (version attribute `stateVersion = 6`, active side, optional `<SIDE>` for inactive side, slot metadata, extra outputs, preset name/edited mark) followed by indexed binary parts (hosted plugin state blobs and compressed user `.nam`/`.wav`/`.aiff` files so DAW projects are 100% self-contained across machines).
- Forward and backward compatibility:
  - Older versions (v1 to v5) migrate cleanly (e.g., v5 `room_hears="Amp and clean"` or `amp_on=0` migrates to `room_send_clean = 100%`).
  - Newer unknown `stateVersion` displays a clear warning and preserves unknown `<PARAM>` entries.
  - Missing hosted plugins keep their saved state blob and knob links intact and auto-load as soon as a scan later finds them.
- Per-computer settings (`LocalSettings`: theme (dark until chosen), style, window scale, local control, and the one-time first start text) live in `Noise Meld/Split Mix.settings` (on Linux under `~/.config`, see `src/SettingsFolder.h`) and are never embedded inside DAW projects.

---

## 4. Crash-isolated plugin hosting

1. **Out-of-process scanning (`tools/scanner/Scanner.cpp` + `src/host/PluginList.cpp`):**
   - Each VST3/AU plugin is probed in an isolated `SplitMixScanner` child process with a 30 s timeout and its own unique output XML file (preventing parallel scan collisions).
   - Crashing or hanging plugins get one retry, then are recorded in the skipped list without ever crashing the DAW.
   - On macOS, `SplitMixScanner` embeds an `LSUIElement` `Info.plist` via `-sectcreate` so scans never bounce Dock icons.
2. **Load pedal file:** Before instantiating a plugin inside the DAW, `HostedSlot` writes `<id>\t<pid>\t<token>` under an `InterProcessLock` and removes it after a brief healthy playback window. A leftover line from a dead PID flags that plugin as crash-prone on the next launch.
3. **8 DAW link knobs per slot:** Because DAWs cannot see parameters inside a hosted plugin, `HostedSlot` maps up to 8 hosted parameters to `amp_knob_1..8` and `room_knob_1..8` by stable parameter ID, syncing bidirectionally with gesture preservation and quantization tolerance.

---

## 5. Opt-in local CLI and MCP control (`src/control/`, `tools/ctl/`)

Split Mix never opens network ports or goes online. When the user enables `Settings -> Local control` (or sets `SPLIT_MIX_LOCAL_CONTROL=1` in tests):

1. Each live `SplitMixProcessor` instance binds an owner-only local endpoint:
   - **macOS / Linux:** `AF_UNIX` stream socket (`0600`) inside `/tmp/splitmix-<uid>/` (`0700`, verified via `lstat` for ownership and non-symlink status).
   - **Windows:** persistent Named Pipe (`\\.\pipe\splitmix-<hash>-<id>`, protected SDDL `D:P(A;;GA;;;OW)`, `FILE_FLAG_FIRST_PIPE_INSTANCE`, `PIPE_REJECT_REMOTE_CLIENTS`) with discovery file in `%LOCALAPPDATA%\Noise Meld\Split Mix\ipc\`.
2. Protocol: newline-delimited UTF-8 JSON (NDJSON, 1 MB cap), dispatched asynchronously to the message thread via `DispatchGate`.
3. Companion binary `splitmix-ctl`:
   - Discovers every running Split Mix instance across all DAWs and sandboxed plugin hosts, pruning stale endpoints from dead processes.
   - Exposes full CLI commands (`list`, `state`, `meters`, `get`, `set`, `side`, `undo`, `redo`, `plugins`, `slot-builtin`, `slot-plugin`, `slot-file`, `slot-window`, `hosted-params`, `hosted-set`, `presets`, `preset-load`, `preset-save`).
   - Runs as a standard JSON-RPC 2.0 MCP server over stdio (`splitmix-ctl mcp`) with 15 tools for AI agents and automated testing harnesses.

---

## 6. Build, test, and release pipeline

| Suite / Tool | Command | What it guards |
|---|---|---|
| Parameter golden test | `ctest -R parameter_list` | Exact DAW parameter IDs, names, ranges, and Logic AU order |
| Engine DSP tests | `ctest -R engine` | Zero audio-thread allocations, alignment across sample rates, Level match, Mute/Solo, A/B morph & spillover, DC blocking, NaN safety |
| UI & layout tests | `ctest -R ui` | Touch gestures, 44 pt hit heights, zero pairwise sibling overlaps across main screen and all 9 sheets, Help mode, Settings persistence, screenshot capture (`--shots`) |
| Host & local control tests | `ctest -R host` | Crash/hang scanner isolation, VST3 hosting & latency alignment, state v1-v6 migrations, A/B spillover processor harness, end-to-end `splitmix-ctl` CLI + MCP stdio tests |
| DAW host validators | `scripts/check-local.sh` | `pluginval` strictness 10 (VST3 and AU), `auval`, VST3 validator |
| CI builds | `.github/workflows/build.yml` | Universal macOS (`arm64;x86_64`), Windows x64, Linux x64 (VST3, AU, CLAP, LV2, Standalone, `SplitMixScanner`, `splitmix-ctl`) |

---

## 7. Checklist for future Noise Meld plugins

When starting a new plugin from this blueprint:

1. Lock the plugin identity (bundle ID, manufacturer/plugin 4-char codes, AU type, LV2 URI, CLAP ID) and golden parameter tests in Phase 1.
2. Build the visual mockup first (`design/mockup/`), lock coordinates and surface tokens in `ui-bible.md`, and mirror them 1-to-1 in `src/ui/`.
3. Keep `src/engine/` pure C++ with an allocation-counting test harness from day one.
4. Pad discrete choice parameters before v1.0 so future built-in content never breaks saved automation.
5. Ship `LocalIpc` + `*-ctl` CLI/MCP from the start so both automated DAW tests and AI workflows can drive the plugin without clicking pixels.
