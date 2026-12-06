# AGENTS.md

Rules for any agent working in this repo. Claude Code reads this file through `CLAUDE.md`.

## What this repo is

Split Mix, a free and open source audio plugin by Noise Meld. It splits one synth into three layers (clean, amp and room) and mixes them back together. Michael Benson runs it alone.

Read `README.md` for the folder map. Read `agent-os/product/` for the mission, the roadmap and the tech stack. The design to build is in `design/`.

## Rules

- Work on `main`. Never force-push.
- Write plainly: warm, direct, short. No en dashes and no em dashes.
- Keep secret values out of files. Name the environment variable instead. Signing certificates and passwords never go in git.
- Ask before anything that reaches other people or costs money: a release, a public post, making the repo public, buying a certificate.
- The UI rules are locked in `design/ui-bible.md` and the live mockup in `design/mockup/`. Read `design/ui-bible.md` before any UI change or review. To change the look, change the mockup first, rebuild it, then change the code. Take pictures of the mockup with `design/mockup/shot.py`, and of the plugin with `SplitMixUiTests --shots <folder>`. After a change to the logo, make the app icon files again with `design/assets/make_icons.py`. After a change to the look of the plugin, make the store cover picture again with `design/assets/make_store_art.py`.
- The DSP rules are locked in `docs/dsp-bible.md` and the system architecture in `docs/architecture.md`. Read `docs/dsp-bible.md` before any audio engine change or review, and keep both documents current as lasting decisions land.
- Save what you had to work out. When you find how to do a task the next agent will need again (a picture, a test in a DAW, a build step), make it a script or a short note in the repo, and name it here or in `agent-os/product/tech-stack.md`. Michael asked for this on 2026-12-02, after an agent had to work out again how to take pictures of the mockup.
- Ship only sounds we may ship. An amp capture or a room recording goes in the plugin only after it has a line in `design/content-permissions.md`.
- Every part made by someone else keeps its license notice and gets a line in `THIRD_PARTY.md`. The code license is AGPLv3, so a new part must have a license that fits it.
- Parameter names and ids never change after phase 1. A user's saved automation depends on them.
- Code that runs while sound plays must never wait. In the audio callback: no memory allocation, no locks, no file or network access, no logging.
- A plugin loaded in a slot can crash. Scan plugins in a separate process, and never let a bad plugin take the DAW down.
- Test in Bitwig and Reaper on the Mac mini first. Use the `bitwig-control` skill to drive Bitwig.
- The plugin never goes online.
- Use the `juce-plugin` skill for JUCE questions (parameters, state, CI, signing), and the `juce-review` skill in every phase review.
- The DAW parameter list is guarded by `ctest`. Never update `tests/*.golden.txt` to make a failing test pass, except to add new parameters at the end.

## Work that takes more than one session

Use the `cycle-orchestration` skill. Each job gets a folder, `cycles/YYYY-MM-DD-short-name/`, with a `summary.md` that says where things stand. Build one phase, have a separate agent review it, then stop and wait for Michael's go.

## cycles/

`cycles/` holds dated planning folders, one per job (PRD, phase briefs, logs, reviews). They are history and guidance, not code: nothing in the plugin may import or depend on them. Only the cycle you were pointed at is live. Do not read older cycles unless asked; their decisions may be out of date.
