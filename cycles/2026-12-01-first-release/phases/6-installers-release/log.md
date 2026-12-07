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

## Where phase 6 stands (2026-12-06)

1. Done: the Windows and Linux unsigned rehearsal ran (run `47579283305`, 160 billed minutes: Windows 60 minutes at 2x, Linux 40). It failed in the install check step on both systems. The fixes are in `56b5c50` and have not run yet. The Windows cache `sccache-windows-2025-release` was saved, so the next Windows build is shorter. Linux has no release cache yet.
2. Done: `Developer ID Installer: Bensolutions LLC (P8PLTH44DF)` is in the keychain, and `dist/Split-Mix-1.0.0-macOS.pkg` is signed, notarized and stapled (`pkgutil --check-signature` and `xcrun stapler validate` pass).
3. Done: Azure Artifact Signing and the signed release run. Microsoft passed the identity check on 2026-12-06, Michael made the certificate profile `noisemeld-public`, and run `47677992962` on `fa471e4` passed: Windows in 24 minutes (warm `sccache`), Linux in 40 minutes, then the checksum job. Both install check steps that failed in the rehearsal passed, so the fixes in `56b5c50` work. The Windows installer carries the signer `CN=Bensolutions LLC, O=Bensolutions LLC, L=Claridge, ST=Pennsylvania, C=US` (read on the Mac with `packaging/windows/show-signer.py`). The run cost about $0.49 of included Actions time. All four installers and `SHA256SUMS.txt` are in `dist/release-1.0.0/`.
4. Still to do: test fresh installs on Mac mini, Lenovo and Dell, publish the Gumroad page and the GitHub v1.0.0 release, flip the repo public.

## Install test on the Latitude (Debian 13, KDE), 2026-12-06

- `split-mix_1.0.0_amd64.deb` from run `47677992962` installed through Discover. The standalone app opened and `splitmix-ctl --help` printed its help. In Bitwig Studio 6.1.7 on the Latitude, Split Mix loaded and worked as CLAP and as VST3 (Michael, 2026-12-06). LV2 was not tried (Bitwig does not load LV2; Ardour is on that PC).
- **Found:** the app menu showed two arrows, not the logo. Cause: the icon name `split-mix` (KDE takes Breeze's `split` icon first), and the big picture sat in a `1024x1024` folder that `hicolor` does not have. Proven on the Latitude with `kiconfinder6`.
- **Fix:** icon name `com.noisemeld.splitmix` in `packaging/linux/split-mix.desktop` and `packaging/linux/build-deb.sh`, nine sizes from `design/assets/make_icons.py` in `resources/icons/linux/`. A test package built on the Latitude with the changed script has all nine pictures, a valid desktop file, and the same program files.
- The release workflow now checks the menu entry and its icon after the install and after the removal.

## Two start rules added before the release (2026-12-06, Michael: "both now actually")

- **Dark at the start:** `LocalSettings::getTheme` gives dark when the settings file has no theme. A computer where the user chose a theme keeps it.
- **Help at the first start:** `LocalSettings::takeFirstStart` (key `firstStartDone`, written at once) and `Screen::firstShown`, which `Screen::tick` calls the first time the screen is in a window that shows. The help text now ends "Tap ? to leave."
- **Mockup first:** `kit.js` starts dark, page 5 shows the first start, page 2 keeps its light picture. Then the plugin, the tests, `design/ui-bible.md` ("The start look", "The first start"), `docs/user-guide.md` and `docs/architecture.md`.
- **Checks on the Mac mini:** `SplitMixUiTests` 353 of 353 (14 new or changed), `ctest` 4 of 4, and `pluginval` strictness 10 on the new VST3 with the first start still unused: it passed, and the settings file then held `firstStartDone`. The AU, `auval` and the installed copies were not checked again here, because Bitwig was running a Split Mix on this Mac. They are checked in the Mac install test with the signed package.
- **A test that did not work:** starting the standalone app from the build folder by script showed no window and wrote no settings (most likely the microphone question behind a full screen app). The real window test in `SplitMixUiTests` and the `pluginval` run cover the same thing.
- **Review:** round 3 in [review.md](review.md), pass with fixes, all done.
- **The second build of 1.0.0 (2026-12-06), from `c96c558`:**
  - Windows and Linux: release run `47691798465` passed (Windows 21 minutes, Linux 15 with its cache, then the checksum job). The Windows installer carries the signer Bensolutions LLC. The `.deb` holds the nine icon sizes and `Icon=com.noisemeld.splitmix`.
  - Mac: `packaging/macos/package.sh` with `--sign-app`, `--sign-installer` and `--notary-profile rapture-mac-notary`. Apple accepted it, and it is stapled (`spctl`: Notarized Developer ID). `productsign` stopped at a keychain password box until Michael clicked **Always Allow**, so a build run by an agent waits there for him the first time.
  - The four files and a new `SHA256SUMS.txt` are in `dist/release-1.0.0/` (134,986,961 bytes for the four). The first build is kept in `dist/release-1.0.0-first-build/`. The new Windows and Linux files are on the two test drives.
- The second build was not uploaded to Gumroad: its install test found two more things (next part).

## The install test of the second build, and the third build (2026-12-06)

- **Latitude, second build:** the menu shows the logo. But Michael saw **no** Help at the first open in Bitwig, though the settings file held `firstStartDone`. In the standalone app on the same PC, with a throwaway home folder, Help was on at the first start and off at the second, so the code worked. Two causes fit what he saw, and neither is proven: Bitwig makes the plugin window, throws it away and makes it again, so a window nobody saw used up the first start; or the standalone app, opened to look at the menu icon, had the first start before Bitwig did.
- **Also found there:** on Linux the settings sat in `~/Noise Meld`, straight in the home folder. JUCE puts `folderName` there.
- **Michael's choices:** move the Linux folder now ("Do A"), and, after asking for an honest view of the late changes, a softer first start ("b"): no Help mode at the first start, only one short text at the top for ten seconds, with the controls working at once. The Mute help text stays as it is (one text for all three `M` keys, by design).
- **What changed for the third build:**
  - `Screen::firstStartStep`: on a pending first start, a window that shows gets the text `New here? Tap ? and point at anything to read what it does.` in the top toast. The first start is done after the text was up for two seconds on a window that shows, so a thrown-away window cannot use it up. The text stays ten seconds, waits for another message, and gives way to a newer message or to Help.
  - `LocalSettings::firstStartPending` and `finishFirstStart` replace `takeFirstStart`.
  - `src/SettingsFolder.h`: one function for the settings folder, used by the settings, the MIDI map and the plugin list. Linux: `~/.config/Noise Meld`.
  - The Help intro text is back to "Tap ? again to leave."
  - Mockup first (`kit.js`: `HINT0`, `firstStart`; page 5), then the plugin, the tests, `design/ui-bible.md`, `docs/user-guide.md`, `agent-os/product/tech-stack.md`.
- **Checks on the Mac mini:** `SplitMixUiTests` 368 of 368, `ctest` 4 of 4, `pluginval` strictness 10 on the new VST3 with the first start still open (it passed, and the settings file then held `firstStartDone`).
- **The third build of 1.0.0 (2026-12-06), from `a44762c`:** release run `47699901031` passed (Linux 17 minutes, Windows 32, then the checksum job); the Windows installer carries the signer Bensolutions LLC; the `.deb` holds the nine icons and the first start text. The Mac `.pkg` from `packaging/macos/package.sh` is notarized and stapled (`spctl`: Notarized Developer ID), with no keychain question this time. The four files and `SHA256SUMS.txt` are in `dist/release-1.0.0/` (134,996,961 bytes for the four); the earlier builds are kept in `dist/release-1.0.0-first-build/` and `dist/release-1.0.0-second-build/`. The Windows and Linux files are on the two test drives.
- **The Latitude test of the third build (2026-12-06, evening):** Michael installed the `.deb` over the second build and opened Split Mix in Bitwig first. He saw the first start text in the plugin window in Bitwig. This is the first proof of the first start in a real DAW. Checked over ssh after that: `/usr/bin/split-mix` is the third build, `~/.config/Noise Meld/Split Mix.settings` is new and holds `firstStartDone` = 1, and the old `~/Noise Meld` folder is still there (not used any more).
  Michael also confirmed that the dark look is the start look and that the text went away.
- **The Windows test of the third build (2026-12-06, evening):** Michael ran the installer on the Windows PC and reported "windows worked the same". Checked on the PC's drive from the Mac: the VST3, the CLAP, `Program Files\Noise Meld\Split Mix` and the Start menu entry are there with the time of the install, and the settings file in `AppData\Roaming\Noise Meld` now holds `firstStartDone` = 1. That PC had a settings file from a test earlier the same day with the light look saved, so it is not a proof of the dark start look on Windows; the Latitude is. He did not say whether the SmartScreen box showed or what the publisher line said; the signer was checked on the file itself (`packaging/windows/show-signer.py`).
- **The Mac test of the third build (2026-12-06, evening):** Michael quit Bitwig and installed `dist/release-1.0.0/Split-Mix-1.0.0-macOS.pkg`. Checked after that, on the installed copies in `/Library/Audio/Plug-Ins` and `/Applications`: all five receipts say 1.0.0 with the time of the install; the VST3, AU, CLAP and app are the third build (the first start text is in them), universal (x86_64 and arm64), signed by Developer ID Application: Bensolutions LLC with the hardened runtime, and pass `codesign --verify --deep --strict` and the notarized requirement; `spctl` accepts the app as Notarized Developer ID; `auval -v aumf Spmx Nmld` succeeded; pluginval 1.0.4 at strictness 10 said SUCCESS for the installed VST3 and the installed AU. The AU run has two warnings, both older than this build (the bus setup is from phase 2): "Current program is -1" (known since phase 1) and "Disabling non-main buses failed" (the three extra outputs Clean, Amp and Room; the VST3 run does not warn).
  - pluginval used up the first start, as the tech stack note says. The settings file was copied before the checks and put back after them, so Michael still gets the first start text on the Mac. Do the same in the next install test.
  - `pkgutil --files` lists entries that start with `._` in every Split Mix receipt. They come from the build drive, which is not an Apple file system. The installer turns them into file attributes: no `._` file is on the disk after the install.
- Michael then opened Split Mix on the Mac mini: the settings file got `firstStartDone` at 19:40, after it was put back without it.
- **About the Gumroad draft:** Michael put the four files of the third build in the Gumroad draft on 2026-12-06, before these tests (the page reports 134,996,961 bytes, not published). The same evening the page was published by mistake for a few minutes (a click on "Publish and continue" while he set the seller name to "Noise Meld" and the seller picture); he unpublished it at once, and the page and the store front were checked after that: not published, not listed. To check the state without a sign-in, read `is_published` in the `data-page` JSON of `https://noisemeld.gumroad.com/l/split-mix`. Then the publish steps, each with his go.

## The release (2026-12-06, evening)

Michael said go for the release and for the public repo.

- **Before the repo went public:** `gitleaks git .` found no secret in the whole history. A search of the history for private details (private network addresses, emails, account ids, street address, phone numbers, the words for tax and identity papers) found one thing: the network addresses of the two test PCs in the phase 6 `plan.md`. They are out of the file now. They stay in the history: they are addresses inside a home network, which nobody outside can reach, and this repo is never force-pushed.
- **Added for visitors:** `CONTRIBUTING.md` (how to report a fault, ask for a feature, send a change) and `SECURITY.md` (private reports through GitHub). The README says 1.0.0 is out and points at both.
- **The release:** `gh release create v1.0.0 --target a44762c...` with `release-notes.md` and the five files of `dist/release-1.0.0/`. The tag is on the commit the installers were built from; later commits changed only notes, store art and help files.
- **Public:** `gh repo edit NoiseMeldOrg/split-mix --visibility public --accept-visibility-change-consequences`.
- **Checked as an outside visitor (no sign-in):** the repo, releases, issues and raw README pages answer 200; all four installers download from the release and match `SHA256SUMS.txt`; `git ls-remote` shows `main` and `v1.0.0`.
- **Repo settings after that:** private vulnerability reporting on (`SECURITY.md` needs it), secret scanning and push protection on, the home link set to the Gumroad page, ten topics.
- **Gumroad:** Michael clicked Publish. Checked on the page with no sign-in: `is_published` is true, four files, 134,996,961 bytes, $0 or more with $15 suggested, seller "Noise Meld", and the store front lists Split Mix.
- **How the public repo is protected (checked and set 2026-12-06):** only the `NoiseMeld` account can write. On `main`, force-pushes and deletion are off, now for the owner too (`enforce_admins`). A ruleset, "Release tags stay put", stops a `v*` tag from being moved or deleted. Both workflows start by hand only, so a pull request from a stranger runs nothing and reaches no secret; the default workflow token can only read. Secret scanning, push protection, Dependabot alerts and private vulnerability reports are on. Not checked, because only Michael can see it: two-step sign-in on the `NoiseMeld` account. Not turned on: immutable releases (a choice for later).
- **Where the installers are:** on the GitHub release and on Gumroad, the same four files. This is Michael's decision of 2026-12-02. At each new version, put the same files in both places.
- **For the next build:** the user guide now names the source code address.

