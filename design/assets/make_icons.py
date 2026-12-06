"""Make the app icon pictures from the mockup's own drawing (IC.appIcon and IC.logo in kit.js).

Run it after a change to the logo, from anywhere:

  python3 design/assets/make_icons.py

It writes:

  resources/icons/split-mix-1024.png        the app icon, JUCE's ICON_BIG (three waves)
  resources/icons/split-mix-32.png          the small app icon, JUCE's ICON_SMALL (two thicker waves)
  resources/icons/linux/<size>.png          the Linux menu icon in nine sizes, 16 to 512 (packaging/linux/build-deb.sh)
  design/assets/split-mix-icon.svg          the app icon as a vector file
  design/assets/split-mix-icon-small.svg    the small app icon as a vector file
  design/assets/split-mix-logo.svg          the logo alone, orange, with no tile
  design/assets/split-mix-square-1024.png   the logo on a full dark square, for a store page

JUCE makes the app's icon file when cmake configures, so run cmake again after this script
(`cmake -S . -B build`). It uses Google Chrome with no window, like design/mockup/shot.py. The drawing has one source,
design/mockup/kit.js, so the plugin (src/ui/Icons.cpp, `logo`) is the only other copy to keep in step.
"""
import pathlib, re, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
repo = here.parent.parent
kit = (repo / "design" / "mockup" / "kit.js").read_text()
chrome = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"

def page(expr, px):
    return f"""<!doctype html><html><body style="margin:0;background:transparent">
<div id="x" style="width:{px}px;height:{px}px"></div><script>{kit}</script>
<script>const x = document.getElementById('x'); x.innerHTML = {expr};
const s = x.querySelector('svg'); s.setAttribute('width', {px}); s.setAttribute('height', {px}); s.style.display = 'block';</script>
</body></html>"""

def run(args, html):
    with tempfile.TemporaryDirectory() as tmp:
        f = pathlib.Path(tmp) / "icon.html"
        f.write_text(html)
        return subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars",
                               "--default-background-color=00000000", *args, f.as_uri()],
                              capture_output=True, text=True)

def png(expr, px, out):
    out.parent.mkdir(parents=True, exist_ok=True)
    out.unlink(missing_ok=True)   # so an old picture cannot hide a failed run
    result = run([f"--window-size={px},{px}", f"--screenshot={out}"], page(expr, px))
    if result.returncode != 0 or not out.exists():
        sys.exit("Chrome made no picture:\n" + result.stderr[-2000:])
    print(out.relative_to(repo))

def svg(expr, out):
    dom = run(["--dump-dom"], page(expr, 1024)).stdout
    found = re.search(r'<div id="x"[^>]*>(<svg.*?</svg>)</div>', dom, re.S)
    if not found:
        sys.exit("Chrome gave no drawing for " + out.name)
    text = found.group(1)
    text = re.sub(r' (width|height)="1024"', "", text)
    text = re.sub(r'(<svg[^>]*?) style="[^"]*"', r"\1", text, count=1)   # the page's own styling
    text = text.replace("var(--logo,#DF5F2F)", "#DF5F2F")
    text = text.replace("<svg ", '<svg xmlns="http://www.w3.org/2000/svg" ', 1)
    out.write_text(text + "\n")
    print(out.relative_to(repo))

png("TM.IC.appIcon(false)", 1024, repo / "resources" / "icons" / "split-mix-1024.png")
png("TM.IC.appIcon(true)", 32, repo / "resources" / "icons" / "split-mix-32.png")
# The Linux menu icon, in the sizes the hicolor icon theme knows (it has no 1024). 32 and below use the small drawing.
for px in (16, 22, 24, 32, 48, 64, 128, 256, 512):
    png(f"TM.IC.appIcon({'true' if px <= 32 else 'false'})", px, repo / "resources" / "icons" / "linux" / f"{px}.png")
png("TM.IC.appIcon(false, true)", 1024, here / "split-mix-square-1024.png")
svg("TM.IC.appIcon(false)", here / "split-mix-icon.svg")
svg("TM.IC.appIcon(true)", here / "split-mix-icon-small.svg")
svg("TM.IC.logo()", here / "split-mix-logo.svg")
