#!/usr/bin/env python3
"""Pictures of the macros as 2 rows of 4 above the scope, with shorter mix bars.

Sketches only, on top of the real mockup page. Uses the stacked send faders (option B).
Run: python3 mixcol.py            (writes mix-*.png beside this script and prints the bar lengths)
"""
import json, math, pathlib, re, subprocess, sys, tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import variants as V

MIXCOL = """
#x.v .pl .col-mid.mixcol { grid-template-rows:auto 90px minmax(0,1fr); }
#x.v .pl .macros2 { box-sizing:border-box; padding:8px 12px 12px; display:flex; flex-direction:column; }
#x.v .pl .macros2 .mgrid { display:grid; grid-template-columns:repeat(4,68px); justify-content:space-between; row-gap:10px; padding:0 1px; }
#x.v .pl .macros2 .ctl { width:68px; }
#x.v .pl .macros2 .ctl .tile { width:68px; height:68px; border-radius:17px; }
#x.v .pl .macros2 .ctl .tile .ic svg { width:44px; height:44px; }
#x.v .pl .macros2 .ctl.free { --ink:var(--dimc); --muted:var(--dimc); color:var(--dimc); }
#x.v .pl.st-screen .macros2 .ctl.free .lab small { color:#4B4D56; }
#x.v .pl.st-screen.th-light .macros2 .ctl.free .lab small { color:#62656F; }
#x.v .pl .macros2 .mhide { margin-left:auto; height:28px; border-radius:14px; padding:0 14px; font-size:12px; font-weight:500; color:var(--muted); }
/* tighter tiles: the number is inside the dial, so there is no value window under the name */
#x.v .pl .macros2.tight .ctl .lab small { display:none; }
#x.v .pl .macros2.tight .mgrid { row-gap:8px; }
/* small faders in place of tiles: the name is inside, as in the new send faders */
#x.v .pl .macros2 .fgrid { display:grid; grid-template-columns:repeat(4,1fr); gap:12px 8px; }
#x.v .pl .mf { position:relative; height:32px; border-radius:8px; background:var(--well); overflow:hidden;
  box-shadow:inset 0 1px 0 var(--edge), inset 0 0 0 1px var(--edge); }
#x.v .pl .mf .mff { position:absolute; left:0; top:0; bottom:0; background:var(--out-fill); border-right:2px solid var(--muted); box-sizing:border-box; }
#x.v .pl .mf .mfl { position:absolute; top:0; bottom:0; width:3px; margin-left:-1.5px; background:var(--ink); border-radius:2px; }
#x.v .pl .mf .mfn { position:absolute; left:9px; right:4px; top:0; height:32px; display:flex; align-items:center; font-size:13px;
  font-weight:500; color:var(--ink); white-space:nowrap; overflow:hidden; }
#x.v .pl .mf.free .mfn { color:var(--dimc); }
"""

ITEMS = [("Grit", .40), ("Space", .65), ("Dark", 0.0), ("Wide", .80), ("Throw", 0.0), ("Macro 6", None), ("Macro 7", None), ("Macro 8", None)]

def dial_number(v, free=False):
    """A dial with its number inside."""
    r, cx, cy = 16.0, 22.0, 23.0
    def pt(a):
        return cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))
    def arc(a0, a1):
        x0, y0 = pt(a0); x1, y1 = pt(a1)
        return f"M{x0:.2f} {y0:.2f} A{r} {r} 0 {1 if (a1 - a0) > 180 else 0} 1 {x1:.2f} {y1:.2f}"
    start, sweep = 135.0, 270.0
    ink = "var(--dimc)" if free else "var(--ink)"
    value = "" if v <= 0.001 else f'<path d="{arc(start, start + sweep * v)}" fill="none" stroke="{ink}" stroke-width="3" stroke-linecap="round"/>'
    text = "" if free else f'<text x="22" y="27.5" text-anchor="middle" font-size="12" font-weight="600" fill="{ink}" style="font-variant-numeric:tabular-nums">{round(v * 100)}</text>'
    return (f'<svg viewBox="0 0 44 44"><path d="{arc(start, start + sweep)}" fill="none" stroke="var(--dimc)" stroke-width="3" stroke-linecap="round"/>'
            f'{value}{text}</svg>')

def panel(kind):
    head = '<div class="ph"><h3>Macros</h3><button class="flip raised mhide">Hide</button></div>'
    if kind == "faders":
        cells = ""
        for name, v in ITEMS:
            free = v is None
            w = 0 if free else v * 100
            line = ""
            cells += f'<div class="mf{" free" if free else ""}"><div class="mff" style="width:{w:.1f}%"></div>{line}<span class="mfn">{name}</span></div>'
        return f'<section class="panel macros2" aria-label="Macros">{head}<div class="fgrid">{cells}</div></section>'
    tiles = ""
    for name, v in ITEMS:
        free = v is None
        text = "Free" if free else f"{round(v * 100)}%"
        icon = dial_number(0 if free else v, free) if kind == "tight" else V.dial(0 if free else v, free)
        tiles += (f'<div class="ctl{" free" if free else ""}"><div class="tile"><div class="ic">{icon}</div></div>'
                  f'<div class="lab"><span class="ln">{name}</span><small>{text}</small></div></div>')
    return f'<section class="panel macros2{" tight" if kind == "tight" else ""}" aria-label="Macros">{head}<div class="mgrid">{tiles}</div></section>'

def js(kind):
    out = V.js_for(None, True)
    if kind:
        out += ("const mc=root.querySelector('.band').parentElement; mc.classList.add('mixcol');"
                f"mc.insertAdjacentHTML('afterbegin', {json.dumps(panel(kind))});")
    # leave the measured sizes where --dump-dom can read them
    out += ("setTimeout(()=>{const t=root.querySelector('.barc .bt .track').getBoundingClientRect(),"
            "p=root.querySelector('.macros2'); document.body.setAttribute('data-track',Math.round(t.height));"
            "document.body.setAttribute('data-macros',p?Math.round(p.getBoundingClientRect().height):0);},300);")
    return out

def measure(css, script, height):
    opt = {"scale": 1, "interactive": True, "style": "screen", "state": dict(V.MID, theme="dark", themeMode="dark"), "standalone": False}
    body = f"""<body style="margin:0"><style>#x{{width:960px;height:{height}px;position:relative}} #x.v .pl{{height:{height}px}} {css}</style>
<div id="x"></div><script>window.addEventListener('load',()=>setTimeout(()=>{{const api=TM.mount(document.getElementById('x'),{json.dumps(opt)}); {script}}},200));</script></body></html>"""
    with tempfile.TemporaryDirectory() as tmp:
        html = pathlib.Path(tmp) / "m.html"
        html.write_text(V.head + body)
        r = subprocess.run([V.chrome, "--headless=new", "--disable-gpu", f"--window-size=960,{height}", "--virtual-time-budget=3000",
                            "--dump-dom", html.as_uri()], capture_output=True, text=True)
    t = re.search(r'data-track="(\d+)"', r.stdout); m = re.search(r'data-macros="(\d+)"', r.stdout)
    return (int(t.group(1)) if t else None, int(m.group(1)) if m else None)

if __name__ == "__main__":
    base = V.FADERS + V.STACKED + MIXCOL
    H = 764
    jobs = [("mix-0-no-macros.png", None), ("mix-1-as-asked.png", "tiles"), ("mix-2-tighter.png", "tight"), ("mix-3-small-faders.png", "faders")]
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    for name, kind in jobs:
        if only and only not in name:
            continue
        V.here = pathlib.Path(__file__).resolve().parent
        V.shot(name, css=base, js=js(kind), state=V.MID, height=H)
        track, mac = measure(base, js(kind), H)
        print(f"   mix bar track: {track} points tall; macro panel: {mac} points tall")
