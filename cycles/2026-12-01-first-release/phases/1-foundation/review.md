# Review: Phase 1, Foundation

**Reviewed:** 2026-12-01
**Verdict:** pass with nice-to-haves
**Rounds:** 2

Round 1 found two must-fixes: the bypass was wired to a function no DAW calls, and `THIRD_PARTY.md` missed code that JUCE builds into the plugin. Commit `2e5fe1d` fixes both, and the three smaller findings too. One nice-to-have stays open for phase 6: the Linux build's glibc baseline. The parameter list is complete and matches the PRD and the mockup, the test really guards it, and every validator passes, locally and on GitHub for Mac, Windows and Linux.

## What was checked

- Brief items:
  - Builds on Mac, Windows and Linux as VST3 and CLAP, AU on the Mac, LV2 on Linux: **met**. My own Mac build, and GitHub run 46807527694 on all three systems.
  - Loads on a mono track and a stereo track: **met** as far as code and pluginval can show. `isBusesLayoutSupported` allows mono to mono, mono to stereo and stereo to stereo, and nothing else (`src/PluginProcessor.cpp`). pluginval's bus tests pass. No real mono track was tried in a DAW.
  - Automatic builds on all three systems: **met**, with path filters, cancel on a newer push, ccache and a 7 day artifact life. These keep build minutes low for a private repo. The cancel works: the push of `2e5fe1d` cancelled the Windows job of the older run.
  - Sound passes through unchanged, in mono and stereo: **met**. `passThrough` copies mono to both sides for mono to stereo and changes nothing else.
  - Standalone app builds and passes sound: **met on the Mac** (it builds; the builder's screenshot shows it open). Input starts muted, which JUCE does to stop feedback. Michael must untick it in Options.
  - Every DAW parameter exists with its final name: **met**. All 50 from the PRD's list are there: 3 levels, 3 mutes, 3 solos, 3 pans, 3 widths, Input, Output, Level match, Bypass, Amp low cut, Amp drive, Amp tone, Amp cab, Amp flip, Amp stereo, Room size, Room distance, Room tone, Room flip, Amp on, Room on, Room hears, Built-in amp, Built-in room, and Amp and Room knobs 1 to 8. Ranges and defaults match the PRD's locked details and `design/mockup/kit.js` (`T`, `DEF`, `toneText`, `distText`, `cutText`, `panText`, `widText`, `fmtDb`): levels 70, 60 and 35%; Input and Drive -24 to +24 dB; Output -24 to +12 dB; Low cut 20 to 500 Hz on `20 x 25^v` with 20 meaning Off; Cab 2x12; Distance 0 to 60 ms, default 9 ms (3.1 m); Size 50%; Width 0 to 150%, default 100%.
  - Plain window with the name, the logo and the version: **met**. pluginval's editor tests pass at strictness 10.
  - License file and list of parts from others: **met** after round 2.
  - Nothing forbidden: **met**. No sound change, no real screen, no installer. `scripts/install-local.sh` only copies files.
- Submodules: `libs/JUCE` is at tag 9.0.6 (`654bdbc7a9`) and `libs/clap-juce-extensions` at `3837f4a6ed`, both as the brief asks.
- Real-time safety: `processBlock` allocates nothing, takes no lock, touches no file and logs nothing. It reads Bypass through an `std::atomic<float>*` from `getRawParameterValue`, cached in the constructor.
- State: saved as XML with `stateVersion` and `pluginVersion`. A wrong root tag is refused. A parameter missing from an old project loads its default (JUCE `juce_AudioProcessorValueTreeState.cpp:413`). The builder's decimal-comma warning for phase 2 is right: JUCE's number writer takes the global C++ locale (`juce_String.cpp:459-480`).
- Identity in `CMakeLists.txt` and in the built bundles: codes `Nmld` and `Spmx`, AU type `aumf` named "Noise Meld: Split Mix", bundle and CLAP id `com.noisemeld.splitmix`, LV2 URI `https://noisemeld.com/plugins/split-mix`, VST3 vendor "Noise Meld", version 0.1.0, Mac binary holds arm64 and x86_64. All sensible, and written down in `agent-os/product/tech-stack.md`. Making the AU a music effect now, so MIDI learn later does not change its type, is a good call.
- The test guards what it claims. In round 1 I broke `src/Parameters.cpp` six ways, rebuilt only the test, ran `ctest`, and put the file back with `git checkout` each time:
  - renamed "Cab" to "Amp cab": fails;
  - changed the Room level default from 35 to 40: fails;
  - put a new Cab choice in the middle: fails;
  - added a parameter at the end without adding it to `allIdsInOrder()`: fails;
  - added a parameter at the end with version hint 1: fails on the AU order (it lands at place 48 and moves `room_pan` and `level_match`);
  - added a parameter at the end with version hint 2: passes, as it should.
  The test's AU order copies JUCE's own sort exactly (`juce_audio_plugin_client_AU_1.mm:2352-2356`, with the top bit cleared at line 2450). The rename to "Amp cab" in round 2 updated one golden line, which is fine inside phase 1. The AU order golden is unchanged, since names do not affect it.
- Tests: `ctest --test-dir build-review --output-on-failure` - 1 of 1 passed (rounds 1 and 2).
- Build: `cmake -S . -B build-review -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-review` - built with no warnings (rounds 1 and 2).
- pluginval 1.0.4: `pluginval --strictness-level 10 --validate-in-process "build-review/.../VST3/Split Mix.vst3"` - SUCCESS in both rounds, including the editor, state, automation, thread safety, bus and fuzz tests. I did not run it on the AU, because that needs a copy in `~/Library/Audio/Plug-Ins`.
- clap-validator 0.4.1 on my round 1 CLAP build: 44 tests run, 34 passed, 0 failed, 1 warning, 9 skipped. Same as the builder's log, and the same as GitHub's Linux job in round 2.
- GitHub Actions, run 46807527694 for `2e5fe1d`: **success on all three jobs.** Mac 2 min 9 s, Linux 7 min 50 s, Windows 19 min 46 s. In every job the parameter test passed and pluginval said SUCCESS on the VST3. The Mac job also passed `auval` ("AU VALIDATION SUCCEEDED") and pluginval on the AU. The Linux job also passed clap-validator (34 passed, 0 failed). The older run 46805689315 for `d4f938e` had Mac and Linux green, and its Windows job was cancelled by the newer push.
- Screens: I could not open a DAW. I checked the builder's screenshot of the standalone window (`screenshots/standalone-window.png`): the Noise Meld logo top left, the horn with its three waves in Clean, Amp and Room colors, "split mix" in Unbounded, "Version 0.1.0" in Outfit, and a one-line note at the bottom. It matches the brief.

## Findings

| # | Finding | Severity | Evidence | Status |
|---|---------|----------|----------|--------|
| 1 | Bypass was wired to `processBlockBypassed`, which no DAW calls when the plugin has its own Bypass parameter. Every wrapper calls `processBlock` and leaves the bypass to it. | must-fix | Round 1: VST3 `juce_audio_plugin_client_VST3.cpp:3847-3852`, AU `juce_audio_plugin_client_AU_1.mm:2199`, LV2 `juce_audio_plugin_client_LV2.cpp:663-666`, CLAP `clap-juce-wrapper.cpp:1809, 1824`. Round 2: `processBlock` reads Bypass from a cached `getRawParameterValue` pointer with a relaxed load and has an `if (bypassed)` branch marked for phase 2's delay and fade. `processBlockBypassed` is no longer overridden, and the header says why. `log.md` tells phase 2 to work in that branch. | fixed |
| 2 | `THIRD_PARTY.md` missed code that JUCE compiles into the plugin. | must-fix | Round 2: it now lists HarfBuzz, SheenBidi, LunaSVG, PlutoVG, libpng, libjpeg and libwebp. Each license path exists in `libs/JUCE/modules/juce_graphics/` (libjpeg's terms are in `jpglib/README`, "LEGAL ISSUES"). `CMakeLists.txt` sets `JUCE_USE_FLAC=0`, `JUCE_USE_OGGVORBIS=0`, `JUCE_USE_OPUS=0`, `JUCE_USE_MP3AUDIOFORMAT=0` and `JUCE_USE_WINDOWS_MEDIA_FORMAT=0`. All five flags are real JUCE options (`juce_audio_formats.h:74-148`) and all five reach the compile of `juce_audio_formats.mm` (`ninja -t commands`). The built VST3 holds no FLAC, Vorbis, Opus or MP3 strings. | fixed |
| 3 | "Cab" was the only Amp panel parameter whose DAW name did not start with "Amp". | nice-to-have | Round 2: Michael chose "Amp cab". `src/Parameters.cpp:193` and `tests/parameters.golden.txt` line 25 both say "Amp cab". The id `amp_cab` is unchanged. `log.md` records the change from the PRD. | fixed |
| 4 | The rule "LV2 hosts find parameters by their place" was wrong for JUCE, which names LV2 parameters by id. | nice-to-have | Round 2: `src/Parameters.h:9` now gives the right reason, and `log.md` says LV2 finds parameters by id. | fixed |
| 5 | `log.md` was unfinished and not committed. | nice-to-have | Round 2: everything is committed and the working tree is clean. The "Built" line is correct. Two small edits are left: the "GitHub Actions" section still waits for the run result above, and "Phase 1 reads none" in "What the next phase needs to know" is now stale, since `processBlock` reads Bypass. | fixed |
| 6 | The Linux job builds on Ubuntu 24.04 (glibc 2.39). Its LV2, VST3 and CLAP files may not load on an older Linux, such as the Debian on the Dell, if that Debian has an older glibc. Build in an `ubuntu:22.04` container in phase 6, or earlier if Michael tries a CI artifact on the Dell. | nice-to-have | `.github/workflows/build.yml:62-65`; `juce-plugin` skill, `platform-builds.md`, "glibc baseline" | open (phase 6) |

## Notes for the user

- The phase passes review. What is left is your part of the "Done when" line: CLAP in Bitwig (restart Bitwig so it scans the new CLAP folder), VST3 and AU in Reaper, a real mono track, and your synth by ear.
- The cabinet parameter is now "Amp cab" in every DAW, as you chose. After this phase that name is fixed for good.
- In Reaper, the VST3 may show a long list of extra parameters named "MIDI CC 0|0" and so on. JUCE adds them because Split Mix takes MIDI, and VST3 can only pass MIDI knob moves to a plugin that way. MIDI learn in phase 5 needs them. They are not Split Mix's own 50, and Bitwig hides them.
- The standalone app starts with its input muted. Open Options and untick "Mute audio input" to hear your synth.
- Split Mix now reads only WAV and AIFF audio files. If phase 4 wants FLAC room recordings, turn FLAC back on and add its license line first, as `THIRD_PARTY.md` says.
- I deleted my `build-review` folder after each round. I did not touch your DAWs or your plugin folders.
