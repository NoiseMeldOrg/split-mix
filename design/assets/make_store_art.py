"""Make the store pictures for Gumroad: the cover (1920 by 1080) and the seller picture.

The cover shows the logo, the name, one line about the plugin, and a picture of the
real plugin. Run it again after the look of the plugin changes.

  python3 design/assets/make_store_art.py
  python3 design/assets/make_store_art.py --shot path/to/main-dark-200.png
  python3 design/assets/make_store_art.py --out somewhere/cover.png
  python3 design/assets/make_store_art.py --avatar-only

The seller picture (the avatar, 800 by 800) is the Noise Meld mark on white, with room
around it, because Gumroad shows it in a circle. It goes in the Gumroad profile, at
https://gumroad.com/profile. It needs no build: --avatar-only makes it alone.

With no --shot, it takes a new picture of the plugin with the test program
(`build/SplitMixUiTests_artefacts/Release/SplitMixUiTests --shots`), so build first.
It uses Google Chrome with no window, the same way as design/mockup/shot.py.

The square picture for the store (the thumbnail) is design/assets/split-mix-square-1024.png.
Gumroad wants a cover of at least 1280 by 720 and a square thumbnail of at least 600 by 600.
"""
import argparse, pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
repo = here.parent.parent
chrome = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
tests = repo / "build" / "SplitMixUiTests_artefacts" / "Release" / "SplitMixUiTests"

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument("--shot", help="a picture of the plugin (main-dark-200.png from --shots)")
ap.add_argument("--out", default=str(here / "store" / "gumroad-cover.png"))
ap.add_argument("--avatar-out", default=str(here / "store" / "gumroad-avatar.png"))
ap.add_argument("--avatar-only", action="store_true", help="make only the seller picture")
args = ap.parse_args()


def picture(html, out, w, h):
    """Save the page `html` as a picture of w by h, with Chrome and no window."""
    out = pathlib.Path(out).resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars",
                    "--force-device-scale-factor=1", f"--window-size={w},{h}",
                    "--virtual-time-budget=3000", f"--screenshot={out}", html.as_uri()],
                   check=True, capture_output=True)
    print(f"saved {out} ({w} x {h})")


A = 800  # the seller picture; the mark takes 56% so a circle cuts nothing off
with tempfile.TemporaryDirectory() as tmp:
    html = pathlib.Path(tmp) / "avatar.html"
    html.write_text(f"""<!doctype html><html><head><meta charset="utf-8"><style>
html, body {{ width: {A}px; height: {A}px; margin: 0; overflow: hidden; background: #FFFFFF; }}
img {{ position: absolute; left: 22%; top: 22%; width: 56%; height: 56%; }}
</style></head><body><img src="{(here / 'noise-meld-logo.png').as_uri()}"></body></html>""")
    picture(html, args.avatar_out, A, A)
if args.avatar_only:
    sys.exit(0)

W, H = 1920, 1080
logo = (here / "split-mix-logo.svg").read_text()
fonts = here.parent / "mockup" / "fonts"

with tempfile.TemporaryDirectory() as tmp:
    tmp = pathlib.Path(tmp)
    if args.shot:
        shot = pathlib.Path(args.shot).resolve()
    else:
        if not tests.exists():
            sys.exit(f"Build first: {tests} is missing. Or give --shot.")
        subprocess.run([str(tests), "--shots", str(tmp / "shots")], check=True, capture_output=True)
        shot = tmp / "shots" / "main-dark-200.png"
    if not shot.exists():
        sys.exit(f"No picture of the plugin at {shot}")

    page = f"""<!doctype html><html><head><meta charset="utf-8"><style>
@font-face {{ font-family: Outfit; src: url("{(fonts / 'outfit-latin.woff2').as_uri()}"); font-weight: 100 900; }}
@font-face {{ font-family: Unbounded; src: url("{(fonts / 'unbounded-latin.woff2').as_uri()}"); font-weight: 200 900; }}
* {{ box-sizing: border-box; margin: 0; padding: 0; }}
html, body {{ width: {W}px; height: {H}px; overflow: hidden; }}
body {{ background: linear-gradient(135deg, #22242C 0%, #14151A 45%, #0E0F12 100%); color: #E7E8ED;
       font-family: Outfit, sans-serif; position: relative; }}
.glow {{ position: absolute; border-radius: 50%; filter: blur(120px); opacity: .22; }}
.g1 {{ width: 620px; height: 620px; left: 620px; top: -160px; background: #2CCB98; }}
.g2 {{ width: 640px; height: 640px; left: 1180px; top: 260px; background: #DF5F2F; opacity: .20; }}
.g3 {{ width: 620px; height: 620px; left: 760px; top: 640px; background: #5C83F2; opacity: .24; }}
.shot {{ position: absolute; right: 72px; top: 84px; height: 912px; border-radius: 30px;
        border: 1px solid rgba(255,255,255,.10); box-shadow: 0 40px 90px rgba(0,0,0,.62), 0 6px 18px rgba(0,0,0,.5); }}
.left {{ position: absolute; left: 92px; top: 0; bottom: 0; width: 520px; display: flex; flex-direction: column; justify-content: center; }}
.logo svg {{ width: 136px; height: 136px; display: block; margin-left: -10px; }}
.name {{ font-family: Unbounded, sans-serif; font-weight: 300; font-size: 82px; letter-spacing: -.01em; line-height: 1; margin-top: 22px; white-space: nowrap; }}
.line {{ font-weight: 400; font-size: 48px; line-height: 1.16; margin-top: 44px; color: #E7E8ED; }}
.layers {{ display: flex; gap: 30px; margin-top: 40px; font-weight: 500; font-size: 34px; }}
.layers span {{ display: flex; align-items: center; gap: 12px; }}
.layers i {{ width: 16px; height: 16px; border-radius: 50%; display: block; }}
.foot {{ margin-top: 54px; font-size: 25px; line-height: 1.5; color: #8A8D98; }}
.foot b {{ color: #E7E8ED; font-weight: 500; }}
</style></head><body>
<div class="glow g1"></div><div class="glow g2"></div><div class="glow g3"></div>
<img class="shot" src="{shot.as_uri()}">
<div class="left">
  <div class="logo">{logo}</div>
  <div class="name">split mix</div>
  <div class="line">Play one synth<br>three ways at once.</div>
  <div class="layers">
    <span><i style="background:#2CCB98"></i>Clean</span>
    <span><i style="background:#DF5F2F"></i>Amp</span>
    <span><i style="background:#5C83F2"></i>Room</span>
  </div>
  <div class="foot"><b>Free and open source</b><br>VST3, AU, CLAP, LV2, Standalone<br>macOS, Windows, Linux</div>
</div>
</body></html>"""
    html = tmp / "cover.html"
    html.write_text(page)
    picture(html, args.out, W, H)
