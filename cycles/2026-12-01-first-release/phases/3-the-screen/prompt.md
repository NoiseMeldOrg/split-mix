# Phase 3: The screen

You are entering plan mode to plan and then build phase 3 of Split Mix.

## Context

- Read `AGENTS.md` at the repo root first. It holds the rules for this repo.
- Read `cycles/2026-12-01-first-release/summary.md` for where the cycle stands, the decisions and the open questions.
- Read `cycles/2026-12-01-first-release/prd.md` for the full scope, the data model and the locked details.
- Read the `log.md` and `review.md` in each earlier phase folder under `cycles/2026-12-01-first-release/phases/` to see what is already built.
- The PRD says what to build. The code and `agent-os/product/tech-stack.md` say how. When they disagree, ask.

For this phase, also read:

- `design/README.md`, then every page in `design/mockup/built/`. Open them in a browser and use them.
- `design/mockup/kit.css` for sizes, colors and shadows, and `design/mockup/kit.js` for the icon drawing code (`IC`) and the touch behavior of the bars.
- The look is locked. If the code cannot match the mockup, change the mockup first and say so in `log.md`.
- `design/reviews/2026-12-01-independent-review.md` and `design/reviews/2026-12-01-fixes.md`. Test the things the reviewer could not: real touch on a touch screen, the cost of the shadows in JUCE, sharp text at 75%, and keyboard focus in a DAW.
- `agent-os/product/tech-stack.md`, the Screen part, for how to draw the soft shadows without slowing the plugin.
- The `bitwig-control` skill, to open the plugin window in Bitwig and take screenshots.

## Your task

1. Plan the work for **only** phase 3 as the PRD defines it. Do not plan or build anything from a later phase.
2. After Michael confirms the plan, build only what is in phase 3's scope.
3. Check your work against the "Done when" line for phase 3 in the PRD.
4. When complete, write `log.md` in this folder (`cycles/2026-12-01-first-release/phases/3-the-screen/log.md`):
   - Start with a `## What's new in the plugin` section: a short list, in plain words, of what Michael can now see, hear or do.
   - Then, for the next agent: what was built (files and parts), decisions made that the PRD did not settle, what the next phase needs to know, and any place the work left the PRD and why.

Ask Michael any questions with the AskUserQuestion tool to lock the plan for this phase. Give two options at most, and say which one you would pick.

When done, write `log.md` in this folder, then stop for review. Do not start the next phase.
