# Split Mix first release

**Started:** 2026-12-01
**Size:** big
**Status:** Planned. No phase has started.
**Next step:** In a fresh session in this repo, say "review the newest cycle and start phase 1".

## Goal

Ship version 1.0 of Split Mix: a free, open source plugin for Mac, Windows and Linux that plays one synth clean, through an amp and through a room, with three mix bars. Done means installers on the GitHub releases page, and a fresh install that works on the Mac mini, the Lenovo and the Dell.

## Phases

1. [Foundation](phases/1-foundation/) - not started
2. [Sound engine](phases/2-sound-engine/) - not started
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

## What went wrong

- The second mockup left out the amp, cab and reverb controls, and put Amp drive in the In column, away from the amp. Michael caught both. The Amp and Room panels fixed it before any code was written.
- The first notes said the studio trick came from the late 1980s. The sources say 1983 and 1984, with the engineer Gareth Jones. The docs are fixed, and the story with its sources is in `agent-os/product/background.md`.
- The mockup had touch faults that only a separate reviewer found: a tap beside a bar wiped its level, a drag slipped into the next bar, and a long plugin name pushed the Out panel off the window. Get an independent review before a design is called locked.
- The saved design pages showed the system font, because the build script put the font import after other rules. The fonts are now inside the pages.
- The first plan said the Pro Tools kit does not fit an open source license and needs paid signing. That was wrong. The kit allows GPLv3, and the signing tools are free. The real cost is Avid's approval and a physical iLok key.
- The first mix control was a blend triangle. Michael saw that it could not set all three layers to 100%. It was replaced by bars before the plan was written.
- The plan page (`prd.html`) loads its styling script without an integrity check, because that server does not allow one. The script's version is pinned instead.

## Open questions

- How does Level match measure loudness without pumping? For the agent in phase 2, who writes the choice in `agent-os/product/tech-stack.md`.
- After phase 2: do the measured false tones need a Quality setting? Waiting on the phase 2 log, then on Michael.
- Real touch, the cost of the shadows in JUCE, sharp text at 75% and keyboard focus in a DAW are untested. For the agent in phase 3.
- Built-in amp sounds: which captures ship, and who gives permission? Needed by phase 5. Phases 2 to 4 use test sounds made in house. Waiting on Michael.
- Built-in rooms and cabinets: record our own, or use recordings with an open license? Needed by phase 5. Waiting on Michael.
- Azure Artifact Signing: Michael opens the Azure account and passes Microsoft's identity check, which takes a few business days. Which business name signs? Start at the beginning of phase 6. Waiting on Michael.
- Mac signing: which Apple Developer team signs the installer? Needed by phase 6. Waiting on Michael.
- Which service takes the gifts for the support link (for example GitHub Sponsors, Ko-fi or Patreon)? Needed by phase 5. Waiting on Michael.
- The repo is private until phase 6, and a private repo has limited build time on GitHub. Watch the build minutes. For the agent in phase 1.
- MIDI into an effect plugin does not work the same in every DAW. Check what Bitwig, Reaper and Logic need. For the agent in phase 5.
- JUCE 9 cannot make CLAP plugins by itself, so CLAP depends on an add-on pinned to one commit. Confirm it builds on all three systems. For the agent in phase 1.
