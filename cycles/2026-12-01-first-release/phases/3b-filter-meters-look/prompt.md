# Phase 3b: Filter, meters and the look

You are entering plan mode to plan and then build phase 3b of Split Mix. Michael added this phase on 2026-12-02, at the phase 3 gate. It comes before phase 4.

## Context

- Read `AGENTS.md` at the repo root first. It holds the rules for this repo.
- Read `cycles/2026-12-01-first-release/summary.md` for where the cycle stands, the decisions and the open questions.
- Read `cycles/2026-12-01-first-release/prd.md`: the "Phase 3b" section, and the locked details that this phase changes.
- Read `phases/3-the-screen/log.md` and `phases/3-the-screen/review.md`: how the screen is built, how to test it with no DAW, and what went wrong.
- The PRD says what to build. The code and `agent-os/product/tech-stack.md` say how. When they disagree, ask.

For this phase, also read:

- `design/ideas/2026-12-02-look-ideas/README.md`, and open `look-ideas.html` from that folder in a browser. Michael's other session made them. They are ideas, not the locked look. That folder may still be untracked in git: do not commit it unless Michael says so.
- `design/README.md` and `design/mockup/` (the locked look today), and `src/ui/Shadows.cpp`: every surface of the screen is drawn by the five functions in `box::`. A new surface style changes those, not the parts.
- `src/Parameters.*`, `tests/*.golden.txt` and the rules at the top of `src/Parameters.h`.
- `src/engine/AmpStage.*` and `src/engine/RoomStage.*` for where the Low cut sits today.

## What Michael has decided

- One Filter knob per panel, Amp and Room, like a DJ filter: the bottom of its range is the biggest high cut, the middle is flat, the top is the biggest low cut.
- "Amp low cut" becomes "Amp filter", and "Room filter" is new. This is a one-time exception to the parameter rule, because no version is released. Change `tests/*.golden.txt` once, on purpose, and say so in `log.md`.
- He does not want Split Mix to look like Baby Audio's plugins, such as Crystalline. The soft raised look of today is close to them.
- He likes the looks of Schwabe Digital Orange Clip 3, iZotope Nectar, Lunacy Audio Growl, SAWW by Syndicate Audio, Generate by Newfangled Audio and Tim Exile's Finalist 2. They are inspiration. Do not copy any one of them. Use the Noise Meld colors.
- Keys in a DAW on the Mac stay as they are (the space bar is always safe).

## Order of work

1. **The mockup first.** Nothing in the code changes before Michael has seen the new look in a browser and said yes.
   - Add the Filter tile to both panels (it takes the place of Low cut in the Amp panel, and is a fourth tile in the Room panel).
   - Add the new meters: green, yellow, red, with a line that holds the peak. Add the live level inside each mix bar.
   - Make two candidates for the new default look, side by side, each in light and dark, on the same layout and icons:
     - **Flat:** flat surfaces, thin edges, strong type. No soft pillow shadows.
     - **Screen:** darker, with the Mix panel as a dark screen where the three bars glow in their layer colors.
   - In both, the three waves of the logo move with the three layers. That is Split Mix's own sign.
   - Michael picks one. Then lock it in `design/mockup/` and `design/README.md`.
2. **Parameters:** the rename and the new parameter, the golden files, the saved state of older projects (an old "Amp low cut" value may be dropped; say so).
3. **Engine:** the two filters, with tests. No memory allocation, lock, file access or logging on the audio thread.
4. **Screen:** the Filter tiles, the meters, the live level in the bars (the engine needs a level for each layer, as it has for In and Out), and the new look.
5. **The Windows build on GitHub:** bring it back under about 25 minutes.

## Questions to settle in the plan

Ask Michael with the AskUserQuestion tool. Give two options at most, and say which one you would pick.

- Where each half of the Filter sits. Proposed: in the Amp, the low cut half before the amp (20 to 500 Hz, as today) and the high cut half after it; in the Room, the filter after the room; no switch, no resonance. The high cut range (20 kHz down to 1 kHz in the idea page) must be checked by ear.
- Green for Input and for the Clean layer, or not. On 2026-12-01 Michael chose "Clean has no color". The idea page proposes green.
- What a theme is. Proposed: a theme is a set of colors plus a surface style. The layout and the icons never change. The soft look of today stays as a second choice in Settings, because it is already built.
- The display across the top (scope and blend history) makes the window 108 points taller. Proposed: not in this phase.

## Your task

1. Plan the work for **only** phase 3b as the PRD defines it. Do not plan or build anything from a later phase.
2. After Michael confirms the plan, build only what is in phase 3b's scope.
3. Check your work against the "Done when" line for phase 3b in the PRD.
4. When complete, write `log.md` in this folder (`cycles/2026-12-01-first-release/phases/3b-filter-meters-look/log.md`):
   - Start with a `## What's new in the plugin` section: a short list, in plain words, of what Michael can now see, hear or do.
   - Then, for the next agent: what was built (files and parts), decisions made that the PRD did not settle, what the next phase needs to know, and any place the work left the PRD and why.

Things that cost time in phase 3, so you do not pay again:

- Add files to git by path. Never `git add -A`: Michael runs more than one session in this repo.
- `build/SplitMixUiTests_artefacts/Release/SplitMixUiTests --shots <folder>` shows the screen with no DAW and no mouse.
- Ask Michael before any mouse work on the Mac mini. A new build of the standalone app makes macOS ask for the microphone, and only he can answer.
- Bitwig shows a rebuilt plugin only after Bitwig restarts.

When done, write `log.md` in this folder, then stop for review. Do not start the next phase.
