#!/usr/bin/env python3
"""The play strip again, after Michael's answers of 2026-12-07:

- macros as faders
- the Clean and Amp send faders on one row
- thick handle = an audio fader (the sends). Thin line = a control fader (A/B Morph, the macros).

On a send, the name and the value sit inside the fader. Where the thick handle covers a letter,
the letter is drawn in the other color, so it stays easy to read.
Sketches only, on top of the real mockup page.
Run: python3 arrange2.py
"""
import json, pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import variants as V
import mixcol as M
import arrange as A

RULE = """
/* A/B Morph: a thin line at the end of the fill, as on a macro fader. */
#x.v .pl .mcap { width:3px; margin-left:4.5px; border-radius:1.5px; box-shadow:none; background:var(--ink); }
#x.v .pl .mcap::after { display:none; }
/* The macro faders get the same line. */
#x.v .pl .mf .mff { border-right:3px solid var(--ink); }
/* In the Soft style a macro fader is pressed in, as every Soft track is. */
#x.v .pl.st-soft .mf { border-radius:13px; background:none; box-shadow:inset 2px 2px 5px var(--ilo), inset -2px -2px 5px var(--ihi); }
/* A send keeps its thick handle. The letters under the handle are drawn again in the other color. */
#x.v .pl .tko { position:absolute; top:0; height:32px; width:12px; overflow:hidden; z-index:4; pointer-events:none; border-radius:6px; }
#x.v .pl .tko .tsend-top { left:0; right:auto; }
#x.v .pl .tko .tsend-lbl, #x.v .pl .tko .tval small { color:var(--bg)!important; }
#x.v .pl .tko .tsend-lbl .dot { background:var(--bg)!important; }
"""

def js(columns):
    out = A.js("faders", 338)
    # the knockout copy of the name and the value, cut to the handle
    out += """
    setTimeout(()=>{ root.querySelectorAll('.tsend').forEach(ts=>{
      const cap=ts.querySelector('.tcap'), top=ts.querySelector('.tsend-top'), fad=ts.querySelector('.tfad');
      const c=cap.getBoundingClientRect(), t=top.getBoundingClientRect(), f=fad.getBoundingClientRect(), k=f.width/fad.offsetWidth;
      const ko=document.createElement('div'); ko.className='tko'; ko.style.left=((c.left-f.left)/k)+'px';
      const copy=top.cloneNode(true); copy.style.left=((t.left-c.left)/k)+'px'; copy.style.width=(t.width/k)+'px';
      ko.appendChild(copy); fad.appendChild(ko); }); }, 150);
    """
    return out

if __name__ == "__main__":
    V.here = pathlib.Path(__file__).resolve().parent
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    for name, columns, H, theme, crop, scale, *rest in [
        ("arrange-3-compact.png", 538, 767, "dark", None, 1),
        ("arrange-3-tall.png", 582, 811, "dark", None, 1),
        ("arrange-3-close.png", 538, 767, "dark", (24, 286, 536, 481), 2),
        ("arrange-3-compact-light.png", 538, 767, "light", None, 1),
        ("arrange-3-close-light.png", 538, 767, "light", (24, 286, 536, 481), 2),
        ("arrange-3-soft-dark.png", 538, 767, "dark", None, 1, "soft"),
        ("arrange-3-soft-light.png", 538, 767, "light", None, 1, "soft"),
        ("arrange-3-close-soft-dark.png", 538, 767, "dark", (24, 286, 536, 481), 2, "soft"),
        ("arrange-3-close-soft-light.png", 538, 767, "light", (24, 286, 536, 481), 2, "soft"),
    ]:
        if only and only not in name:
            continue
        base = V.FADERS + V.SIDE_BY_SIDE + A.STRIP + RULE + f"#x.v .pl .grid {{ height:{columns}px; }}"
        V.shot(name, css=base, js=js(columns), state=V.MID, height=H, theme=theme, crop=crop, scale=scale, style=(rest[0] if rest else 'screen'))
        if crop is None and theme == "dark":
            track, strip = M.measure(base, js(columns), H)
            print(f"   mix bar track: {track} points; strip: {strip} points tall; window: {H}")
