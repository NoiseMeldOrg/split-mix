# Sketches

Pictures that Michael looked at on 2026-12-07 to choose the layout of version 1.1. They are sketches: the real mockup page with extra CSS and a little JavaScript on top. Nothing here is in the mockup or in the plugin.

They ran against the mockup as it was at commit `1fdc2a0`. When the mockup changes, a script here can stop working. That is fine: the mockup is then the truth.

## The chosen look

| Picture | What it shows |
|---|---|
| `arrange-3-compact.png` | The whole window, Screen dark. This is the one to build. |
| `arrange-3-compact-light.png` | The same, Screen light. |
| `arrange-3-soft-dark.png` | The same, Soft dark. |
| `arrange-3-soft-light.png` | The same, Soft light. |
| `arrange-3-close.png` | A close view: thick handles on the send faders, thin lines on A/B Morph and the macros. |
| `arrange-3-close-soft-light.png` | The close view in Soft light. |
| `full-today.png`, `close-today.png` | Version 1.0, to compare. |

## Looked at and rejected

| Picture | Why not |
|---|---|
| `full-bottom.png` | A row of eight macro tiles at the bottom. The window was 919 points tall. |
| `mix-1-as-asked.png` | Eight tiles in two rows above the display. The mix bars were 31 points long. |
| `arrange-2-tiles.png` | The play strip with tiles. 36 points taller, and the morph fader shorter than the send faders. |
| `close-stacked.png` | The send faders one above the other. Michael chose it, then went back to one row. |

## Make them again

You need Google Chrome. Each script writes its pictures beside itself.

```
python3 cycles/2026-12-07-live-controls/sketches/arrange2.py
```

- `variants.py`: the picture function, the fader styles (text inside, 32 tall), and the first options.
- `mixcol.py`: macros above the display, and the function that measures the mix bar.
- `arrange.py`: the play strip (`STRIP` is the CSS that moves A/B Morph and adds the macros).
- `arrange2.py`: the chosen look (`RULE` is the CSS for the thin line and for the letters under a thick handle).

For the mockup phase, start from `FADERS` and `SIDE_BY_SIDE` in `variants.py`, `STRIP` in `arrange.py` and `RULE` in `arrange2.py`.
