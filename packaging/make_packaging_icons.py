"""Generate installer logos for macOS (.pkg) and Windows (.ico) from resources/icons/.

Run from anywhere:
  python3 packaging/make_packaging_icons.py

Uses macOS `sips` and Python's standard library only (no Pillow required).
Writes:
  packaging/macos/logo.png         144 dpi transparent PNG with bottom-left padding (Light Installer)
  packaging/macos/logo-dark.png    144 dpi transparent PNG with bottom-left padding (Dark Installer)
  packaging/windows/split-mix.ico  Multi-resolution ICO (16, 32, 48, 64, 128, 256 px)
"""
import pathlib
import struct
import subprocess
import tempfile
import zlib

repo = pathlib.Path(__file__).resolve().parent.parent
icon_big = repo / "resources" / "icons" / "split-mix-1024.png"
icon_small = repo / "resources" / "icons" / "split-mix-32.png"


def set_png_dpi(png_bytes: bytes, dpi: int) -> bytes:
    """Insert or replace the PNG pHYs chunk so macOS Installer draws at exact Retina pt size."""
    sig = png_bytes[:8]
    assert sig == b"\x89PNG\r\n\x1a\n"
    ppm = round(dpi / 0.0254)
    phys_data = struct.pack(">IIB", ppm, ppm, 1)
    phys_chunk = struct.pack(">I", len(phys_data)) + b"pHYs" + phys_data + struct.pack(">I", zlib.crc32(b"pHYs" + phys_data) & 0xFFFFFFFF)

    out = bytearray(sig)
    pos = 8
    inserted = False
    while pos < len(png_bytes):
        length = struct.unpack(">I", png_bytes[pos : pos + 4])[0]
        ctype = png_bytes[pos + 4 : pos + 8]
        chunk = png_bytes[pos : pos + 12 + length]
        pos += 12 + length
        if ctype == b"pHYs":
            continue
        out.extend(chunk)
        if ctype == b"IHDR" and not inserted:
            out.extend(phys_chunk)
            inserted = True
    return bytes(out)


def make_padded_installer_logo(src_png: pathlib.Path, out_png: pathlib.Path, glyph_px: int = 128, pad_left: int = 48, pad_bottom: int = 40) -> None:
    """Create a 144 dpi transparent PNG with bottom-left padding using Chrome headless."""
    chrome = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
    w = pad_left + glyph_px + 16
    h = glyph_px + pad_bottom + 16
    html = f"""<!doctype html><html><body style="margin:0;padding:0;background:transparent;overflow:hidden">
<div style="width:{w}px;height:{h}px;position:relative">
  <img src="{src_png.as_uri()}" style="position:absolute;left:{pad_left}px;bottom:{pad_bottom}px;width:{glyph_px}px;height:{glyph_px}px;display:block"/>
</div></body></html>"""
    with tempfile.TemporaryDirectory() as tmp:
        f = pathlib.Path(tmp) / "logo.html"
        raw = pathlib.Path(tmp) / "raw.png"
        f.write_text(html, encoding="utf-8")
        subprocess.run(
            [chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars",
             "--default-background-color=00000000", f"--window-size={w},{h}",
             f"--screenshot={raw}", f.as_uri()],
            check=True, capture_output=True, text=True,
        )
        out_png.parent.mkdir(parents=True, exist_ok=True)
        out_png.write_bytes(set_png_dpi(raw.read_bytes(), 144))
    print(out_png.relative_to(repo))


def make_windows_ico(out_ico: pathlib.Path) -> None:
    """Pack multi-resolution PNG frames (16, 32, 48, 64, 128, 256) into a valid Windows .ico."""
    sizes = [16, 32, 48, 64, 128, 256]
    frames: list[tuple[int, bytes]] = []
    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = pathlib.Path(tmp)
        for sz in sizes:
            src = icon_small if sz <= 32 else icon_big
            dst = tmp_dir / f"icon-{sz}.png"
            subprocess.run(["sips", "-z", str(sz), str(sz), str(src), "--out", str(dst)], check=True, capture_output=True)
            frames.append((sz, dst.read_bytes()))

    # ICONDIR header: reserved(0), type(1=ICO), count
    header = struct.pack("<HHH", 0, 1, len(frames))
    offset = 6 + 16 * len(frames)
    directory = bytearray()
    payload = bytearray()
    for sz, data in frames:
        w = 0 if sz >= 256 else sz
        h = 0 if sz >= 256 else sz
        directory.extend(struct.pack("<BBBBHHII", w, h, 0, 0, 1, 32, len(data), offset))
        payload.extend(data)
        offset += len(data)

    out_ico.parent.mkdir(parents=True, exist_ok=True)
    out_ico.write_bytes(header + bytes(directory) + bytes(payload))
    print(out_ico.relative_to(repo))


if __name__ == "__main__":
    make_padded_installer_logo(icon_big, repo / "packaging" / "macos" / "logo.png")
    make_padded_installer_logo(icon_big, repo / "packaging" / "macos" / "logo-dark.png")
    make_windows_ico(repo / "packaging" / "windows" / "split-mix.ico")
