# Phase 2: Sound engine

You are entering plan mode to plan and then build phase 2 of Split Mix.

## Context

- Read `AGENTS.md` at the repo root first. It holds the rules for this repo.
- Read `cycles/2026-12-01-first-release/summary.md` for where the cycle stands, the decisions and the open questions.
- Read `cycles/2026-12-01-first-release/prd.md` for the full scope, the data model and the locked details.
- Read the `log.md` and `review.md` in each earlier phase folder under `cycles/2026-12-01-first-release/phases/` to see what is already built.
- The PRD says what to build. The code and `agent-os/product/tech-stack.md` say how. When they disagree, ask.

For this phase, also read:

- `agent-os/product/tech-stack.md` for the amp engine and the room engine.
- `design/mockup/kit.js`: the functions `outDb`, `audible` and `setLayer` show how Mute, Solo and Level match must behave.
- The "Locked details" list in the PRD for ranges, defaults and the Mute and Solo rule.
- `design/content-permissions.md`: do not bundle a capture or a room recording that is not listed there. Make test sounds in house.
- The `bitwig-control` skill, to check the sound in Bitwig. `studio/chains/synth-amp-room.md` in the noise-meld-music repo describes the Bitwig project that this plugin replaces; use it as the reference sound.

## Your task

1. Plan the work for **only** phase 2 as the PRD defines it. Do not plan or build anything from a later phase.
2. After Michael confirms the plan, build only what is in phase 2's scope.
3. Check your work against the "Done when" line for phase 2 in the PRD.
4. When complete, write `log.md` in this folder (`cycles/2026-12-01-first-release/phases/2-sound-engine/log.md`):
   - Start with a `## What's new in the plugin` section: a short list, in plain words, of what Michael can now see, hear or do.
   - Then, for the next agent: what was built (files and parts), decisions made that the PRD did not settle, what the next phase needs to know, and any place the work left the PRD and why.

Ask Michael any questions with the AskUserQuestion tool to lock the plan for this phase. Give two options at most, and say which one you would pick.

When done, write `log.md` in this folder, then stop for review. Do not start the next phase.
