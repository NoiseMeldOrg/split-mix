# Review: Phase 1, Foundation

**Reviewed:** 2026-12-01
**Verdict:** fail: must-fix open
**Rounds:** 1

Two small must-fixes stand between this phase and a pass: the bypass is wired to a function no DAW will call, and `THIRD_PARTY.md` misses code that JUCE builds into the plugin. Everything else holds up. The parameter list is complete and matches the PRD and the mockup, the test really guards it, and the plugin passes every validator I could run.

## What was checked

- Brief items:
  - Builds on Mac, Windows and Linux as VST3 and CLAP, AU on the Mac, LV2 on Linux: **met on the Mac** (my own build). Windows and Linux: see the GitHub run below.
  - Loads on a mono track and a stereo track: **met** as far as code and pluginval can show. `isBusesLayoutSupported` allows mono to mono, mono to stereo and stereo to stereo, and nothing else (`src/PluginProcessor.cpp:29-44`). pluginval's bus tests pass. No real mono track was tried in a DAW.
  - Automatic builds on all three systems: **met**, with path filters, cancel on a newer push, ccache and a 7 day artifact life. These keep build minutes low for a private repo.
  - Sound passes through unchanged, in mono and stereo: **met**. `passThrough` copies mono to both sides for mono to stereo and changes nothing else.
  - Standalone app builds and passes sound: **met on the Mac** (it builds; the builder's screenshot shows it open). Input starts muted, which JUCE does to stop feedback. Michael must untick it in Options.
  - Every DAW parameter exists with its final name: **met**. All 50 from the PRD's list are there: 3 levels, 3 mutes, 3 solos, 3 pans, 3 widths, Input, Output, Level match, Bypass, Amp low cut, Amp drive, Amp tone, Cab, Amp flip, Amp stereo, Room size, Room distance, Room tone, Room flip, Amp on, Room on, Room hears, Built-in amp, Built-in room, and Amp and Room knobs 1 to 8. Ranges and defaults match the PRD's locked details and `design/mockup/kit.js` (`T`, `DEF`, `toneText`, `distText`, `cutText`, `panText`, `widText`, `fmtDb`): levels 70, 60 and 35%; Input and Drive -24 to +24 dB; Output -24 to +12 dB; Low cut 20 to 500 Hz on `20 x 25^v` with 20 meaning Off; Cab 2x12; Distance 0 to 60 ms, default 9 ms (3.1 m); Size 50%; Width 0 to 150%, default 100%. See finding 3 for one name to decide now.
  - Plain window with the name, the logo and the version: **met**. pluginval's editor tests pass at strictness 10.
  - License file and list of parts from others: **not fully met**. See finding 2.
  - Nothing forbidden: **met**. No sound change, no real screen, no installer. `scripts/install-local.sh` only copies files.
- Submodules: `libs/JUCE` is at tag 9.0.6 (`654bdbc7a9`) and `libs/clap-juce-extensions` at `3837f4a6ed`, both as the brief asks.
- Real-time safety: `processBlock` and `processBlockBypassed` allocate nothing, take no lock, touch no file and log nothing. They read no parameters yet.
- State: saved as XML with `stateVersion` and `pluginVersion`. A wrong root tag is refused. A parameter missing from an old project loads its default (JUCE `juce_AudioProcessorValueTreeState.cpp:413`). The builder's decimal-comma warning for phase 2 is right: JUCE's number writer takes the global C++ locale (`juce_String.cpp:459-480`).
- Identity in `CMakeLists.txt` and in the built bundles: codes `Nmld` and `Spmx`, AU type `aumf` named "Noise Meld: Split Mix", bundle and CLAP id `com.noisemeld.splitmix`, LV2 URI `https://noisemeld.com/plugins/split-mix`, VST3 vendor "Noise Meld", version 0.1.0, Mac binary holds arm64 and x86_64. All sensible, and written down in `agent-os/product/tech-stack.md`. Making the AU a music effect now, so MIDI learn later does not change its type, is a good call.
- The test guards what it claims. I broke `src/Parameters.cpp` six ways, rebuilt only the test, ran `ctest`, and put the file back with `git checkout` each time:
  - renamed "Cab" to "Amp cab": fails;
  - changed the Room level default from 35 to 40: fails;
  - put a new Cab choice in the middle: fails;
  - added a parameter at the end without adding it to `allIdsInOrder()`: fails;
  - added a parameter at the end with version hint 1: fails on the AU order (it lands at place 48 and moves `room_pan` and `level_match`);
  - added a parameter at the end with version hint 2: passes, as it should.
  The test's AU order copies JUCE's own sort exactly (`juce_audio_plugin_client_AU_1.mm:2352-2356`, with the top bit cleared at line 2450).
- Tests: `ctest --test-dir build-review --output-on-failure` - 1 of 1 passed.
- Build: `cmake -S . -B build-review -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-review` - built with no warnings.
- pluginval 1.0.4: `pluginval --strictness-level 10 --validate-in-process "build-review/.../VST3/Split Mix.vst3"` - SUCCESS, including the editor, state, automation, thread safety, bus and fuzz tests. I did not run it on the AU, because that needs a copy in `~/Library/Audio/Plug-Ins`.
- clap-validator 0.4.1 on my CLAP build: 44 tests run, 34 passed, 0 failed, 1 warning, 9 skipped. Same as the builder's log.
- GitHub Actions, run 46805689315 for `d4f938e`: CI_RESULT
- Screens: I could not open a DAW. I checked the builder's screenshot of the standalone window (`screenshots/standalone-window.png`): the Noise Meld logo top left, the horn with its three waves in Clean, Amp and Room colors, "split mix" in Unbounded, "Version 0.1.0" in Outfit, and a one-line note at the bottom. It matches the brief.

## Findings

| # | Finding | Severity | Evidence | Status |
|---|---------|----------|----------|--------|
| 1 | Bypass is wired to `processBlockBypassed`, which no DAW will call. Split Mix has its own Bypass parameter (`getBypassParameter`), so every wrapper calls `processBlock` and leaves the bypass to it. `processBlock` never reads Bypass. Today this is harmless because both paths pass the sound through. But the log tells phase 2 to put the delay and the fade into `processBlockBypassed`, and that code would never run in a DAW. Fix: cache the Bypass parameter and handle bypass inside `processBlock`; fix the comment at `PluginProcessor.cpp:75` and the note in `log.md`. | must-fix | VST3: `juce_audio_plugin_client_VST3.cpp:3847-3852` ("processBlockBypassed should only ever be called if the AudioProcessor doesn't return a valid parameter from getBypassParameter"). AU: `juce_audio_plugin_client_AU_1.mm:2199`. LV2: `juce_audio_plugin_client_LV2.cpp:663-666` sets Bypass and calls `processBlock`. CLAP: `clap-juce-wrapper.cpp:1809, 1824` always call `processBlock`. JUCE's own doc: `juce_AudioProcessor.h:949-958`. | open |
| 2 | `THIRD_PARTY.md` misses code that JUCE compiles into the plugin. `juce_graphics` brings HarfBuzz, SheenBidi, LunaSVG, PlutoVG, libpng and libwebp. `juce_audio_formats`, pulled in by `juce_audio_utils`, brings FLAC, Ogg and Vorbis (on by default) and holds Opus code too. AGENTS.md says every part made by someone else gets a line, and the brief asks for the list to be current. Fix: list each one the build compiles, with its license file in `libs/JUCE/modules/...`. Or turn off the codecs Split Mix does not need (`JUCE_USE_FLAC=0`, `JUCE_USE_OGGVORBIS=0`, `JUCE_USE_MP3AUDIOFORMAT=0`) and list the rest. Phase 4 may want FLAC room files, so decide that first. | must-fix | `strings` on the built VST3 finds "harfbuzz" and about 100 "lunasvg" strings. License files: `juce_graphics/fonts/harfbuzz/COPYING`, `juce_graphics/unicode/sheenbidi/LICENSE`, `juce_graphics/drawables/lunasvg/LICENSE`, `.../plutovg/LICENSE`, `juce_graphics/image_formats/pnglib/LICENSE`, `.../libwebp/COPYING`, `juce_audio_formats/codecs/{ogg,vorbis,opus}/COPYING`. Defaults: `juce_audio_formats.h:75, 102, 135`. The `juce-plugin` skill lists the same set (`production-plugin-practices.md`, "Third-Party Notices"). | open |
| 3 | "Cab" is the only Amp panel parameter whose DAW name does not start with "Amp". The others are "Amp low cut", "Amp drive", "Amp tone", "Amp flip", "Amp stereo". In a DAW's list, "Cab" sits apart from them. The PRD and the mockup label say "Cab", so this is Michael's call, but names can never change after this phase. "Amp cab" would keep the group together. | nice-to-have (decide before go) | `src/Parameters.cpp:193`; `tests/parameters.golden.txt` line 25 | open |
| 4 | The rule "LV2 hosts find parameters by their place in the list" is wrong for JUCE. JUCE's LV2 wrapper names each parameter by its id. Keeping the order fixed is still right for the AU, so nothing breaks; only the reason is wrong. | nice-to-have | `juce_audio_plugin_client_LV2.cpp:152-160` (`getIri` from the parameter id); `src/Parameters.h:9`; `log.md`, "Decisions" | open |
| 5 | `log.md` is unfinished and not committed. Its "GitHub Actions" section is empty, and its "Built" line mentions fix commits that do not exist. `log.md`, `screenshots/` and two new lines in `AGENTS.md` sit uncommitted in the working tree. | nice-to-have | `git status`; `log.md` lines 3 and the last section | open |
| 6 | The Linux job builds on Ubuntu 24.04 (glibc 2.39). Its LV2, VST3 and CLAP files may not load on an older Linux, such as the Debian on the Dell, if that Debian has an older glibc. This matters for phase 6, and earlier if Michael tries a CI artifact on the Dell. Build in an `ubuntu:22.04` container then. | nice-to-have | `.github/workflows/build.yml:62-65`; `juce-plugin` skill, `platform-builds.md`, "glibc baseline" | open |

## Notes for the user

- Both must-fixes are small. The bypass fix is a few lines in `PluginProcessor.cpp`. The license fix is a few lines in `THIRD_PARTY.md`, or a choice to switch off audio file formats Split Mix does not use.
- Please decide on "Cab" or "Amp cab" (finding 3) before you say go. After this phase the name is fixed for good.
- In Reaper, the VST3 may show a long list of extra parameters named "MIDI CC 0|0" and so on. JUCE adds them because Split Mix takes MIDI, and VST3 can only pass MIDI knob moves to a plugin that way. MIDI learn in phase 5 needs them. They are not Split Mix's own 50, and Bitwig hides them.
- The standalone app starts with its input muted. Open Options and untick "Mute audio input" to hear your synth.
- Not checked by anyone yet: CLAP in Bitwig (restart Bitwig so it scans the new CLAP folder), VST3 and AU in Reaper, a real mono track, and your synth by ear. Those are the rest of the phase's "Done when" line.
- I deleted my `build-review` folder when I finished. I did not touch your DAWs or your plugin folders.
