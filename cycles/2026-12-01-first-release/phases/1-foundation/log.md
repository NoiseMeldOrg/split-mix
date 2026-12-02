# Phase 1 log: Foundation

**Built:** 2026-12-01. First commit `d4f938e`; review fixes in the commit after it.

## What's new in the plugin

- Split Mix loads in a DAW as VST3, CLAP and AU on the Mac. It also builds as LV2 on Linux, and as a standalone app.
- It loads on a mono track and on a stereo track. The sound passes through unchanged.
- The DAW shows all 50 Split Mix parameters, with their final names. They do nothing yet.
- The window is plain: the Noise Meld logo, the Split Mix horn, the name and the version.
- The standalone app opens. macOS asks once for microphone access. Its test tone plays once a buffer size is picked (see "Known problems").
- Each code change is built and checked on Mac, Windows and Linux by GitHub.

## What was built

| Part | Files |
|---|---|
| Build | `CMakeLists.txt` (one target, all formats, version from `VERSION`), `libs/JUCE` (9.0.6), `libs/clap-juce-extensions` (commit `3837f4a6ed`) |
| Parameters | `src/Parameters.h`, `src/Parameters.cpp`: the 50 parameters, their value text, and the rules for changing them |
| Processor | `src/PluginProcessor.h/.cpp`: the buses, the pass-through, bypass, state save and load |
| Window | `src/PluginEditor.h/.cpp`: the plain window. `drawHorn` draws the horn from `IC.logo` in `design/mockup/kit.js` |
| Assets | `resources/fonts/` (Outfit 400, 500, 600 and Unbounded 300, as TTF, with their OFL files), `resources/images/noise-meld-logo.png` |
| Test | `tests/ParameterListTest.cpp`, `tests/parameters.golden.txt`, `tests/au-order.golden.txt`, run by `ctest` |
| Automatic builds | `.github/workflows/build.yml` |
| Install by hand | `scripts/install-local.sh` (Mac) |
| Docs | `THIRD_PARTY.md`, `agent-os/product/tech-stack.md`, `README.md` |

## Checks run

| Check | Result |
|---|---|
| Mac build (Ninja, Release, arm64 and x86_64) | Builds with no warnings. 2 min 39 s from clean on the Mac mini. |
| `ctest --test-dir build` | 1 of 1 passed: 50 parameters, and the AU order. |
| AU order in the test against the real AU (`auval -v aumf Spmx Nmld`, 50 names in order) | Same 50 names in the same order. |
| pluginval 1.0.4, strictness 10, VST3 and AU, with the GUI tests | Both SUCCESS. The AU gives one warning: "Current program is -1". |
| `auval -v aumf Spmx Nmld` | AU VALIDATION SUCCEEDED |
| clap-validator 0.4.1 on the CLAP | 34 passed, 0 failed, 9 skipped, 1 warning (random bytes loaded as state without a crash; JUCE's state loader returns nothing, so it cannot say no). |
| Bitwig 6.1.7, VST3, in Michael's project `synth-amp-room` on a test track with Polymer | Loads. Bitwig lists 49 parameters with the right names, values and text; the 50th, Bypass, is Bitwig's own device on and off. Meter peak 60 of 128 with Split Mix on, and 61 with it off, so the sound is unchanged within the meter's step. The test track was deleted afterwards. |
| Standalone app | Opens and shows the plain window (`screenshots/standalone-window.png`). Michael allowed microphone access. At the first start the buffer size was 0 samples and the Test button made no sound; at 128 samples the test tone played. No audio interface was connected, so the input was not tried. |
| GitHub Actions run for `d4f938e` | See the end of this log. |

## Not checked by the builder

- **CLAP in Bitwig.** Bitwig did not list the CLAP. The folder `~/Library/Audio/Plug-Ins/CLAP` did not exist when Bitwig started, and Bitwig scans it only at start. Restart Bitwig to see it.
- **Reaper (VST3 and AU).** The `bitwig-control` skill does not work in Reaper. Michael checks Reaper.
- **Mono track in a DAW.** The mono layouts pass pluginval's bus tests. A real mono track was not tried in Bitwig, because Bitwig tracks are stereo.
- **Sound by ear.** The Done line asks for Michael's synth. No audio interface was connected to the Mac mini on 2026-12-01.

## Known problems

- **The standalone app can start with a buffer of 0 samples, and then makes no sound.** Seen on the first start with the input and the output on two different devices (Teams audio in, Mac mini Speakers out). JUCE 9.0.6 joins two devices into one combined device. Its buffer range is read as 0 to 0 at that moment, so JUCE picks 0 (`libs/JUCE/modules/juce_audio_devices/native/juce_CoreAudio_mac.cpp`, `getAvailableBufferSizes` and `getDefaultBufferSize` of the combined device). Picking 128 by hand fixes it. Phase 3 builds the app's audio settings: give the app a safe default buffer (for example 256) on the first start, and check that the number is never 0.

## Decisions the PRD did not settle

- **MIDI input is on from day one.** On the Mac the AU is a music effect (`aumf`). Phase 5 adds MIDI learn, and changing the AU type later would make Logic and Reaper lose the plugin in saved projects.
- **Identity:** bundle id and CLAP id `com.noisemeld.splitmix`, codes `Nmld` and `Spmx`, LV2 URI `https://noisemeld.com/plugins/split-mix`. Written in `tech-stack.md`.
- **Cab has a fifth choice, "Your cab file".** Adding a choice later would move every automation lane on Cab.
- **Built-in amp and Built-in room have six choices each,** with the working names. The names can change. More voices go at the end.
- **The parameter order is fixed**, and **a new parameter needs a higher version hint** (Logic finds AU parameters by place in a list sorted by hint). The test guards both. The rules are at the top of `src/Parameters.h`. (LV2 finds parameters by id, not by place, as the review showed.)
- **The cabinet parameter is named "Amp cab"** in the DAW, next to the other Amp parameters. Michael chose it on 2026-12-01. The screen label stays "Cab".
- **Bypass is handled in `processBlock`.** Split Mix has its own Bypass parameter, so no DAW calls `processBlockBypassed`.
- **Audio files: only WAV and AIFF.** FLAC, Ogg Vorbis, Opus, MP3 and Windows Media are off in `CMakeLists.txt`. Phase 4 turns FLAC on only if room files need it, with a line in `THIRD_PARTY.md`.
- **`getNumPrograms()` stays 1.** With more, the VST3 adds a Program parameter to the list.
- **CLAP parameter values are normalized** (clap-juce-extensions' default). Turning on "Use JUCE parameter ranges" later would break CLAP automation.
- **Value text follows the mockup** (`toneText`, `distText`, `cutText`, `panText`, `widText`), with a plain minus sign for DAWs.
- **Low cut is 20 to 500 Hz on the mockup's log scale; the bottom value, 20 Hz, means Off.**
- **macOS 11 or newer**, one file for Apple silicon and Intel.
- **The standalone app keeps JUCE's "Mute audio input" on at the first start.** It stops feedback through the speakers. Untick it in the app's Options to hear the input.
- **The fonts are TTF files cut from Google's variable fonts.** JUCE cannot read the mockup's WOFF2 files.

## What the next phase needs to know

- Read parameters in `processBlock` through `getRawParameterValue()` pointers cached in the constructor (the `juce-review` skill's rule). Phase 1 reads only Bypass, this way.
- Bypass is read in `processBlock` from a cached `getRawParameterValue` pointer. Phase 2 puts the delayed dry sound and the fade in that `if (bypassed)` branch, not in `processBlockBypassed`.
- `setStateInformation` hands the tree to `replaceState`. A host with a decimal comma in its locale could save `0,7`, and JUCE would read 0. Phase 2 ("the session saves and comes back") should read each value with a comma allowed before `replaceState`. See `references/production-plugin-practices.md` in the `juce-plugin` skill.
- The saved state has `stateVersion="1"` and `pluginVersion` on its root, for upgrades later.
- New skills on this Mac: `juce-plugin` (a full JUCE guide) and `juce-review` (a check for audio-thread and parameter mistakes). Use them.
- Build time on GitHub: the Mac job costs about ten times a Linux minute. Only code changes start a build.

## Where the work left the PRD

- The PRD names the parameter "Cab". In the DAW it is "Amp cab", by Michael's choice.
- Otherwise nowhere. Extra beyond the brief: the parameter test, and the plugin checks in the automatic builds.

## GitHub Actions

- Run 46805689315 (`d4f938e`): Mac and Linux passed. Windows was cancelled by the next push.
- Run 46807527694 (`2e5fe1d`, the review fixes): **Mac, Windows and Linux all passed.** Every job built the plugin and passed the parameter test and pluginval at strictness 5 on the VST3. The Mac job also passed `auval` and pluginval on the AU, and the Linux job passed clap-validator.
- Time per job: Windows 20 min, Linux 8 min, Mac 2 min (ccache filled by the first run).
