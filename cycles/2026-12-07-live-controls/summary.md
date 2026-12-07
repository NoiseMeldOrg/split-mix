# Live controls (version 1.1)

**Started:** 2026-12-07
**Size:** big
**Status:** Started. Steps 1 and 2 of the cycle are done (the folder and the size). It is not planned yet, and nothing is built.
**Next step:** In a fresh session, run the plan step of the `cycle-orchestration` skill. Use `brief.md` in this folder as the brain dump for the `bm-prd-creator` interview. Ask Michael only the open questions at the end of `brief.md`, one at a time, each with its recommended answer. Then write `prd.md` and one `phases/N-slug/prompt.md` per phase. Do not build in that session.

## Goal

Version 1.1 of Split Mix makes it a plugin to play, not only to set. The window gets a play strip at the bottom with A/B Morph (with a timed morph, copy and swap) and eight macro faders, and the Room send faders carry their name and value inside. It is done when 1.1 is on GitHub and Gumroad, with the quick save that is already on `main`.

The look that Michael chose is in `sketches/arrange-3-compact.png`. `brief.md` has every decision, the sizes, what the code does today, and the open questions.

## Phases

Not planned yet. This is a first outline for the plan step to confirm or change:

1. The mockup: the new layout, the three kinds of fader and the play strip, in all four looks. Michael tries it with a finger. The UI bible changes with it.
2. The layout in the plugin: the panels move and the faders are drawn the new way. No new function yet.
3. A/B Morph: "editing A or B", Copy A to B, Copy B to A, Swap, and the timed morph.
4. Macros: the eight parameters, the engine that moves the linked controls, and the way to link a control.
5. Presets, state, MIDI learn, `splitmix-ctl`, Help texts, the user guide and the store picture.
6. Release 1.1.

## Decisions

All from Michael on 2026-12-07, in one session. The pictures he saw are in `sketches/`.

- 2026-12-07: The window has two parts. On top is the sound path, left to right: In, then Amp over Room send over Room, then the display over Mix, then Out. At the bottom is one play strip. (Michael asked how to arrange it "for usage, control flow, audio flow". He said he is "not precious" about the layout of 1.0.)
- 2026-12-07: A/B Morph leaves the Amp column and goes to the left of the play strip. (It is not in the sound path. It moves everything, so it sits with the macros.)
- 2026-12-07: There are eight macros. A macro is a fader, not a tile. They sit in two rows of four at the right of the play strip, with the name and the value inside. (Michael: "I like macros as faders". Tiles made the window 36 points taller and the morph fader shorter.)
- 2026-12-07: The Clean and Amp send faders stay on one row. Their name and value go inside the fader. (Michael first chose one above the other, then changed it the same day: "even the control faders are much smaller".)
- 2026-12-07: A thick handle means sound. A thin line means control. In, Out, the mix bars and the two send faders keep the thick handle. A/B Morph and the macros show their place with a thin line at the end of the fill. (Michael's idea.)
- 2026-12-07: Where a thick handle covers a letter inside a send fader, the letter is drawn in the other color, so the text can be read at each position. (With a thick handle on a fader 150 wide, the handle hid part of "Clean".)
- 2026-12-07: A/B Morph is one long groove with A and B inside its two ends and the percent inside. The head says which side is edited ("editing B") and shows the morph time. Under the groove are three keys: Copy A to B, Copy B to A, Swap. (In 1.0, B is a copy of A only the first time. After that there is no way to copy.)
- 2026-12-07: The timed morph: a tap on A or B moves there over a set time. (For live builds, so the hands stay free.) The details are open, see `brief.md`.
- 2026-12-07: The window is 960 by 767 points at 100%, 31 taller than 1.0. A mix bar's track is 195 points long (313 in 1.0). (Michael chose this over 811 points with a track of 239.)
- 2026-12-07: A horizontal fader's track is 32 points tall (26 in 1.0).
- 2026-12-07: The size is big. (New parameters, new engine work, a new layout in four looks, and a release.)

Rejected the same day, so nobody proposes them again: a row of eight macro tiles at the top or at the bottom (the window was 919 points tall); eight tiles in two rows above the display (the mix bars were 31 points long); small macro faders above the display.

## What went wrong

- A sketch class on `.pl` is lost: `paint()` in `design/mockup/kit.js` sets `root.className` at each repaint. The sketches put their class on the mount element (`#x`).
- In a scaled page, `getBoundingClientRect` gives scaled numbers. Divide by the scale before you use them as CSS pixels.
- A new track is invisible in the Soft style until it has the pressed-in rule that every Soft track has (the two inset shadows). The Screen rule alone is not enough.
- A test where Michael plays a note: start the watch before he plays, and read the levels and the settings at the same moment. `scripts/watch-levels.py` does this.

## Open questions

They are at the end of `brief.md`, with a recommended answer for each. All wait on Michael, in the plan step.
