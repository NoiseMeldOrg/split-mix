"""Build the mockup pages into design/mockup/built/, one self-contained HTML file each.

Run from anywhere:  python3 design/mockup/build.py
Then open a page:   open design/mockup/built/1-plugin.html
"""
import base64, pathlib, sys

here = pathlib.Path(__file__).resolve().parent
# "--embed DIR" writes pages with no page colors of their own, for showing inside a chat app.
embed = "--embed" in sys.argv
out = pathlib.Path(sys.argv[sys.argv.index("--embed") + 1]) if embed else here / "built"
out.mkdir(parents=True, exist_ok=True)

css = (here / "kit.css").read_text()
logo = "data:image/png;base64," + base64.b64encode((here / "nm-logo-144.png").read_bytes()).decode()
js = (here / "kit.js").read_text().replace("__NM_LOGO__", logo)

# The pages were first shown inside a chat app that supplies these page colors.
# Standing alone in a browser, they need their own.
page = """
:root{ --foreground:#1b1c20; --muted-foreground:#666a76; --border:#d6d8de; --radius:12px;
  --font-sans:system-ui,-apple-system,'Segoe UI',sans-serif; }
@media (prefers-color-scheme: dark){ :root{ --foreground:#e7e8ed; --muted-foreground:#9a9da8; --border:#34363d; } html{ background:#101114; } }
body{ margin:0 auto; padding:24px 16px 48px; max-width:1000px; }
"""

for body in sorted(here.glob("*.body.html")):
    name = body.name[: -len(".body.html")]
    html = (
        "<!doctype html><html><head><meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'>"
        f"<title>Split Mix design: {name}</title>"
        f"<style>{'' if embed else page}{css}</style><script>{js}</script></head><body>{body.read_text()}</body></html>"
    )
    (out / f"{name}.html").write_text(html)
    print("built", name)
