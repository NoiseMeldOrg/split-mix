# Phase 6: Installers and release

You are entering plan mode to plan and then build phase 6 of Split Mix.

## Context

- Read `AGENTS.md` at the repo root first. It holds the rules for this repo.
- Read `cycles/2026-12-01-first-release/summary.md` for where the cycle stands, the decisions and the open questions.
- Read `cycles/2026-12-01-first-release/prd.md` for the full scope, the data model and the locked details.
- Read the `log.md` and `review.md` in each earlier phase folder under `cycles/2026-12-01-first-release/phases/` to see what is already built.
- The PRD says what to build. The code and `agent-os/product/tech-stack.md` say how. When they disagree, ask.

For this phase, also read:

- Ask Michael before anything public or paid: the release, the public repo, and the Azure signing account.
- Windows signing uses Azure Artifact Signing, chosen by Michael on 2026-12-01. Microsoft's identity check takes a few business days, so ask him to start it at the beginning of this phase.
- Secrets stay out of files. Use the environment variable names in the PRD (`APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`, `AZURE_TENANT_ID`, `AZURE_CLIENT_ID`, `AZURE_CLIENT_SECRET`) and GitHub's secret store.
- `studio/gear.md` in the noise-meld-music repo says how to reach the Lenovo and the Dell from the Mac mini.
- `THIRD_PARTY.md` and `LICENSE` ship inside every installer.

## Your task

1. Plan the work for **only** phase 6 as the PRD defines it. Do not plan or build anything from a later phase.
2. After Michael confirms the plan, build only what is in phase 6's scope.
3. Check your work against the "Done when" line for phase 6 in the PRD.
4. When complete, write `log.md` in this folder (`cycles/2026-12-01-first-release/phases/6-installers-release/log.md`):
   - Start with a `## What's new in the plugin` section: a short list, in plain words, of what Michael can now see, hear or do.
   - Then, for the next agent: what was built (files and parts), decisions made that the PRD did not settle, what the next phase needs to know, and any place the work left the PRD and why.

Ask Michael any questions with the AskUserQuestion tool to lock the plan for this phase. Give two options at most, and say which one you would pick.

When done, write `log.md` in this folder, then stop for review. Do not start the next phase.
