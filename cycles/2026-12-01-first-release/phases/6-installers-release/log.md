# Phase 6: Installers and release - Build log

**Date:** 2026-12-05
**Version:** 1.0.0 (`VERSION` bumped from `0.1.0` to `1.0.0`)

## Summary

Built the full cross-platform packaging, signing, verification, and release workflow for Split Mix 1.0.0, updated the Support link to Michael's Gumroad listing (`https://noisemeld.gumroad.com/l/split-mix`), wrote the user guide and release notes, verified the macOS universal build and `.pkg` locally with Developer ID Application signing, and passed independent two-round review.

## What was built

### Version, docs, and links
- `VERSION`: bumped `0.1.0` -> `1.0.0`.
- `.gitignore`: added `dist/` and `*.p8`.
- `src/ui/Links.h`, `README.md`, `docs/user-guide.md`, `cycles/2026-12-01-first-release/phases/6-installers-release/release-notes.md`: updated Support links to `https://noisemeld.gumroad.com/l/split-mix`.
- `docs/user-guide.md`: complete user guide covering installation, the three layers, built-in sounds, hosting VST3/AU plugins and NAM/IR files, presets, A/B morph with reverb spillover, MIDI learn, local CLI and MCP control (`splitmix-ctl`), uninstall, and known DAW notes.
- `README.md`: updated status, download/install section, folder map (`packaging/`, `docs/`), and supported platforms for 1.0.0.
- `src/host/PluginList.cpp` (`findHelper()`): added standalone and CLAP-only fallback scanner search paths on macOS (`/Applications/Split Mix.app/Contents/Helpers`), Windows (`%ProgramFiles%\Noise Meld\Split Mix`, `%LOCALAPPDATA%\Programs\Common\VST3\...`), and Linux (`/usr/lib/split-mix`, `~/.local/lib/split-mix`).

### Packaging icons and artifact verifier
- `packaging/make_packaging_icons.py`: generates `packaging/macos/logo.png`, `packaging/macos/logo-dark.png` (192x184 transparent PNGs with exact `144.0 dpi` `pHYs` chunks and bottom-left padding), and `packaging/windows/split-mix.ico` (6-frame multi-resolution 16 to 256 px 32-bit RGBA PNG ICO).
- `packaging/verify-artifacts.py`: cross-platform pre-packaging verifier checking `VERSION`, shipped docs, macOS universal Mach-O slices (`arm64` + `x86_64`), `Info.plist` IDs/version/AU codes (`aumf`/`Spmx`/`Nmld`), JSON5-tolerant VST3 `moduleinfo.json`, Windows PE `0x8664`, and Linux ELF `0x3E` + `glibc <= 2.35` ceiling + LV2 `SplitMixScanner`/`manifest.ttl`.

### macOS installer (`packaging/macos/`)
- `scanner.entitlements` (Hardened Runtime + `disable-library-validation` + `allow-unsigned-executable-memory` + `allow-jit`), `standalone.entitlements` (adds `audio-input`), `Distribution.xml` (5 component pkgs: VST3, AU, CLAP, Standalone selectable; Support required), `welcome.html`, `Uninstall Split Mix.command` (removes binaries, receipts, and support dir while preserving user presets and settings).
- `package.sh`: stages clean roots (`xattr -cr`, `COPYFILE_DISABLE=1`), signs helpers/CLI/bundles inside-out with Developer ID Application and verifies every inner `SplitMixScanner`, `splitmix-ctl`, and outer bundle without `--deep` plus `TeamIdentifier`, disables bundle relocation (`BundleIsRelocatable=false`), builds and optionally signs (`--sign-installer`) and notarizes (`--notary-profile` or `--notary-key`/`--notary-key-id`/`--notary-issuer`, asserting `status: Accepted`), staples, assesses with `spctl`, and verifies `xar` resources, recursive `choices.plist` rules, and every component `.pkg` payload.

### Windows installer (`packaging/windows/`)
- `split-mix.iss`: Inno Setup 6 x64 installer with selectable VST3, CLAP, and Standalone components, always installing `SplitMixScanner.exe`, `splitmix-ctl.exe`, `split-mix.ico` (`UninstallDisplayIcon`), `LICENSE.txt`, `THIRD_PARTY.md`, and `User Guide.md`.

### Linux packages (`packaging/linux/`)
- `split-mix.desktop`, `build-deb.sh` (Debian/Ubuntu `.deb` with `1024x1024` and `32x32` hicolor icons, `libasound2t64 | libasound2`, `libxrender1`, explicit `chmod 755`/`644`, `dpkg-deb --root-owner-group`), and `build-tarball.sh` (portable `.tar.gz` with strict-arg `install.sh` and `uninstall.sh` supporting user and `--system` installs while preserving presets).

### CI and release workflows
- `.github/workflows/build.yml` (commit `52e30e2`): switched to manual `workflow_dispatch` with `platforms` selector (default `windows-linux`) while the repo is private so `NoiseMeldOrg` stays within its 3,000 monthly private Actions minutes (2,723 / 3,000 used until Jan 1, 2027).
- `.github/workflows/release.yml`: manual `workflow_dispatch` restricted to `main`, all actions pinned to full commit SHAs, passwordless Azure Artifact Signing OIDC on Windows (no `environment:`, no job-level `AZURE_*` env vars), upfront semver + `VERSION` file validation via safe `env:` bindings, full install/reinstall/validator/uninstall/preset-survival qualification on Windows, Linux (`.deb` and `.tar.gz`), and macOS (`.pkg` + receipts + `auval` + Rosetta `auval` + `pluginval`), `SHA256SUMS.txt` generation, and opt-in `--draft` GitHub Release.

## Local verification (macOS, 2026-12-05)

- `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel`: clean universal build (`arm64` + `x86_64`) at `1.0.0`.
- `ctest --test-dir build --output-on-failure`: 4/4 passed (`engine`, `ui`, `host`, `parameter_list`), and `ui`, `host`, `parameter_list` re-passed after the `src/ui/Links.h` update.
- `scripts/install-local.sh` + `scripts/check-local.sh`: `pluginval` strictness 10 (VST3 and AU) + `auval` + VST3 validator all passed.
- `python3 packaging/verify-artifacts.py --platform macos --build-dir build --version 1.0.0`: `ALL ARTIFACT CHECKS PASSED`.
- `packaging/macos/package.sh --build-dir build --out-dir dist --version 1.0.0 --sign-app "Developer ID Application: Bensolutions LLC (P8PLTH44DF)"`: signed all 4 bundles, 4 `SplitMixScanner` helpers, and `splitmix-ctl`, verified `TeamIdentifier`, `choices.plist` (all 5 choices), `xar` resources, and all component `.pkg` payloads cleanly (`dist/Split-Mix-1.0.0-macOS.pkg`, 61 MB).
- Static checks: `shellcheck`, `bash -n`, `python3 -m py_compile`, `ruby -ryaml`, and em/en dash scan all passed cleanly.

## CI rehearsal (Windows + Linux, run 47579283305, 2026-12-05)

- **Windows x64:** cold Release build (populated `sccache-windows-2025-release` with 517 compiled objects, 272.6 MiB), 4/4 `ctest`, `verify-artifacts.py` (all 6 PE x64 binaries + VST3 `moduleinfo.json`), Inno Setup 6 (`Split-Mix-1.0.0-Windows-x64-Setup.exe`), silent install + reinstall + preset sentinel + `splitmix-ctl.exe --help`, and `pluginval.exe` strictness 5 on installed VST3 (`SUCCESS`) all passed.
  - **Caught & fixed:** `pluginval.exe` is a Windows GUI-subsystem binary, so PowerShell started `unins000.exe` 3 s before `pluginval.exe` exited while `Split Mix.vst3` was still locked. Fixed in `.github/workflows/release.yml` by piping `pluginval.exe` to `Out-Default` and waiting for the `pluginval` process to exit before uninstalling.
- **Linux x86_64:** Ubuntu 22.04 Release build, 4/4 `ctest`, `verify-artifacts.py` (`glibc <= 2.35`, all ELF x86_64 + LV2 `manifest.ttl` + `moduleinfo.json`), `split-mix_1.0.0_amd64.deb`, and `Split-Mix-1.0.0-Linux-x86_64.tar.gz` all passed.
  - **Caught & fixed:** `container: ubuntu:22.04` defaults to `sh` (`dash`) instead of `bash`, rejecting `set -o pipefail` at the start of the qualification step. Fixed by adding `defaults: { run: { shell: bash } }` to `linux`, `macos`, and `assemble`, plus `ccache` caching (`ubuntu-22.04-release`) to speed up future Linux runs.

## Still pending Michael's go

1. Run a Windows + Linux unsigned rehearsal of `.github/workflows/release.yml` (~76 billed minutes out of 277 remaining while private).
2. Create `Developer ID Installer: Bensolutions LLC (P8PLTH44DF)` certificate in Apple Developer Portal and run local signed + notarized macOS `.pkg` build using existing `rapture-mac-notary` keychain profile (0 CI minutes).
3. Configure Azure Artifact Signing OIDC secrets and run signed Windows + Linux release, test fresh installs on Mac mini, Lenovo, and Dell, publish the Gumroad page and GitHub v1.0.0 release, and flip the repo public.
