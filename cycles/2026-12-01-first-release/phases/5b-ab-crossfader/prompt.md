# Phase 5b: The A/B crossfader

You are entering plan mode to plan and then build phase 5b of Split Mix.

## Context

- Read `AGENTS.md` at the repo root first. It holds the rules for this repo.
- Read `cycles/2026-12-01-first-release/summary.md` for where the cycle stands, the decisions and the open questions.
- Read `cycles/2026-12-01-first-release/prd.md` for the full scope, the data model and the locked details. Phase 5b is in `prd.md` only.
- Read the `log.md` and `review.md` in each earlier phase folder under `cycles/2026-12-01-first-release/phases/` to see what is already built. Phase 5's log says how A and B were built; this phase builds on it.
- The PRD says what to build. The code and `agent-os/product/tech-stack.md` say how. When they disagree, ask.

For this phase, also read:

- `src/engine/Engine.*`, `AmpStage.*`, `RoomStage.*`: today each slot runs one sound. A slot whose A and B differ needs a second one beside it, run only while the fader is between the ends.
- `src/host/HostedSlot.*`: how a user's plugin is handed to the audio thread, and the knob links.
- `src/engine/LevelMatch.*` and `AmpCurve.*`: Level match must follow a morph as it follows Drive.
- `design/mockup/kit.js`: the header and the A and B chip. The fader goes into the mockup first.

## Your task

1. Plan the work for **only** phase 5b as the PRD defines it. Do not plan or build anything from a later phase.
2. After Michael confirms the plan, build only what is in phase 5b's scope.
3. Check your work against the "Done when" line for phase 5b in the PRD.
4. When complete, write `log.md` in this folder (`cycles/2026-12-01-first-release/phases/5b-ab-crossfader/log.md`):
   - Start with a `## What's new in the plugin` section: a short list, in plain words, of what Michael can now see, hear or do.
   - Then, for the next agent: what was built (files and parts), decisions made that the PRD did not settle, what the next phase needs to know, and any place the work left the PRD and why.

Ask Michael any questions with the AskUserQuestion tool to lock the plan for this phase. Give two options at most, and say which one you would pick.

When done, write `log.md` in this folder, then stop for review. Do not start the next phase.
