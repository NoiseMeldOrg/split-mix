#!/usr/bin/env python3
"""My own arrangement: the sound path on top, and one "play" strip at the bottom.

The strip holds A/B Morph (moved out of the Amp and Room column) and the eight macros.
Sketches only, on top of the real mockup page.
Run: python3 arrange.py            (writes arrange-*.png beside this script and prints the bar lengths)
"""
import json, pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import variants as V
import mixcol as M

STRIP = """
/* The sound path keeps its four columns. A/B Morph has left its column, so the column is 582 tall. */
#x.v .pl .grid { height:582px; }
#x.v .pl .col-mid.rigmid { grid-template-rows:minmax(0,1fr); }
/* The play strip: A/B Morph on the left, as wide as its old column, and the macros on the right. */
#x.v .pl .strip { display:grid; grid-template-columns:338px minmax(0,1fr); gap:12px; margin:0 24px 12px; }
#x.v .pl .strip .panel { box-sizing:border-box; padding:8px 12px 12px; display:flex; flex-direction:column; }
#x.v .pl .strip .abm { height:auto; }
#x.v .pl .strip .abm-body { flex:none; }
#x.v .pl .abkeys { display:flex; gap:8px; margin-top:10px; }
#x.v .pl .abkeys button { height:36px; border-radius:18px; padding:0 14px; font-size:13px; font-weight:500; color:var(--ink); flex:1; white-space:nowrap; }
#x.v .pl .abkeys button.sw { flex:0 0 72px; }
/* Macros as faders: the name and the value sit inside, as in the send faders. */
#x.v .pl .macros3 .fgrid { display:grid; grid-template-columns:repeat(4,1fr); gap:12px 8px; }
#x.v .pl .mf { position:relative; height:32px; border-radius:8px; background:var(--well); overflow:hidden;
  box-shadow:inset 0 1px 0 var(--edge), inset 0 0 0 1px var(--edge); }
#x.v .pl .mf .mff { position:absolute; left:0; top:0; bottom:0; background:var(--out-fill); border-right:2px solid var(--muted); box-sizing:border-box; }
#x.v .pl .mf .mfn { position:absolute; left:10px; top:0; height:32px; display:flex; align-items:center; font-size:13px; font-weight:500; color:var(--ink); white-space:nowrap; }
#x.v .pl .mf .mfv { position:absolute; right:10px; top:0; height:32px; display:flex; align-items:center; font-size:13px; font-weight:600; color:var(--ink); font-variant-numeric:tabular-nums; }
#x.v .pl .mf.free .mfn, #x.v .pl .mf.free .mfv { color:var(--dimc); font-weight:500; }
/* Macros as tiles, eight in one row */
#x.v .pl .macros3 .mrow8 { display:grid; grid-template-columns:repeat(8,68px); justify-content:space-between; }
#x.v .pl .macros3 .ctl { width:68px; }
#x.v .pl .macros3 .ctl .tile { width:68px; height:68px; border-radius:17px; }
#x.v .pl .macros3 .ctl .tile .ic svg { width:44px; height:44px; }
#x.v .pl .macros3 .ctl.free { --ink:var(--dimc); --muted:var(--dimc); color:var(--dimc); }
#x.v .pl.st-screen .macros3 .ctl.free .lab small { color:#4B4D56; }
#x.v .pl.st-screen.th-light .macros3 .ctl.free .lab small { color:#62656F; }
"""

def macros(kind):
    head = '<div class="ph"><h3>Macros</h3><span class="meta">one fader moves the controls you link to it</span></div>'
    if kind == "tiles":
        head = '<div class="ph"><h3>Macros</h3><span class="meta">one knob moves the controls you link to it</span></div>'
        tiles = ""
        for name, v in M.ITEMS:
            free = v is None
            text = "Free" if free else f"{round(v * 100)}%"
            tiles += (f'<div class="ctl{" free" if free else ""}"><div class="tile"><div class="ic">{V.dial(0 if free else v, free)}</div></div>'
                      f'<div class="lab"><span class="ln">{name}</span><small>{text}</small></div></div>')
        return f'<section class="panel macros3" aria-label="Macros">{head}<div class="mrow8">{tiles}</div></section>'
    cells = ""
    for name, v in M.ITEMS:
        free = v is None
        w = 0 if free else v * 100
        text = "Free" if free else f"{round(v * 100)}%"
        fill = "" if w <= 0.1 else f'<div class="mff" style="width:{w:.1f}%"></div>'
        cells += (f'<div class="mf{" free" if free else ""}">{fill}'
                  f'<span class="mfn">{name}</span><span class="mfv">{text}</span></div>')
    return f'<section class="panel macros3" aria-label="Macros">{head}<div class="fgrid">{cells}</div></section>'

def js(kind, morph_width):
    keys = '<div class="abkeys"><button class="raised">Copy A to B</button><button class="raised">Copy B to A</button><button class="raised sw">Swap</button></div>'
    out = V.js_for(None, True)
    out += f"""
    const abm=root.querySelector('.panel.abm'), rig=abm.parentElement; rig.classList.add('rigmid');
    const strip=document.createElement('div'); strip.className='strip'; strip.style.gridTemplateColumns='{morph_width}px minmax(0,1fr)';
    root.querySelector('main.grid').insertAdjacentElement('afterend', strip);
    strip.appendChild(abm); abm.insertAdjacentHTML('beforeend', {json.dumps(keys)});
    strip.insertAdjacentHTML('beforeend', {json.dumps(macros(kind))});
    setTimeout(()=>{{const t=root.querySelector('.barc .bt .track').getBoundingClientRect(), s=strip.getBoundingClientRect(),
      g=root.querySelector('.mfad').getBoundingClientRect();
      document.body.setAttribute('data-track',Math.round(t.height)); document.body.setAttribute('data-macros',Math.round(s.height));
      document.body.setAttribute('data-groove',Math.round(g.width));}},300);
    """
    return out

if __name__ == "__main__":
    base = V.FADERS + V.STACKED + STRIP
    V.here = pathlib.Path(__file__).resolve().parent
    jobs = [("arrange-1-faders.png", "faders", 338, 811, "dark"), ("arrange-2-tiles.png", "tiles", 300, 847, "dark"),
            ("arrange-1-faders-light.png", "faders", 338, 811, "light")]
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    for name, kind, mw, H, theme in jobs:
        if only and only not in name:
            continue
        V.shot(name, css=base, js=js(kind, mw), state=V.MID, height=H, theme=theme)
        track, strip = M.measure(base, js(kind, mw), H)
        print(f"   mix bar track: {track} points; strip: {strip} points tall; window: {H}")
