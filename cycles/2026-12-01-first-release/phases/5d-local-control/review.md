# Phase 5d Review: Local Agent Control (`splitmix-ctl` CLI + MCP)

**Date:** 2026-12-05
**Reviewer:** Independent subagent (`Phase 5d JUCE & IPC Reviewer`, using `juce-review` + `design/ui-bible.md`)
**Verdict:** **Pass** (Round 2, zero open findings)

## Round 1 findings (all fixed)

### Must-fix (10)
1. **Toggle-off deadlock and off-message-thread shutdown lifetime (`src/control/LocalControl.h/.cpp`):** Fixed with fresh per-session `DispatchGate`, `inDispatch` counter, and unified `stopServer()` called from both `refreshEnabled()` and `~LocalControl()`.
2. **Windows Named Pipe owner-only DACL (`src/control/LocalIpc.cpp`):** Fixed with `createOwnerOnlyPipe()` applying protected SDDL `D:P(A;;GA;;;OW)` and `FILE_FLAG_FIRST_PIPE_INSTANCE`.
3. **Windows Named Pipe race (`src/control/LocalIpc.cpp`):** Fixed by creating the persistent pipe once in `open()` before writing the discovery `.pipe` file, reusing it across requests (`ConnectNamedPipe` -> read/write -> `FlushFileBuffers` -> `DisconnectNamedPipe`), and closing once in `shutdown()`.
4. **Windows `OVERLAPPED` cancel safety (`src/control/LocalIpc.cpp`):** Added `cancelAndWaitWin()` (`CancelIo` + `GetOverlappedResult(..., TRUE)`), 4 KB buffered reads in `readLineWin()`, and stop-flag propagation into `writeAllWin()` and `writeAllPosix()`.
5. **POSIX `discoverEndpoints()` symlink/ownership checks (`src/control/LocalIpc.cpp`):** Added `lstat()` validation on both directory (`S_ISDIR`, `st_uid == geteuid()`, `(st_mode & 0077) == 0`) and entries (`!S_ISLNK`, `st_uid == geteuid()`, `S_ISSOCK || S_ISREG`), plus checking `::chmod()` return values.
6. **Missing C++ headers (`src/control/LocalIpc.cpp`, `tools/ctl/Main.cpp`):** Added `#include <algorithm>` and `#include <cstdlib>`.
7. **Hosted plugin parameter control and A/B sync (`src/host/HostedSlot.h/.cpp`, `src/PluginProcessor.h/.cpp`, `src/control/LocalControl.cpp`):** Guarded `status == Status::playing`, updated `lastPluginChange`, synced active linked knobs with `snapped` + `pushedToKnob` + `owned->lastSent` + `ScopedValueSetter<bool>(syncingFromPlugin, true)`, rejected invalid `side` strings, and added `SplitMixProcessor::syncInactiveSideKnob()`.
8. **Same-tick filesystem mtime toggle (`src/control/LocalControl.h/.cpp`, `src/PluginProcessor.h`):** Added `refreshEnabled(bool force = true)` so UI toggles bypass the mtime cache while `tick()` passes `false`.
9. **`cmdSlotBuiltIn` validation order (`src/control/LocalControl.cpp`):** Validated optional `model` before calling `proc.useBuiltIn(layer)`.
10. **MCP JSON-RPC 2.0 parse error handling (`tools/ctl/Main.cpp`):** Returned `-32700` Parse error with `"id": null` on malformed JSON and used `msg.hasProperty("id")` for notifications vs requests.

### Warnings addressed (9)
- Zeroed `lastInputPeak`/`lastOutputPeak`/`lastLayerPeak` in `Engine::prepare()` and `Engine::release()`.
- Strict `parseStrictNumber` validation in `resolveParamValue` and `parseScalarArg` for CLI `hosted-set`.
- Checked `Status::failed` in `cmdSlotPlugin` and `"Could not"` error messages in `cmdSavePreset`.
- Used `juce::DynamicObject::Ptr`, `juce::SpinLock` around `trackName`, `%LOCALAPPDATA%` on Windows, `_O_BINARY` for Windows MCP stdio, and `rm -f` before `cp` in `scripts/install-local.sh`.
- Verified all four looks (`Screen Light`, `Screen Dark`, `Soft Light`, `Soft Dark`) in `phases/5d-local-control/screenshots/`.

## Round 2 recheck

Verified all 10 must-fix items, all 9 warnings, audio-thread safety, zero network sockets, UI compliance with `design/ui-bible.md`, and zero en/em dashes. **Pass.**
