# Phase 1: Foundation

You are entering plan mode to plan and then build phase 1 of Split Mix.

## Context

- Read `AGENTS.md` at the repo root first. It holds the rules for this repo.
- Read `cycles/2026-12-01-first-release/summary.md` for where the cycle stands, the decisions and the open questions.
- Read `cycles/2026-12-01-first-release/prd.md` for the full scope, the data model and the locked details.
- This is the first phase, so there is no earlier phase to read.
- The PRD says what to build. The code and `agent-os/product/tech-stack.md` say how. When they disagree, ask.

For this phase, also read:

- `agent-os/product/tech-stack.md` for the stack and the parts to use.
- `THIRD_PARTY.md`: confirm each license at the version you pin, and keep the file current.
- `design/assets/noise-meld-logo.png` and the horn logo in `design/mockup/kit.js` (`IC.logo`) for the plain window.
- The `bitwig-control` skill, to load and check the plugin in Bitwig on the Mac mini.

## Your task

1. Plan the work for **only** phase 1 as the PRD defines it. Do not plan or build anything from a later phase.
2. After Michael confirms the plan, build only what is in phase 1's scope.
3. Check your work against the "Done when" line for phase 1 in the PRD.
4. When complete, write `log.md` in this folder (`cycles/2026-12-01-first-release/phases/1-foundation/log.md`):
   - Start with a `## What's new in the plugin` section: a short list, in plain words, of what Michael can now see, hear or do.
   - Then, for the next agent: what was built (files and parts), decisions made that the PRD did not settle, what the next phase needs to know, and any place the work left the PRD and why.

Ask Michael any questions with the AskUserQuestion tool to lock the plan for this phase. Give two options at most, and say which one you would pick.

When done, write `log.md` in this folder, then stop for review. Do not start the next phase.
