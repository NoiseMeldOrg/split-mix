# Split Mix first release

**Started:** 2026-12-01
**Size:** big
**Status:** Phase 2 built and reviewed (pass with nice-to-haves, 2 rounds). Waiting for Michael's go and his answer on a Quality setting.
**Next step:** Michael says go, fix first, or stop, and answers the Quality question (see phase 2's `log.md`, "Aliasing"). On go, in a fresh session in this repo, say "review the newest cycle and start phase 3".

## Goal

Ship version 1.0 of Split Mix: a free, open source plugin for Mac, Windows and Linux that plays one synth clean, through an amp and through a room, with three mix bars. Done means installers on the GitHub releases page, and a fresh install that works on the Mac mini, the Lenovo and the Dell.

## Phases

1. [Foundation](phases/1-foundation/) - done ([log](phases/1-foundation/log.md), [review](phases/1-foundation/review.md))
2. [Sound engine](phases/2-sound-engine/) - built, reviewed, waiting for go ([log](phases/2-sound-engine/log.md), [review](phases/2-sound-engine/review.md), [aliasing pictures](phases/2-sound-engine/aliasing/))
3. [The screen](phases/3-the-screen/) - not started
4. [Your own plugins and files](phases/4-your-own-plugins/) - not started
5. [Presets, MIDI and settings](phases/5-presets-midi-settings/) - not started
6. [Installers and release](phases/6-installers-release/) - not started

The plan is `prd.md`. `prd.html` is the same plan as a page for Michael to read: `open cycles/2026-12-01-first-release/prd.html`.

## Decisions

- 2026-12-01: The name is Split Mix, and the logo is a loudspeaker horn with three sound waves (the name of a Never Let Me Down Again 12 inch mix, and the horn from the 1987 sleeves).
- 2026-12-01: Free and open source under AGPLv3 (JUCE is free for a closed product only when the business earns under $20,000 a year. Open source costs nothing, and a JUCE license can be bought later for a paid version).
- 2026-12-01: Built with JUCE (it is the only framework that loads other plugins on all three desktop systems).
- 2026-12-01: Version 1 is VST3, AU and CLAP on Mac, Windows and Linux, with installers. Pro Tools and iPad come later (Pro Tools needs paid signing, and Apple does not let an iPad plugin load other plugins).
- 2026-12-01: The mix control is three bars that follow a touch and a sweep, not a triangle (a triangle only sets the balance, so the three could never all be at 100%).
- 2026-12-01: Mute and Solo sit under each bar (Michael asked for them near the touch controls).
- 2026-12-01: Level match is on by default and has a switch. Each layer keeps its own level, and Level match holds the output loudness (Michael wants the level to stay the same however the mix moves).
- 2026-12-01: Input and Output gain, each with a meter (Michael asked for both).
- 2026-12-01: A neural amp and a room are built in and are the default (the plugin works with nothing else installed).
- 2026-12-01: Either slot can also hold the user's own plugin, an amp capture file or a room recording (the first idea for the plugin).
- 2026-12-01: The panels follow the sound, left to right: In, Rig, Mix, Out. (Updated the same day: Rig became an Amp panel above a Room panel.)
- 2026-12-01: Amp is the Noise Meld orange `#DF5F2F`, Room is the Noise Meld blue `#2F5FDF`, Clean has no color, and Solo is the Noise Meld yellow `#FFD42A` (Michael asked for the logo colors. Clean without a color keeps the palette to the brand).
- 2026-12-01: The Noise Meld logo is on the plugin, and tapping it switches light and dark (it replaces the square dot of the first mockup).
- 2026-12-01: Every main control is a DAW parameter, MIDI learn is built in, and each loaded plugin gets eight link knobs (a DAW cannot see inside a plugin that Split Mix loads).
- 2026-12-01: Timing is handled inside the plugin and reported to the DAW.
- 2026-12-01: Six phases, each with a review and Michael's go.
- 2026-12-01: The repo stays private until Michael says otherwise. (Replaced the same day by the public rule below.)
- 2026-12-01: Version 1 also ships as a standalone app (Michael asked for it. JUCE makes it from the same code, and it is the first step toward the iPad app).
- 2026-12-01: The Windows installer is signed at launch, through Azure Artifact Signing (about $9.99 a month. It shows the business name and works while the repo is private. SignPath is free, but it shows its own name and needs a public project first).
- 2026-12-01: Signing is set up in phase 6. The repo goes public once the Mac and Windows installers are signed and the plugin works (Michael's rule).
- 2026-12-01: Split Mix is free, with a support link in the About box and the README, and no pay box (Michael chose a donate link over pay what you want).
- 2026-12-01: Input is split in two. Input trims the whole plugin before the split, and Amp drive pushes only the amp. The In and Out meters get clip lights (with one Input control, pushing the amp also changed the clean level).
- 2026-12-01: With Level match on, the output is as loud as the input after the Input trim.
- 2026-12-01: The room's feed is pre-fader: the room hears the amp before the Amp bar. A chip between the two slots says so, and a tap on it adds the clean sound (Michael asked for this to be clear on the screen).
- 2026-12-01: The amp and the room each get a panel with three controls. Amp: Drive, Tone and Cab. Room: Size, Distance and Tone. Drive moved out of the In column (Michael expected controls for the amp sim, the cab and the reverb, and Drive belongs with the amp).
- 2026-12-01: Cab is a speaker cabinet stage after the amp, so the built-in amp voices are captures of the amp alone. Loading the user's own amp plugin turns Cab off (most amp plugins have their own cabinet).
- 2026-12-01: Mute and Solo change only the mix, and stay under each bar. The Amp and Room panels each get a real on and off switch in place of the small dot. Off stops that processor, and its bar says Off. With the Amp off, the room hears the clean sound (Michael asked how these should work. Mix buttons and processor switches do different jobs, so they look different).
- 2026-12-01: The third layer keeps the name Room, not Space (it is the engineer's word for a room microphone, and it fits the story: clean, amp, room).
- 2026-12-01: An independent reviewer checked the mockup and found 15 problems. Michael asked for all of them to be fixed in the mockup before any code. The review and the list of fixes are in `design/reviews/`.
- 2026-12-01: Touch rules from the review: everything tappable is at least 44 points tall; only a bar's track takes a touch; the first 10 points of movement decide between one bar and a sweep; reset is a double tap on the name under a bar; press and hold opens a sheet with exact steps and MIDI learn. They are in `design/README.md` and in the PRD's locked details.
- 2026-12-01: The name "split mix" moved into the header row, and its own band is gone (it frees height for bigger touch targets).
- 2026-12-01: Oversampling: no setting for now. Phase 2 measures the false tones (aliasing) of the built-in amp at high Drive. If they are a problem, version 1 gets one simple Quality setting, Normal or High (Michael chose to measure first. A neural capture works at one fixed rate, so it cannot simply be run faster, and a setting costs computer power and adds delay).
- 2026-12-01: Level match never changes Input or Output. They are plain volume controls, and with both at 0 dB the plugin is as loud as when it is bypassed (if Level match cancelled Input, Input would do the same job as Drive).
- 2026-12-01: Level match holds still for Mute and Solo, so a soloed layer is heard at its real level in the mix. It does make up the loudness for a bar at 0 or a panel that is switched off (Mute and Solo are for checking, and the level must not jump at each tap).
- 2026-12-01: Michael asked what people would complain is missing, and then asked for all of it in version 1. Added: Flip for the Amp and the Room, a Low cut before the amp, the user's own cab file, the amp in mono or stereo, Pan and Width for each layer, a bypass that stays in time, undo and redo, A and B compare, Help mode, the LV2 format on Linux, presets as files, a way to uninstall, and a Check for updates link.
- 2026-12-01: Split Mix works on a mono track and on a stereo track. The meters show one bar for a mono sound and two for stereo (two equal bars for a mono sound would mislead).
- 2026-12-01: The header holds Undo, Redo, A and B, Help, Settings and Bypass. Save moved into the preset list, and About opens from the name "split mix" and from Settings (to make room in one row).
- 2026-12-01: The name under a bar is a button that opens the layer's sheet, with level, pan, width, reset and MIDI learn. It replaces the double tap on the name. A long touch on a bar's track never opens a sheet (a held finger on the main control must not pop a sheet by accident).
- 2026-12-01: The plan stays at six phases. Phases 2, 3 and 5 are bigger now.
- 2026-12-01: Pro Tools and iPad are not in version 1. They are on a "Possibly later" list in `agent-os/product/roadmap.md`, with what each one would need. Michael has not decided on them, so ask him before any work on either. (He first said to forget both, then said they can be on the possibly later list.)
- 2026-12-01: Users can load their own amp captures and room recordings, so the built-in set can stay small and be made in house (permission is needed only for sounds inside the installer).
- 2026-12-01 (phase 1): Pinned JUCE 9.0.6 and clap-juce-extensions `3837f4a6ed`. The identity is fixed for good: `com.noisemeld.splitmix`, codes `Nmld` and `Spmx`, AU type `aumf` (MIDI input from day one, for MIDI learn), LV2 URI `https://noisemeld.com/plugins/split-mix`. Written in `agent-os/product/tech-stack.md`.
- 2026-12-01 (phase 1): The 50 DAW parameters are fixed in `src/Parameters.cpp`, and `ctest` guards them and the AU order Logic sees. A new parameter goes at the end with a higher version hint. Cab has a fifth choice, "Your cab file".
- 2026-12-01 (phase 1): The cabinet parameter's DAW name is "Amp cab", next to the other Amp parameters. The screen label stays "Cab" (Michael's choice).
- 2026-12-01 (phase 1): Split Mix reads only WAV and AIFF files. Other audio formats are off until a phase needs one and its license is listed.
- 2026-12-01: Michael said go on phase 1, with its open "Done when" checks (CLAP in Bitwig, Reaper, a mono track, his synth by ear) still his to do.
- 2026-12-01: Michael also likes the look of two plugins: SAWW by Syndicate Audio (with deadmau5) and Generate by Newfangled Audio. Both are installed on the Mac mini. Later the same night he added a third for theming: Tim Exile's Finalist 2. They are inspiration for phase 3, not a change to the locked mockup: show Michael anything worth borrowing as a mockup change first. Do not copy any one's look.
- 2026-12-01 (phase 2): The built-in amp converts the sample rate when the DAW is not at 48 kHz: no delay at 48 kHz, 27 samples at 44.1 kHz, reported to the DAW, with the clean sound waiting (Michael's choice). This changes the locked detail "the built-in amp adds no delay" to "at 48 kHz".
- 2026-12-01 (phase 2): Each extra output carries exactly what its layer adds to the main mix, after its bar, Pan, Width, Mute, Solo, Level match and Output (Michael's choice).
- 2026-12-02 (phase 2): Level match measures slowly (3 s) and predicts the mix sample by sample from the bars and from each amp voice's measured level curve, so bar and Drive moves are matched at once and it never pumps. The method is in `agent-os/product/tech-stack.md`.
- 2026-12-02 (phase 2): Test sounds are made in house by `tools/test-sounds/` (a test amp written in code, captured with the NAM trainer; rooms and cabinets made by code). Listed in `design/content-permissions.md`.
- 2026-12-01 (phase 1): Two JUCE skills were installed for this repo: `juce-plugin` (a guide) and `juce-review` (a check used in every phase review). `AGENTS.md` says so.

## What went wrong

- Phase 2: the plugin crashed on load in pluginval ("No config parser registered for architecture: WaveNet") while the engine tests passed: JUCE puts plugin code in a static library and the linker dropped NAM's self-registering files. Always run pluginval on the plugin. Fixed in `BuiltInSounds.cpp`.
- Phase 2: the first in-house test amp got louder faster than its input (clippers too far off centre), so a trained voice was 40 dB too loud at full Drive. Check a test amp's level curve before training (about an hour per round).
- Phase 2: Level match went through three designs. A fast average pumped; Drive as a plain gain dropped 10 dB on a crunchy amp (found by the reviewer). Measuring each voice's level curve fixed it.
- Phase 2: the Windows build broke on windows.h's `min` and `max`; `NOMINMAX` fixed it. Mac and Linux builds do not catch this.
- Phase 2: the NAM trainer ignores Ctrl+C while it trains on the GPU. Let it finish.

- Phase 1: the first review found the bypass wired to `processBlockBypassed`, which no DAW calls when a plugin has its own Bypass parameter, and a parts list missing code that JUCE builds in. Both were fixed before the gate. Read `juce-review` and the JUCE wrappers before trusting a JUCE callback.
- Phase 1: a screenshot command that asked the standalone app to come to the front hung for two minutes, because the app waited on macOS's microphone question. Look on both displays for a system question first.
- Phase 1: Bitwig did not list the new CLAP, because `~/Library/Audio/Plug-Ins/CLAP` did not exist when it started. Making a test track in Bitwig also took the record arm from Michael's track; it was set back. Both are in the `bitwig-control` skill now.

- The second mockup left out the amp, cab and reverb controls, and put Amp drive in the In column, away from the amp. Michael caught both. The Amp and Room panels fixed it before any code was written.
- The first notes said the studio trick came from the late 1980s. The sources say 1983 and 1984, with the engineer Gareth Jones. The docs are fixed, and the story with its sources is in `agent-os/product/background.md`.
- The mockup had touch faults that only a separate reviewer found: a tap beside a bar wiped its level, a drag slipped into the next bar, and a long plugin name pushed the Out panel off the window. Get an independent review before a design is called locked.
- The saved design pages showed the system font, because the build script put the font import after other rules. The fonts are now inside the pages.
- The first plan said the Pro Tools kit does not fit an open source license and needs paid signing. That was wrong. The kit allows GPLv3, and the signing tools are free. The real cost is Avid's approval and a physical iLok key.
- The first mix control was a blend triangle. Michael saw that it could not set all three layers to 100%. It was replaced by bars before the plan was written.
- The plan page (`prd.html`) loads its styling script without an integrity check, because that server does not allow one. The script's version is pinned instead.

## Open questions

- Phase 1 "Done when" items only Michael can check: CLAP in Bitwig (restart Bitwig once so it scans the new CLAP folder), VST3 and AU in Reaper, a mono track, and his synth by ear through the plugin and the standalone app (no audio interface was connected on 2026-12-01). Install the latest build with `scripts/install-local.sh` after `cmake --build build`.
- The standalone app can start with a buffer of 0 samples and no sound, when the input and output are two devices. A JUCE 9.0.6 quirk; see the phase 1 log, "Known problems". For the agent in phase 3.
- Saved state and a decimal-comma locale: JUCE can misread `0,7` as 0. For the agent in phase 2 (see the phase 1 log).
- The Linux build runs on Ubuntu 24.04, so its files may not load on an older Linux such as the Dell's Debian. Build in an `ubuntu:22.04` container. For the agent in phase 6.
- Reaper may show many "MIDI CC" parameters on the VST3. JUCE adds them because Split Mix takes MIDI. Phase 5 decides whether MIDI learn needs them.

- Quality setting: the phase 2 measurement is in its `log.md` ("Aliasing"). False tones are 50 dB or more down for normal synth notes, and −16 to −30 dB for very high, bright notes at full Drive. The builder recommends no setting in version 1 and a new measurement with the final captures in phase 5. Waiting on Michael.
- Level match after a Cab or Tone change on a pushed amp takes a few seconds to settle (up to −6 dB at first for Cab off at Drive +24). Fix later by measuring a curve per cabinet and counting the Tone filter. For phase 3 or 5; Michael may hear it first.
- Phase 3 needs In and Out meters with clip lights; the engine has no meters yet (see the phase 2 log).
- Real touch, the cost of the shadows in JUCE, sharp text at 75% and keyboard focus in a DAW are untested. For the agent in phase 3.
- Built-in amp sounds: which captures ship, and who gives permission? Needed by phase 5. Phases 2 to 4 use test sounds made in house. Waiting on Michael.
- Built-in rooms and cabinets: record our own, or use recordings with an open license? Needed by phase 5. Waiting on Michael.
- Azure Artifact Signing: Michael opens the Azure account and passes Microsoft's identity check, which takes a few business days. Which business name signs? Start at the beginning of phase 6. Waiting on Michael.
- Mac signing: which Apple Developer team signs the installer? Needed by phase 6. Waiting on Michael.
- Which service takes the gifts for the support link (for example GitHub Sponsors, Ko-fi or Patreon)? Needed by phase 5. Waiting on Michael.
- The repo is private until phase 6, and a private repo has limited build time on GitHub. Only code changes start a build; a full run costs about 2 Mac, 20 Windows and 8 Linux minutes (more when ccache is empty). Watch the minutes.
- MIDI into an effect plugin does not work the same in every DAW. Check what Bitwig, Reaper and Logic need. For the agent in phase 5.
