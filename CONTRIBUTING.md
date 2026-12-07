# How to help

Split Mix is free and open source. One person, Michael Benson of Noise Meld, looks after it.

## Report a fault

Open an issue: https://github.com/NoiseMeldOrg/split-mix/issues

Please say:

- Your system (macOS, Windows or Linux) and its version.
- Your DAW and its version, and the plugin format (VST3, AU, CLAP, LV2 or the standalone app).
- The Split Mix version. It is in the About box.
- What you did, what you expected, and what happened.

If a plugin you loaded inside Split Mix is part of the fault, name that plugin too.

## Ask for a feature

Open an issue and say what you want to do with it.

## Send a change

For anything bigger than a small fix, open an issue first. Then we can agree on the change before you do the work.

1. Build Split Mix and run the tests. The steps are under "Build it" in `README.md`. `ctest --test-dir build` must pass.
2. Keep to the rules in `AGENTS.md`. These matter most:
   - Parameter names and ids never change. Saved projects depend on them. New parameters go at the end of the list.
   - Code that runs while sound plays must never wait: no memory allocation, no locks, no files, no logging.
   - The plugin never goes online.
   - A change to the look starts in the mockup (`design/mockup/`), then the code. Read `design/ui-bible.md` first.
   - Before a change to the sound engine, read `docs/dsp-bible.md`.
   - A part made by someone else needs a license that fits the AGPLv3 and a line in `THIRD_PARTY.md`. A new built-in sound needs a line in `design/content-permissions.md`.
3. Open a pull request against `main`.

A change you send is under the same license as the project, the GNU Affero General Public License, version 3.

## Security

See `SECURITY.md`.
