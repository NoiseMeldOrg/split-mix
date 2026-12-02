# Split Mix

A free, open source audio plugin by Noise Meld. It plays one synth three ways at once: clean, through a guitar amp, and through a room. Three mix bars blend the layers back into one sound.

It is the studio trick that the engineer Gareth Jones brought to Depeche Mode's records in 1983 and 1984. The name comes from the "Split Mix" of Never Let Me Down Again (1987), and the logo is the loudspeaker horn from the sleeves of that year. The story, with sources, is in `agent-os/product/background.md`.

## Status

Planned, not built yet. The design is locked and the plan has six phases. See `cycles/2026-12-01-first-release/summary.md` for where things stand.

## Where things are

| Place | What is in it |
|---|---|
| `design/mockup/built/` | The design as web pages you can open and use. Start with `1-plugin.html`. |
| `design/` | The mockup's source, the logo file and the record of sounds we may ship. |
| `cycles/` | One dated folder per job, with the plan, the phase briefs, the logs and the reviews. |
| `agent-os/product/` | The mission, the roadmap, the tech stack, and the story behind the plugin. |
| `AGENTS.md` | The rules for any agent working here. |
| `THIRD_PARTY.md` | Every part made by someone else, with its license. |

## See the design

```
open design/mockup/built/1-plugin.html
```

To change the design, edit the files in `design/mockup/`, then run `python3 design/mockup/build.py`.

## What it will run on

Mac, Windows and Linux, as VST3, AU (Mac), CLAP and LV2 (Linux), and as a standalone app.

Split Mix is free. A support link comes with the first release.

## License

The code is under the GNU Affero General Public License, version 3. See `LICENSE`.

The names Split Mix and Noise Meld, and their logos, are not covered by that license. Please do not use them for a changed version of the plugin.
