# Phase 5d Plan: Local Agent Control (`splitmix-ctl` CLI + MCP)

**Goal:** Let AI agents, scripts, and our own testing harnesses inspect and control live Split Mix instances in Bitwig (or any DAW or Standalone) with zero network ports, zero firewall prompts, and zero audio-thread impact.

---

## 1. Architecture

### 1.1 Transport: local-only IPC per instance (`src/control/LocalIpc.h/.cpp`)

- **macOS and Linux:** POSIX Unix domain stream sockets (`AF_UNIX`, `SOCK_STREAM`) under `/tmp/splitmix-<uid>/` (or `$SPLIT_MIX_IPC_DIR` when overridden for tests).
  - Directory created with mode `0700` and verified owned by `geteuid()` (refuses symlinks or foreign ownership).
  - Socket file `<pid>-<seq>.sock` created with mode `0600` (path stays well under macOS's 104-byte `sun_path` limit).
- **Windows:** Owner-only Named Pipe `\\.\pipe\splitmix-<pid>-<seq>` (`PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS`) with a discovery file `<pid>-<seq>.json` in `%LOCALAPPDATA%\Noise Meld\Split Mix\ipc\` (or `%SPLIT_MIX_IPC_DIR%`).
- **Framing:** Newline-delimited UTF-8 JSON (NDJSON), one request line -> one response line, capped at 1 MB per message.
- **No networking:** Never opens a TCP or UDP port, never touches the internet, never triggers macOS or Windows firewall dialogs.
- **Multi-instance ready:** Putting Split Mix on five tracks in Bitwig opens five independent sockets, each carrying its host name, DAW track name (`updateTrackProperties`), format, active side, and loaded Amp/Room names.

### 1.2 Thread safety and lifecycle (`src/control/LocalControl.h/.cpp`)

- **Opt-in by default:** Controlled by `LocalSettings::getLocalControl()` (off by default) or environment variable `SPLIT_MIX_LOCAL_CONTROL=1` (for headless/automated tests).
- **Cross-process sync (Bitwig sandboxing):** `LocalSettings::setLocalControl()` saves immediately. `SplitMixProcessor`'s existing message-thread timer checks the settings file's last-modified time once per second (no disk parse when unchanged) so toggling `Local control` in one Split Mix window enables or disables every open Split Mix instance across all sandboxed host processes.
- **Audio thread stays 100% lock-free and untouched:**
  - The IPC server runs a lightweight background listener thread (`juce::Thread`).
  - Every incoming JSON command is marshaled to JUCE's message thread via `juce::MessageManager::callAsync`, guarded by a `std::weak_ptr<AliveToken>` invalidated in `~LocalControl()` before joining the thread.
  - A `juce::WaitableEvent` with a 5 s timeout returns the response JSON (aborted cleanly on shutdown so closing a DAW never hangs).
- **Non-destructive live meter reads (`Engine::readMetersSnapshot()`):**
  - `Engine` mirrors its most recent block's peak levels (Input L/R, Output L/R, Clean/Amp/Room L/R) into relaxed atomics alongside the existing UI `takePeaks()` accumulators.
  - Reading meters from `splitmix-ctl` never steals peak data from the plugin's UI meters.

### 1.3 Supported IPC commands

| Command | Arguments | Behavior |
|---|---|---|
| `info` | none | Returns instance `id`, `pid`, `version`, `host`, `track`, `format`, `sampleRate`, `blockSize`, `latencySamples`, `tailSeconds`, `heardSide`, `hasSideB`, `morph`, `preset`, `edited`, `bypass`, `amp`, `room`. |
| `state` | none | Returns full `info`, all 56 DAW parameters (`id`, `name`, `value`, `normalized`, `text`, `min`, `max`, `choices`), both A and B slot summaries, cab file, extra outputs, and undo/redo flags. |
| `meters` | none | Returns non-destructive peak dBFS for Input (L/R), Output (L/R), Clean/Amp/Room (L/R), and `levelMatchDb`. |
| `get_param` | `id` | Returns one parameter's value, normalized value, and display text. |
| `set_params` | `params` (map of `id -> value`, optional `normalized: true`) | Sets one or more parameters via `beginChangeGesture` + `setValueNotifyingHost` + `endChangeGesture`. Accepts real numbers, choice indices, or exact choice names (e.g. `"Stairwell"`, `"On"`). |
| `set_side` | `side` (`"A"`/`"B"` or `0`/`1`), optional `snap` (default `true`) | Calls `setEditSide(side, snap)`. |
| `undo` / `redo` | none | Calls `undo()` / `redo()` and returns updated availability. |
| `list_plugins` | optional `search`, `format` | Searches Split Mix's scanned `PluginList` (capped at 100 results). |
| `slot_builtin` | `layer` (`"amp"`/`"room"`), optional `model` | Switches slot to built-in and optionally selects model by index or name. |
| `slot_plugin` | `layer`, `name` or `identifier`, optional `format` | Loads a scanned third-party plugin into the Amp or Room slot. |
| `slot_file` | `layer` (`"amp"`/`"room"`/`"cab"`), `path` | Loads a `.nam`, `.wav`, or `.aiff` file into Amp, Room, or Cab. |
| `slot_window` | `layer`, `open` (`true`/`false`) | Opens or closes the hosted plugin's GUI window. |
| `hosted_params` | `layer`, optional `side`, `search`, `limit` (default 50) | Lists parameters of the plugin hosted inside Amp or Room, including link status to the 8 DAW link knobs. |
| `hosted_set` | `layer`, `param` (index or exact name), `value` (`0..1`), optional `side` | Sets a parameter on the hosted plugin inside Amp or Room. |
| `list_presets` | none | Lists factory and user presets (`id`, `name`, `factory`). |
| `load_preset` | `id` or `name` | Loads the matching preset. |
| `save_preset` | optional `asNew`, `name` | Saves current preset, or saves as new (and renames when `name` is given). |

---

## 2. Companion binary: `splitmix-ctl` (`tools/ctl/Main.cpp`)

Built by CMake as `SplitMixCtl` (output binary `splitmix-ctl`, linking only `juce::juce_core`, plus `src/control/LocalIpc.cpp`). Zero Python or Node runtime required.

- **CLI mode:**
  - `splitmix-ctl list [--json]`
  - `splitmix-ctl state [--id <id>]`
  - `splitmix-ctl meters [--id <id>]`
  - `splitmix-ctl get <paramId> [--id <id>]`
  - `splitmix-ctl set <paramId> <value> [...] [--norm] [--id <id>]`
  - `splitmix-ctl side <A|B> [--no-snap] [--id <id>]`
  - `splitmix-ctl undo|redo [--id <id>]`
  - `splitmix-ctl plugins [--search <q>] [--format VST3|AU] [--id <id>]`
  - `splitmix-ctl slot-builtin <amp|room> [model] [--id <id>]`
  - `splitmix-ctl slot-plugin <amp|room> <name> [--format VST3|AU] [--id <id>]`
  - `splitmix-ctl slot-file <amp|room|cab> <path> [--id <id>]`
  - `splitmix-ctl slot-window <amp|room> <open|close> [--id <id>]`
  - `splitmix-ctl hosted-params <amp|room> [--search <q>] [--limit 50] [--id <id>]`
  - `splitmix-ctl hosted-set <amp|room> <param> <value0to1> [--id <id>]`
  - `splitmix-ctl presets [--id <id>]`
  - `splitmix-ctl preset-load <name-or-id> [--id <id>]`
  - `splitmix-ctl preset-save [--as-new] [--name <name>] [--id <id>]`
- **Auto-target rule:** When `--id` is omitted and exactly one live instance is running, `splitmix-ctl` targets it automatically. When multiple instances are running, it prints their IDs and track names and asks for `--id`.
- **MCP mode (`splitmix-ctl mcp`):**
  - Speaks MCP JSON-RPC 2.0 over stdio (`initialize`, `notifications/initialized`, `ping`, `tools/list`, `tools/call`).
  - Exposes 14 clean tools (`splitmix_list`, `splitmix_state`, `splitmix_meters`, `splitmix_set_params`, `splitmix_set_side`, `splitmix_undo`, `splitmix_redo`, `splitmix_list_plugins`, `splitmix_load_slot`, `splitmix_hosted_params`, `splitmix_set_hosted_param`, `splitmix_list_presets`, `splitmix_load_preset`, `splitmix_save_preset`).
  - Zero `npx`, zero ports, zero Bearer tokens.

---

## 3. UI change (mockup first)

- Add one `Local control` group in the Settings sheet (between `Plugin folders` and `About`):
  - Toggle row: `Allow local CLI and AI control` (Off by default).
  - Plain note: `Lets splitmix-ctl and local AI agents read meters and control Split Mix on this computer. Never goes online.`
- Update `design/mockup/kit.js`, rebuild with `design/mockup/build.py`, then wire into `src/ui/LocalSettings.h/.cpp` and `src/ui/Sheets.cpp`.

---

## 4. Verification plan

1. **Unit and integration tests (`tests/HostTests.cpp`):**
   - Start a real `SplitMixProcessor` with `SPLIT_MIX_LOCAL_CONTROL=1` in an isolated temp `SPLIT_MIX_IPC_DIR`.
   - Run the real compiled `splitmix-ctl` binary against it for: `list`, `state`, `set` (numeric + choice name + `ab_morph`), `side` (A/B), `meters` (with live audio signal proving non-destructive peaks), `slot-plugin` (loading `Split Mix Test Delay` and inspecting/setting its hosted parameters via `hosted-params` and `hosted-set`), `presets` / `preset-load`, and `undo`/`redo`.
   - Run `splitmix-ctl mcp` over stdio with `initialize`, `tools/list`, and `tools/call` (`splitmix_list`, `splitmix_state`, `splitmix_set_params`, `splitmix_meters`), asserting valid JSON-RPC 2.0 responses.
   - Verify stale sockets from dead PIDs are pruned cleanly and destructor unlinks its socket.
2. **UI tests (`tests/UiTests.cpp`):**
   - Verify the `Local control` toggle in Settings persists via `LocalSettings` and passes the pairwise sibling touch-overlap audit in all sheets.
3. **Full validation:**
   - `ctest --test-dir build --output-on-failure` (all 4 suites pass).
   - `scripts/install-local.sh` (also copies `splitmix-ctl` to `/usr/local/bin` or `~/.local/bin`) + `scripts/check-local.sh` (`pluginval` strictness 10 VST3/AU + `auval`).
4. **Independent review:** Separate agent runs `juce-review` on all Phase 5d changes; fix all must-fix items before stopping for Michael's go.
