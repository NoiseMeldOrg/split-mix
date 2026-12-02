# Phase 5: Presets, MIDI and settings

You are entering plan mode to plan and then build phase 5 of Split Mix.

## Context

- Read `AGENTS.md` at the repo root first. It holds the rules for this repo.
- Read `cycles/2026-12-01-first-release/summary.md` for where the cycle stands, the decisions and the open questions.
- Read `cycles/2026-12-01-first-release/prd.md` for the full scope, the data model and the locked details.
- Read the `log.md` and `review.md` in each earlier phase folder under `cycles/2026-12-01-first-release/phases/` to see what is already built.
- The PRD says what to build. The code and `agent-os/product/tech-stack.md` say how. When they disagree, ask.

For this phase, also read:

- `design/mockup/built/5-screens-and-flows.html` for the preset list, the control sheet, the knobs sheet, the settings and the licenses. Their code is in `design/mockup/kit.js` (`presets`, `ctlSheet`, `knobs`, `settings`, `licenses`).
- `design/content-permissions.md`: every bundled sound needs a line there before it ships. Ask Michael where the final sounds come from; it is an open question in `summary.md`.
- `THIRD_PARTY.md` feeds the About box.
- `studio/gear.md` in the noise-meld-music repo names Michael's controllers, for the MIDI learn test.

## Your task

1. Plan the work for **only** phase 5 as the PRD defines it. Do not plan or build anything from a later phase.
2. After Michael confirms the plan, build only what is in phase 5's scope.
3. Check your work against the "Done when" line for phase 5 in the PRD.
4. When complete, write `log.md` in this folder (`cycles/2026-12-01-first-release/phases/5-presets-midi-settings/log.md`):
   - Start with a `## What's new in the plugin` section: a short list, in plain words, of what Michael can now see, hear or do.
   - Then, for the next agent: what was built (files and parts), decisions made that the PRD did not settle, what the next phase needs to know, and any place the work left the PRD and why.

Ask Michael any questions with the AskUserQuestion tool to lock the plan for this phase. Give two options at most, and say which one you would pick.

When done, write `log.md` in this folder, then stop for review. Do not start the next phase.
