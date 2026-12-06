# Phase 6: Installers and release - Independent review

**Reviewer:** Separate subagent (`Phase 6 Packaging & Release Reviewer`)
**Date:** 2026-12-05
**Final verdict:** **PASS** (Round 2)

## Round 1 findings (all fixed)

1. **Must-fix #1 (Windows `pwsh` exit-code handling):** PowerShell steps in `release.yml` did not enable `$PSNativeCommandUseErrorActionPreference = $true` and did not check `Start-Process` exit codes for installer/uninstaller runs.
   - **Fix:** Added `$ErrorActionPreference = 'Stop'` and `$PSNativeCommandUseErrorActionPreference = $true` to Windows `pwsh` steps and used `-Wait -PassThru` with explicit `$ExitCode -ne 0` checks on both installer and uninstaller.
2. **Must-fix #2 (Cross-platform install qualification gaps):** Qualification needed reinstall checks, preset sentinel survival, installed-binary signature checks when `sign=true`, all 5 macOS `pkgutil` receipts, full uninstall path checks, and Linux `.tar.gz` qualification.
   - **Fix:** Added complete fresh-install, reinstall, preset-sentinel, installed-binary signature (when signed), validator (`pluginval`, `auval` + Rosetta `auval`, `clap-validator`), and full uninstall checks on Windows, macOS, and Linux (both `.deb` and `.tar.gz` with isolated `HOME` and `--typo` rejection).
3. **Must-fix #3 (Linux tarball `install.sh`/`uninstall.sh` arg parsing):** Unknown flags silently fell through to user install/uninstall.
   - **Fix:** Strictly accept only no args, `--system`, or `-h`/`--help`; exit 1 on unknown or extra arguments.
4. **Must-fix #4 (macOS `package.sh` verification hardening):** Replaced deprecated `codesign --verify --deep` with explicit verification of every inner `SplitMixScanner`, `splitmix-ctl`, and outer bundle plus `TeamIdentifier`; asserted non-empty `pkgbuild --analyze` items; rejected partial `--notary-*` flags; checked `status: Accepted` on notarytool output; eliminated `xar -tf | grep -q` `pipefail` SIGPIPE hazard; parsed recursive `choices.plist` via `plistlib` confirming all 5 choices; stripped extended attributes (`xattr -cr`, `COPYFILE_DISABLE=1`); verified all component `.pkg` payloads.
5. **Must-fix #5 (macOS CI temporary keychain cleanup):** `SIGN_KEYCHAIN` was written to `$GITHUB_ENV` only at the end of the import step, risking a leaked temporary keychain on mid-step failure.
   - **Fix:** Write `SIGN_KEYCHAIN=$kc` immediately after `security create-keychain` and fall back to `${SIGN_KEYCHAIN:-$RUNNER_TEMP/signing.keychain-db}` in the `if: always()` cleanup step.
6. **Must-fix #6 (Version input safety and upfront `VERSION` match):** Raw `${{ inputs.version }}` was interpolated inside `run:` scripts and `linux`/`macos` did not validate `inputs.version` against `VERSION` before compiling.
   - **Fix:** Passed `VERSION_INPUT` and `SIGN_INPUT` via `env:` everywhere in `run:` scripts and validated semver + `VERSION` file match up front in all 4 jobs (`windows`, `linux`, `macos`, `assemble`).
7. **Must-fix #7 (Debian `.deb` icons, `Depends`, and file permissions):** 1024px icon was placed under `256x256/apps`, `Depends:` used `libasound2` only and missed `libxrender1`, and explicit permissions were missing.
   - **Fix:** Installed 1024px and 32px icons into matching `hicolor/1024x1024/apps` and `hicolor/32x32/apps` dirs, updated `Depends:` to `libasound2t64 | libasound2` + `libxrender1`, and set explicit `chmod 755 DEBIAN` / `644` file modes.
8. **Warnings #1 to #6:** Switched `azure/artifact-signing-action` `files:` to `|-`; added `xargs -d '\n' -r sha256sum` + `test -s SHA256SUMS.txt`; set `UninstallDisplayIcon={app}\split-mix.ico` in `split-mix.iss`; fixed JSON5 trailing-comma parsing, 3-part `GLIBC_` regex, and LV2 checks in `verify-artifacts.py`; added Windows/Mac CLI path notes in `docs/user-guide.md`.

## Round 2 verification

- All 7 Must-Fix items and all addressed warnings verified cleanly across `.github/workflows/release.yml`, `packaging/macos/package.sh`, `packaging/linux/build-deb.sh`, `packaging/linux/build-tarball.sh`, `packaging/windows/split-mix.iss`, `packaging/verify-artifacts.py`, `src/ui/Links.h`, `README.md`, `docs/user-guide.md`, and `release-notes.md`.
- Static checks passed with zero errors or warnings: `shellcheck` (including extracted tarball `install.sh` and `uninstall.sh`), `bash -n`, `ruby -ryaml`, `python3 -m py_compile`, and em/en dash scan.

## Non-blocking notes for live release runs

- Watch the first signed Windows run in case `azure/artifact-signing-action` rejects `.vst3` or `.clap` extensions directly (temporary `.dll` rename workaround is documented in the signing notes), and confirm all 6 `AZURE_*` secrets are set before `sign=true`.
- `packaging/macos/logo.png` and `logo-dark.png` share the dark-squircle icon (visible in both Light and Dark Mode; optional visual polish later).
- Remember to update the `notes_file` path in `.github/workflows/release.yml` for releases after 1.0.0.

## Round 3 (2026-12-06): the dark start, Help at the first start, and the Linux menu icon

A separate reviewer agent read the uncommitted changes with the `juce-review` skill, `AGENTS.md` and `design/ui-bible.md`, and read JUCE's `PropertiesFile` source. Verdict: **pass with fixes**. It found no code fault that blocks 1.0.0.

- **Must fix, done:** the nine pictures in `resources/icons/linux/` (and the other new files) go into the commit by path. Without them the Linux job stops at the first `cp`.
- **Asked for and done:**
  - `LocalSettings::takeFirstStart` no longer reloads the whole settings file. It reads only the first start value from the file, so it cannot put another program's theme over this one without a message, and it writes nothing when another Split Mix already had the first start.
  - Tests: two settings objects on one file keep both the first start and a setting that was not saved yet; a settings folder that cannot be written gives no Help at all; the Dark choice in Settings is checked by its setting, not only by the color; one test puts the screen in a real window, so the hook in `Screen::tick` is proven (it is skipped where there is no window system).
  - `packaging/linux/build-deb.sh` stops with a clear message when an icon size is missing, and the release workflow now checks the menu entry and its icon after the install and after the removal.
  - Text: page 5 of the mockup says five states, and `design/README.md` names the first start.
- **Accepted as they are:**
  - A host that attaches the editor and destroys it unseen uses up the first start. The user then misses Help, with no harm.
  - On a first start with a project whose plugin is missing, the Help text replaces that toast. The slot still shows the missing state.
  - "Per computer" is per user account, and per container in a sandboxed host.
  - `design/mockup/shot.py` and `measure.py` still take pictures in the light theme when no theme is given.
- **Checked by the reviewer and fine:** the call from `tick` cannot come back in or dangle; no path gives Help at every start; `pluginval` in the release workflow sets parameters and never clicks, so Help over the editor cannot fail it; nothing else in the repo names the old icon paths; no parameter id, golden file or audio thread code changed.

## Round 4 (2026-12-06): the softer first start and the Linux settings folder

A second separate reviewer agent read the working tree with the `juce-review` skill and JUCE's `PropertiesFile`, VST3 and CLAP wrapper sources. The tree changed under it from the Help-mode first start to the softer text, and it reviewed the softer one. Verdict: **pass with fixes**.

- **Must fix, done:**
  - Comments in `LocalSettings` still described the dropped Help-mode design. Reworded.
  - The Bitwig cause was written down as a fact. It is not proven: a standalone window opened before Bitwig fits the same evidence. The code comment, `design/ui-bible.md`, `agent-os/product/tech-stack.md`, the log and the summary now say so. The real check is the third build in Bitwig on the Latitude, opened before any other Split Mix window.
- **Asked for and done:**
  - The two seconds now count only while the text is up. A message that takes the top sooner sends the first start back to waiting, and the text returns when the top is free.
  - A screen that finds the first start already done returns at once.
  - `firstStartPending` and `finishFirstStart` write a fresh copy of the file, not the settings in memory, so they cannot put older settings over what another Split Mix wrote.
  - Tests read the stored value itself (`firstStartDoneForTests`), and cover: a message that takes the top early, a window hidden and shown again, and two open windows on one settings object. 37 first start checks.
- **Accepted as they are:**
  - `XDG_CONFIG_HOME` is not read; the folder is always `~/.config/Noise Meld`.
  - A window that the system counts as showing for two seconds while nobody can see it still uses up the first start. That is the old fault at its worst, never more.
  - A user who closes every window within two seconds sees the text at each open.
  - The Latitude keeps the folder `~/Noise Meld` from the first two builds; it is deleted by hand.
- **Checked by the reviewer and fine:** one plugin never has two editors at once in the VST3 or the CLAP wrapper; the step function no longer calls `setHelp`, so nothing comes back in; the temporary `PropertiesFile` only reads, takes no lock and starts no timer; the nested Linux folder name works and is made on save; no other code builds the settings path by itself; `HINT0` in `kit.js` and `firstStartHint` are the same text; no parameter id, golden file or audio thread code changed.

