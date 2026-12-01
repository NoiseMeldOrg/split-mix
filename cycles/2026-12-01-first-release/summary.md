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
- 2026-12-01: The panels follow the sound, left to right: In, Rig, Mix, Out.
- 2026-12-01: Amp is the Noise Meld orange `#DF5F2F`, Room is the Noise Meld blue `#2F5FDF`, Clean has no color, and Solo is the Noise Meld yellow `#FFD42A` (Michael asked for the logo colors. Clean without a color keeps the palette to the brand).
- 2026-12-01: The Noise Meld logo is on the plugin, and tapping it switches light and dark (it replaces the square dot of the first mockup).
- 2026-12-01: Every main control is a DAW parameter, MIDI learn is built in, and each loaded plugin gets eight link knobs (a DAW cannot see inside a plugin that Split Mix loads).
- 2026-12-01: Timing is handled inside the plugin and reported to the DAW.
- 2026-12-01: Six phases, each with a review and Michael's go.
- 2026-12-01: The repo stays private until Michael says otherwise.

## What went wrong

- The first mix control was a blend triangle. Michael saw that it could not set all three layers to 100%. It was replaced by bars before the plan was written.
- The plan page (`prd.html`) loads its styling script without an integrity check, because that server does not allow one. The script's version is pinned instead.

## Open questions

- Built-in amp sounds: which captures ship, and who gives permission? Needed by phase 5. Phases 2 to 4 use test sounds made in house. Waiting on Michael.
- Built-in rooms: record our own, or use recordings with an open license? Needed by phase 5. Waiting on Michael.
- Windows signing: buy a certificate, or ship unsigned at first, with a Windows warning? Needed by phase 6. Waiting on Michael.
- Mac signing: which Apple Developer team signs the installer? Needed by phase 6. Waiting on Michael.
- When does the repo go public? GitHub's build time is free for a public repo and limited for a private one. Waiting on Michael.
- MIDI into an effect plugin does not work the same in every DAW. Check what Bitwig, Reaper and Logic need. For the agent in phase 5.
- JUCE 9 cannot make CLAP plugins by itself, so CLAP depends on an add-on pinned to one commit. Confirm it builds on all three systems. For the agent in phase 1.
