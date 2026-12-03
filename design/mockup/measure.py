"""Print where parts of the mockup are, in points on the plugin's 960 by 736 layout.

Use it to place a part in the plugin exactly where the mockup has it. Like shot.py, it runs
Google Chrome with no window. Run after `python3 design/mockup/build.py`:

  python3 design/mockup/measure.py ".unit.amp .sel button, .unit.amp .meta"
  python3 design/mockup/measure.py ".sheet .rowp" --js "api.picker('amp',1)"

Each line: the part's class, the start of its text, x, y, width and height. `--js` works as in
shot.py (`api` is the mockup's own controls and state).
"""
import argparse, html, json, pathlib, subprocess, tempfile

here = pathlib.Path(__file__).resolve().parent
chrome = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument("selector", help="a CSS selector, as for document.querySelectorAll")
ap.add_argument("--js", default="", help="JavaScript run after the mockup draws; `api` is the mockup")
ap.add_argument("--theme", choices=["light", "dark"], default="light")
ap.add_argument("--style", choices=["screen", "soft"], default="screen")
args = ap.parse_args()

page = (here / "built" / "1-plugin.html").read_text()
head = page[: page.index("<body")]
opt = {"scale": 1, "interactive": True, "style": args.style, "state": {"theme": args.theme, "themeMode": args.theme}}
script = f"""<script>window.addEventListener('load', () => setTimeout(() => {{
  const api = TM.mount(document.getElementById('x'), {json.dumps(opt)});
  {args.js};
  setTimeout(() => {{
    const r = document.getElementById('x').getBoundingClientRect(), out = [];
    document.querySelectorAll({json.dumps(args.selector)}).forEach(e => {{
      const b = e.getBoundingClientRect();
      if (b.width > 0) out.push([String(e.className || e.tagName), (e.textContent || '').trim().slice(0, 40),
        +(b.x - r.x).toFixed(1), +(b.y - r.y).toFixed(1), +b.width.toFixed(1), +b.height.toFixed(1)]);
    }});
    const p = document.createElement('pre'); p.id = 'OUT'; p.textContent = JSON.stringify(out); document.body.appendChild(p);
  }}, 300);
}}, 200));</script>"""
body = f'<body style="margin:0"><div id="x" style="width:960px;height:736px;position:relative"></div>{script}</body></html>'

with tempfile.TemporaryDirectory() as tmp:
    f = pathlib.Path(tmp) / "measure.html"
    f.write_text(head + body)
    dom = subprocess.run([chrome, "--headless=new", "--disable-gpu", "--virtual-time-budget=3000", "--dump-dom", f.as_uri()],
                         capture_output=True, text=True).stdout
    start = dom.find('id="OUT">')
    if start < 0:
        raise SystemExit("Chrome gave no result.")
    for row in json.loads(html.unescape(dom[start + 9: dom.find("</pre>", start)])):
        print(*row, sep="\t")
