#!/usr/bin/env python3
"""Pictures of design options for the live controls (macro row, A/B Morph, Room send).

Sketches only. They are built on top of the real mockup page, with extra CSS and a little
JavaScript, so the look is the true one. They change nothing in the mockup or the plugin.

Run: python3 variants.py            (writes PNG files beside this script)
"""
import base64, json, pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
repo = here.parents[2]   # cycles/<cycle>/sketches -> the repo
page = (repo / "design/mockup/built/1-plugin.html").read_text()
head = page[: page.index("<body")]
chrome = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"

# ---------------------------------------------------------------- the faders, labels inside
FADERS = """
/* One fader rule: the track is 32 tall, and the name and the value sit inside it. */
#x.v .pl .tsend { display:block; position:relative; height:32px; }
#x.v .pl .tfad, #x.v .pl .ttrack, #x.v .pl .tcap { height:32px; }
#x.v .pl .tsend-top { position:absolute; left:24px; right:24px; top:0; height:32px; z-index:2; pointer-events:none; }
#x.v .pl .tsend-lbl { font-size:13px; font-weight:500; }
#x.v .pl .tsend-lbl .dot { width:7px; height:7px; }
#x.v .pl .tval small { background:none!important; box-shadow:none!important; padding:0!important; margin:0!important;
  color:var(--ink)!important; font-size:13px!important; font-weight:600!important; }

/* A/B Morph: one long groove. A and B sit inside its two ends. */
#x.v .pl .abm-body { gap:0; height:32px; margin-top:2px; padding:0 3px; box-sizing:border-box; border-radius:8px;
  background:var(--well); box-shadow:inset 0 1px 0 var(--edge), inset 0 0 0 1px var(--edge); position:relative; }
#x.v .pl.st-soft .abm-body { border-radius:13px; background:none; box-shadow:inset 2px 2px 5px var(--ilo), inset -2px -2px 5px var(--ihi); }
#x.v .pl .abm-body .abb { width:40px; height:26px; border-radius:6px; background:transparent!important; box-shadow:none!important;
  transform:none!important; z-index:2; font-size:13px!important; }
#x.v .pl .abm-body .abb.on { background:var(--ink)!important; color:var(--bg)!important; }
#x.v .pl .mfad { height:32px; margin:0 4px; }
#x.v .pl .mtrack { height:32px; background:none!important; box-shadow:none!important; border-radius:0; overflow:visible; }
#x.v .pl .mfill { left:-47px; padding-right:47px; box-sizing:content-box; border-radius:7px 0 0 7px; top:1px; bottom:1px; }
#x.v .pl .mmid { top:6px; bottom:6px; }
#x.v .pl .mcap { top:0; height:32px; }
#x.v .pl .mpct { position:absolute; top:0; height:32px; display:flex; align-items:center; font-size:13px; font-weight:600;
  color:var(--ink); font-variant-numeric:tabular-nums; z-index:2; pointer-events:none; }
#x.v .pl .mval { display:none; }
#x.v .pl .abm .ph .meta { flex:1; }
#x.v .pl .mtl { font-size:12px; color:var(--muted); margin-right:6px; }
#x.v .pl .mtime small { display:block; padding:2px 9px; border-radius:10px; background:#0A0B0E; color:#E7E8ED; font-size:12px;
  font-weight:600; line-height:15px; box-shadow:inset 0 1px 0 #000; white-space:nowrap; }
#x.v .pl.th-light .mtime small { background:#2B2E36; box-shadow:inset 0 1px 0 #1B1D22; }
#x.v .pl.st-soft .mtime small { background:none; box-shadow:none; color:var(--muted); font-weight:500; padding:2px 4px; }
"""

THIN_SENDS = """
/* The handle of a send becomes a thin line at the end of the fill, so it never hides the name or the value. */
#x.v .pl .tcap { width:3px; margin-left:4.5px; border-radius:2px; box-shadow:none; }
#x.v .pl .tcap::after { display:none; }
"""

THIN_MORPH = """
#x.v .pl .mcap { width:3px; margin-left:4.5px; border-radius:2px; box-shadow:none; }
#x.v .pl .mcap::after { display:none; }
"""

SIDE_BY_SIDE = """
/* Room send: the two faders stay on one line. The panel loses its label row: 102 -> 86. */
#x.v .pl .rsend { height:86px; }
#x.v .pl .rsend-bars { height:32px; }
#x.v .pl .rigcol { grid-template-rows:minmax(0,1fr) 86px minmax(0,1fr); }
"""

STACKED = """
/* Room send: one fader above the other, each as wide as the morph groove (312). 102 -> 130. */
#x.v .pl .rsend { height:130px; }
#x.v .pl .rsend-bars { height:76px; grid-template-columns:1fr; gap:12px; }
#x.v .pl .rigcol { grid-template-rows:minmax(0,1fr) 130px minmax(0,1fr); }
#x.v .pl .grid { height:684px; }
"""

MACROS = """
#x.v .pl .macros { margin:0 24px 12px; height:171px; box-sizing:border-box; padding:8px 12px 12px; display:flex; flex-direction:column; }
#x.v .pl .macros .mrow { display:grid; grid-template-columns:repeat(8,1fr); justify-items:center; margin-top:1px; }
#x.v .pl .macros .ctl { width:92px; }
#x.v .pl .macros .ctl .tile { width:68px; height:68px; border-radius:17px; }
#x.v .pl .macros .ctl .tile .ic svg { width:44px; height:44px; }
#x.v .pl .macros .ctl.free { --ink:var(--dimc); --muted:var(--dimc); color:var(--dimc); }
#x.v .pl.st-screen .macros .ctl.free .lab small { color:#4B4D56; }
#x.v .pl.st-screen.th-light .macros .ctl.free .lab small { color:#62656F; }
#x.v .pl .macros .mhide { margin-left:auto; height:28px; border-radius:14px; padding:0 14px; font-size:12px; font-weight:500; color:var(--muted); }
"""

def dial(v, free=False):
    """A dial that follows its value, as every tile icon does."""
    import math
    r, cx, cy = 14.0, 22.0, 23.0
    def pt(a):
        return cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))
    def arc(a0, a1):
        x0, y0 = pt(a0); x1, y1 = pt(a1)
        large = 1 if (a1 - a0) > 180 else 0
        return f"M{x0:.2f} {y0:.2f} A{r} {r} 0 {large} 1 {x1:.2f} {y1:.2f}"
    start, sweep = 135.0, 270.0
    end = start + sweep * v
    px, py = pt(end)
    ink = "var(--dimc)" if free else "var(--ink)"
    back = "var(--dimc)"
    value = "" if v <= 0.001 else f'<path d="{arc(start, end)}" fill="none" stroke="{ink}" stroke-width="3" stroke-linecap="round"/>'
    return (f'<svg viewBox="0 0 44 44"><path d="{arc(start, start + sweep)}" fill="none" stroke="{back}" stroke-width="3" stroke-linecap="round"/>'
            f'{value}<circle cx="{px:.2f}" cy="{py:.2f}" r="3.2" fill="{ink}"/></svg>')

def macros_html():
    items = [("Grit", .40), ("Space", .65), ("Dark", 0.0), ("Wide", .80), ("Throw", 0.0), ("Macro 6", None), ("Macro 7", None), ("Macro 8", None)]
    tiles = ""
    for name, v in items:
        free = v is None
        text = "Free" if free else f"{round(v * 100)}%"
        tiles += (f'<div class="ctl{" free" if free else ""}"><div class="tile"><div class="ic">{dial(0 if free else v, free)}</div></div>'
                  f'<div class="lab"><span class="ln">{name}</span><small>{text}</small></div></div>')
    return ('<section class="panel macros" aria-label="Macros"><div class="ph"><h3>Macros</h3>'
            '<span class="meta">one knob moves the controls you link to it</span>'
            '<button class="flip raised mhide">Hide</button></div>'
            f'<div class="mrow">{tiles}</div></section>')

def js_for(macros, morph, time_text="4 bars"):
    js = "const root=document.querySelector('.pl'); document.getElementById('x').classList.add('v');"
    if macros:
        where = "afterend" if macros == "bottom" else "beforebegin"
        js += f"root.querySelector('main.grid').insertAdjacentHTML('{where}', {json.dumps(macros_html())});"
    if morph:
        js += """
        const m=api.S.abm, ph=root.querySelector('.abm .ph'), mf=root.querySelector('.mfad');
        ph.insertAdjacentHTML('beforeend','<span class="meta">editing '+api.S.ab+'</span><span class="mtl">Time</span><span class="mtime"><small>%s</small></span>');
        if(m>0.004&&m<0.996){ const s=document.createElement('span'); s.className='mpct'; s.textContent=Math.round(m*100)+'%%';
          if(m<0.5) s.style.left='calc(50%% + 10px)'; else s.style.right='calc(50%% + 10px)'; mf.appendChild(s); }
        """ % time_text
    return js

def shot(name, css="", js="", state=None, height=736, theme="dark", style="screen", scale=1.0, crop=None):
    st = dict(state or {})
    st.update({"theme": theme, "themeMode": theme})
    opt = {"scale": 1, "interactive": True, "style": style, "state": st, "standalone": False}
    cx, cy, cw, ch = crop or (0, 0, 960, height)
    script = f"""<script>
window.addEventListener('load', () => setTimeout(() => {{
  const api = TM.mount(document.getElementById('x'), {json.dumps(opt)});
  {js}
}}, 200));
</script>"""
    body = f"""<body style="margin:0;padding:0;background:#000;overflow:hidden">
<style>html,body{{margin:0;padding:0}}
#x{{width:960px;height:{height}px;position:relative;transform:scale({scale}) translate({-cx}px,{-cy}px);transform-origin:top left}}
#x.v .pl{{height:{height}px}}
{css}</style>
<div id="x"></div>{script}</body></html>"""
    out = here / name
    with tempfile.TemporaryDirectory() as tmp:
        html = pathlib.Path(tmp) / "shot.html"
        html.write_text(head + body)
        w, h = int(cw * scale), int(ch * scale)
        r = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", f"--window-size={w},{h}",
                            "--virtual-time-budget=3000", f"--screenshot={out}", html.as_uri()], capture_output=True, text=True)
    if not out.exists():
        sys.exit("Chrome made no picture:\n" + r.stderr[-2000:])
    print("saved", out.name, f"({w} x {h})")
    return out

MID = {"abm": 0.62, "ab": "B", "send_clean": 0.35, "send_amp": 1.0}
END = {"abm": 1.0, "ab": "B", "send_clean": 0.0, "send_amp": 1.0}

if __name__ == "__main__":
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    jobs = {
        # close-ups of the Amp and Room column, top part (A/B Morph, Amp, Room send)
        "close-today.png":   dict(state=MID, crop=(130, 60, 358, 450), scale=2),
        "close-one-line.png": dict(css=FADERS + SIDE_BY_SIDE, js=js_for(None, True), state=MID, crop=(130, 60, 358, 450), scale=2),
        "close-one-line-thin.png": dict(css=FADERS + SIDE_BY_SIDE + THIN_SENDS, js=js_for(None, True), state=MID, crop=(130, 60, 358, 450), scale=2),
        "close-one-line-thin-all.png": dict(css=FADERS + SIDE_BY_SIDE + THIN_SENDS + THIN_MORPH, js=js_for(None, True), state=MID, crop=(130, 60, 358, 450), scale=2),
        "close-stacked.png": dict(css=FADERS + STACKED, js=js_for(None, True), state=MID, height=764, crop=(130, 60, 358, 478), scale=2),
        "close-one-line-light.png": dict(css=FADERS + SIDE_BY_SIDE + THIN_SENDS, js=js_for(None, True), state=MID, theme="light", crop=(130, 60, 358, 450), scale=2),
        # the whole window
        "full-bottom.png": dict(css=FADERS + SIDE_BY_SIDE + THIN_SENDS + MACROS, js=js_for("bottom", True), state=MID, height=919),
        "full-top.png":    dict(css=FADERS + SIDE_BY_SIDE + THIN_SENDS + MACROS, js=js_for("top", True), state=MID, height=919),
        "full-bottom-light.png": dict(css=FADERS + SIDE_BY_SIDE + THIN_SENDS + MACROS, js=js_for("bottom", True), state=MID, height=919, theme="light"),
        "full-today.png":  dict(state=MID),
    }
    for name, kw in jobs.items():
        if only and only not in name:
            continue
        shot(name, **kw)
