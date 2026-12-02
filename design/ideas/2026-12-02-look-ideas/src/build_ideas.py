"""Build the Split Mix look-ideas page: one self-contained HTML file.

It reads the locked kit (kit.css, kit.js, the fonts, the logo) and changes none of it.
Usage: python3 build_ideas.py <path to split-mix/design/mockup> <output.html> [body.html]
"""
import base64, pathlib, sys

kit = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2])
here = pathlib.Path(__file__).resolve().parent


def b64(path):
    return base64.b64encode(path.read_bytes()).decode()


fonts = (
    "@font-face{font-family:'Outfit';font-style:normal;font-weight:300 600;font-display:block;"
    f"src:url(data:font/woff2;base64,{b64(kit / 'fonts' / 'outfit-latin.woff2')}) format('woff2');}}"
    "@font-face{font-family:'Unbounded';font-style:normal;font-weight:300 400;font-display:block;"
    f"src:url(data:font/woff2;base64,{b64(kit / 'fonts' / 'unbounded-latin.woff2')}) format('woff2');}}"
)
logo = "data:image/png;base64," + b64(kit / "nm-logo-144.png")
kit_js = (kit / "kit.js").read_text().replace("__NM_LOGO__", logo)
# The kit is one closed function. The ideas code needs the kit's own names (T, UNIT, IC),
# so it is put inside that function, just before its end. The kit file on disk is not changed.
end = kit_js.rstrip().rfind("})();")
assert end > 0, "kit.js no longer ends with })();"
kit_js = kit_js[:end] + (here / "ideas.js").read_text() + "\n" + kit_js[end:]

html = (
    "<!doctype html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Split Mix look ideas</title>"
    f"<style>{fonts}{(kit / 'kit.css').read_text()}{(here / 'ideas.css').read_text()}</style>"
    f"<script>{kit_js}</script>"
    f"</head><body>{(pathlib.Path(sys.argv[3]) if len(sys.argv) > 3 else here / 'body.html').read_text()}</body></html>"
)
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(html)
print("built", out, len(html), "bytes")
