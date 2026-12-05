# Phase 5d Log: Local Agent Control (`splitmix-ctl` CLI + MCP)

**Date:** 2026-12-05
**Plan:** `cycles/2026-12-01-first-release/phases/5d-local-control/plan.md`
**Review:** `cycles/2026-12-01-first-release/phases/5d-local-control/review.md` (Round 2: Pass)
**Status:** Built, reviewed (Pass), verified locally, waiting for Michael's go.

## What was built

1. **Cross-platform local-only IPC transport (`src/control/LocalIpc.h`, `src/control/LocalIpc.cpp`):**
   - POSIX (macOS and Linux): owner-only Unix domain stream sockets (`AF_UNIX`, `SOCK_STREAM`, mode `0600`) in `/tmp/splitmix-<uid>/` (mode `0700`, verified with `lstat` against symlinks and foreign ownership), or `$SPLIT_MIX_IPC_DIR` when overridden for tests. Uses `opendir`/`readdir` for `.sock` discovery so `S_IFSOCK` entries are never skipped, disables `SIGPIPE` (`SO_NOSIGPIPE` / `MSG_NOSIGNAL`), and polls with 50 ms wakeups so shutdown finishes immediately.
   - Windows: local Named Pipes (`\\.\pipe\splitmix-<hash>-<id>`, `PIPE_REJECT_REMOTE_CLIENTS`, overlapped I/O with stop event) and discovery `.pipe` files in `%LOCALAPPDATA%\Noise Meld\Split Mix\ipc\`.
   - Framing: NDJSON (newline-delimited UTF-8 JSON, capped at 1 MB per message). Zero network ports and zero internet traffic.

2. **Processor control bridge (`src/control/LocalControl.h`, `src/control/LocalControl.cpp`, `src/PluginProcessor.h/.cpp`, `src/PluginEditor.h/.cpp`):**
   - Per-instance `LocalControl` owned by `SplitMixProcessor`, destroyed first in `~SplitMixProcessor()` with a `DispatchGate` condition variable that immediately wakes any pending request on shutdown to prevent message-thread deadlocks.
   - Opt-in by default via `LocalSettings::getLocalControl()` (flushed immediately on toggle; mtime-cached 1 Hz check across sandboxed DAW processes like Bitwig) or `SPLIT_MIX_LOCAL_CONTROL=1`.
   - Captures live DAW track name via `updateTrackProperties()`.
   - Exposes 17 commands covering discovery (`info`), full state (`state`), non-destructive meters (`meters`), parameters (`get_param`, `set_params` with real values, choice names, or normalized 0..1), A/B side switch (`set_side`), `undo`/`redo`, scanned plugin search (`list_plugins`), slot loading (`slot_builtin`, `slot_plugin`, `slot_file`, `slot_window`), hosted third-party plugin parameter inspection and edits (`hosted_params`, `hosted_set`), and preset management (`list_presets`, `load_preset`, `save_preset`).

3. **Non-destructive meter snapshot and hosted parameter control (`src/engine/Engine.h/.cpp`, `src/host/HostedSlot.h/.cpp`):**
   - `Engine::readMetersSnapshot()` reads relaxed atomic copies of the most recent block's Input, Output, and per-layer peaks plus `levelMatchDb`, without stealing UI peaks from `takePeaks()` / `takeLayerPeaks()`.
   - `HostedSlot::listHostedParams()`, `setHostedParam()`, and `setHostedParamByNameOrId()` inspect and edit parameters of third-party plugins loaded in Amp or Room on the message thread, keeping linked DAW knobs, `stateDirty`, `soundChanges`, and `unlinkedChanges` in sync.

4. **Standalone CLI and MCP stdio binary (`tools/ctl/Main.cpp`, target `SplitMixCtl` -> `splitmix-ctl`):**
   - Links only `juce::juce_core` (tiny, headless, no Python/Node runtime required).
   - Auto-targets when one Split Mix instance is running; prunes stale socket/pipe files from dead hosts.
   - `splitmix-ctl mcp` runs a standard MCP JSON-RPC 2.0 server over stdio (`initialize`, `notifications/initialized`, `ping`, `tools/list` with 15 tools, `tools/call`).
   - Added `splitmix-ctl` installation to `scripts/install-local.sh` and updated `phases/6-installers-release/plan.md` to bundle and sign it in Mac, Windows, and Linux installers.

5. **Settings UI toggle (mockup first, then C++):**
   - Updated `design/mockup/kit.js` and rebuilt all 6 HTML pages (`design/mockup/build.py`).
   - Added `LocalSettings::getLocalControl()` / `setLocalControl()` (`src/ui/LocalSettings.h/.cpp`) and the `Local control` group in `src/ui/Sheets.cpp`.
   - Captured visual comparison screenshots in `phases/5d-local-control/screenshots/`:
     - `mockup-settings-local-control.png`
     - `mockup-settings-local-control-soft-light.png`
     - `mockup-settings-local-control-soft-dark.png`
     - `plugin-settings-local-control-light.png`
     - `plugin-settings-local-control-dark.png`

## Verification

- `SplitMixHostTests`: **265 of 265 checks passed**, including 19 end-to-end Phase 5d checks running the real compiled `splitmix-ctl` binary (CLI + `splitmix-ctl mcp` stdio JSON-RPC session with `-32700` parse error handling + live audio meters + hosted VST3 plugin loading and parameter editing + invalid-model and invalid-side safety + stale socket pruning + destructor cleanup).
- `SplitMixUiTests`: **335 of 335 checks passed**, including `Local control` Settings toggle persistence and pairwise sibling touch-overlap audit across all sheets.
- `ctest --test-dir build --output-on-failure`: **4 of 4 suites passed** (`engine`, `ui`, `host`, `parameter_list`).
- `scripts/install-local.sh`: installed VST3, AU, CLAP, Standalone, and `splitmix-ctl` (in `~/.local/bin`).
- `scripts/check-local.sh`: `pluginval` strictness 10 (VST3 and AU) + `auval` + `vst3 validator` all passed (`SUCCESS`).
- Independent `juce-review`: Round 1 found 10 must-fix items and 9 warnings; all fixed; Round 2 Pass (`phases/5d-local-control/review.md`).
