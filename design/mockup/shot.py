"""Take a picture of the mockup, at the plugin's own size (960 by 736 at 100%).

Use it to compare the plugin with the mockup, or to show Michael a mockup state.
It uses Google Chrome with no window. The Playwright browser tools cannot open these
pages (they refuse file: links), and Python's Playwright is not installed.

Run from anywhere, after `python3 design/mockup/build.py`:

  python3 design/mockup/shot.py out.png
  python3 design/mockup/shot.py out.png --theme dark --style soft
  python3 design/mockup/shot.py out.png --js "api.picker('amp',1)"
  python3 design/mockup/shot.py out.png --js "api.picker('amp',1)" --scroll-sheet-end
  python3 design/mockup/shot.py out.png --state '{"ampStereo":true}' --js "api.settings()"
  python3 design/mockup/shot.py out.png --standalone --js "api.settings()"
  python3 design/mockup/shot.py out.png --scale 2      (a sharp picture, 1920 by 1472)

--js runs after the plugin is drawn, with `api` set to the mockup's own controls: picker(k, tab),
knobs(k), settings(), about(), presets(), ctlSheet(id), layerSheet(k), cabSheet(), setHelp(true),
toast(text), paint(), and `api.S`, the whole state (change it, then call api.paint()).
The names are in `plugin()` in design/mockup/kit.js.
"""
import argparse, json, pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
chrome = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument("out", help="the picture to write (.png)")
ap.add_argument("--theme", choices=["light", "dark"], default="light")
ap.add_argument("--style", choices=["screen", "soft"], default="screen")
ap.add_argument("--state", default="{}", help="JSON merged into the mockup's state before it draws")
ap.add_argument("--js", default="", help="JavaScript run after it draws; `api` is the mockup")
ap.add_argument("--scroll-sheet-end", action="store_true", help="scroll the open sheet's list to its end")
ap.add_argument("--standalone", action="store_true", help="the standalone app's settings")
ap.add_argument("--scale", type=float, default=1.0)
args = ap.parse_args()

page = (here / "built" / "1-plugin.html").read_text()
head = page[: page.index("<body")]
state = json.loads(args.state)
state.update({"theme": args.theme, "themeMode": args.theme})
opt = {"scale": 1, "interactive": True, "style": args.style, "state": state, "standalone": args.standalone}

script = f"""
<script>
window.addEventListener('load', () => setTimeout(() => {{
  const api = TM.mount(document.getElementById('x'), {json.dumps(opt)});
  {args.js};
  {"setTimeout(() => document.querySelectorAll('.sheet .body').forEach(b => b.scrollTop = 1e6), 100);" if args.scroll_sheet_end else ""}
}}, 200));
</script>"""
body = f"""<body style="margin:0;padding:0;background:#000;overflow:hidden">
<style>html,body{{margin:0;padding:0}} #x{{width:960px;height:736px;position:relative;
transform:scale({args.scale});transform-origin:top left}}</style>
<div id="x"></div>{script}</body></html>"""

with tempfile.TemporaryDirectory() as tmp:
    html = pathlib.Path(tmp) / "shot.html"
    html.write_text(head + body)
    out = pathlib.Path(args.out).resolve()
    w, h = int(960 * args.scale), int(736 * args.scale)
    result = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars",
                             f"--window-size={w},{h}", "--virtual-time-budget=3000",
                             f"--screenshot={out}", html.as_uri()],
                            capture_output=True, text=True)
    if not out.exists():
        sys.exit("Chrome made no picture:\n" + result.stderr[-2000:])
    print(out)
