#!/usr/bin/env python3
"""Verify built Split Mix release artifacts before packaging and signing.

Usage:
  python3 packaging/verify-artifacts.py --platform macos|windows|linux --build-dir build --version 1.0.0
"""
import argparse
import json
import pathlib
import plistlib
import re
import struct
import subprocess
import sys


def fail(msg: str) -> None:
    print(f"VERIFY FAIL: {msg}", file=sys.stderr)
    sys.exit(1)


def ok(msg: str) -> None:
    print(f"VERIFY PASS: {msg}")


def parse_moduleinfo(path: pathlib.Path) -> dict:
    """Parse Steinberg VST3 moduleinfo.json (which allows JSON5 trailing commas)."""
    text = path.read_text(encoding="utf-8")
    cleaned = re.sub(r",(\s*[}\]])", r"\1", text)
    return json.loads(cleaned)


def check_exists(p: pathlib.Path, label: str) -> None:
    if not p.exists():
        fail(f"missing {label}: {p}")
    ok(f"found {label}")


def check_macos(repo: pathlib.Path, build: pathlib.Path, version: str) -> None:
    art = build / "SplitMix_artefacts" / "Release"
    vst3 = art / "VST3" / "Split Mix.vst3"
    au = art / "AU" / "Split Mix.component"
    clap = art / "CLAP" / "Split Mix.clap"
    app = art / "Standalone" / "Split Mix.app"
    ctl = build / "SplitMixCtl_artefacts" / "Release" / "splitmix-ctl"

    for p, label in [
        (vst3, "VST3 bundle"),
        (au, "AU bundle"),
        (clap, "CLAP bundle"),
        (app, "Standalone app"),
        (ctl, "splitmix-ctl"),
    ]:
        check_exists(p, label)

    # Check universal arm64 + x86_64 slices on all binaries and embedded scanner helpers.
    binaries = [
        vst3 / "Contents" / "MacOS" / "Split Mix",
        vst3 / "Contents" / "Helpers" / "SplitMixScanner",
        au / "Contents" / "MacOS" / "Split Mix",
        au / "Contents" / "Helpers" / "SplitMixScanner",
        clap / "Contents" / "MacOS" / "Split Mix",
        clap / "Contents" / "Helpers" / "SplitMixScanner",
        app / "Contents" / "MacOS" / "Split Mix",
        app / "Contents" / "Helpers" / "SplitMixScanner",
        ctl,
    ]
    for b in binaries:
        check_exists(b, f"Mach-O binary {b.name}")
        archs = subprocess.check_output(["lipo", "-archs", str(b)], text=True).strip().split()
        if "arm64" not in archs or "x86_64" not in archs:
            fail(f"{b} is not universal arm64+x86_64 (found: {archs})")
    ok("all macOS binaries and helpers are universal (arm64 + x86_64)")

    # Check Info.plist bundle IDs, versions, and AU component codes.
    for bundle in [vst3, au, clap, app]:
        plist_path = bundle / "Contents" / "Info.plist"
        with plist_path.open("rb") as f:
            info = plistlib.load(f)
        bid = info.get("CFBundleIdentifier", "")
        if bid != "com.noisemeld.splitmix":
            fail(f"{bundle.name} CFBundleIdentifier={bid!r}, expected 'com.noisemeld.splitmix'")
        ver = info.get("CFBundleShortVersionString", "")
        if ver != version:
            fail(f"{bundle.name} CFBundleShortVersionString={ver!r}, expected {version!r}")

    with (au / "Contents" / "Info.plist").open("rb") as f:
        au_info = plistlib.load(f)
    comps = au_info.get("AudioComponents", [])
    if not comps:
        fail("AU Info.plist missing AudioComponents")
    c = comps[0]
    if (c.get("type"), c.get("subtype"), c.get("manufacturer")) != ("aumf", "Spmx", "Nmld"):
        fail(f"AU codes mismatch: {c}")
    ok(f"macOS Info.plist bundle IDs, version {version}, and AU codes (aumf/Spmx/Nmld) match")

    # Check VST3 moduleinfo.json.
    mod_path = vst3 / "Contents" / "Resources" / "moduleinfo.json"
    check_exists(mod_path, "VST3 moduleinfo.json")
    mod = parse_moduleinfo(mod_path)
    if mod.get("Name") != "Split Mix" or mod.get("Version") != version:
        fail(f"moduleinfo.json mismatch: Name={mod.get('Name')!r}, Version={mod.get('Version')!r}")
    ok(f"VST3 moduleinfo.json matches Name='Split Mix', Version='{version}'")


def check_pe_x64(path: pathlib.Path) -> None:
    data = path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        fail(f"{path} is not a valid PE binary")
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_off + 6 > len(data) or data[pe_off : pe_off + 4] != b"PE\x00\x00":
        fail(f"{path} missing PE signature")
    machine = struct.unpack_from("<H", data, pe_off + 4)[0]
    if machine != 0x8664:
        fail(f"{path} PE machine=0x{machine:04x}, expected 0x8664 (x64)")


def check_windows(repo: pathlib.Path, build: pathlib.Path, version: str) -> None:
    art = build / "SplitMix_artefacts" / "Release"
    vst3_dll = art / "VST3" / "Split Mix.vst3" / "Contents" / "x86_64-win" / "Split Mix.vst3"
    vst3_scan = art / "VST3" / "Split Mix.vst3" / "Contents" / "x86_64-win" / "SplitMixScanner.exe"
    clap = art / "CLAP" / "Split Mix.clap"
    exe = art / "Standalone" / "Split Mix.exe"
    scanner = build / "SplitMixScanner_artefacts" / "Release" / "SplitMixScanner.exe"
    ctl = build / "SplitMixCtl_artefacts" / "Release" / "splitmix-ctl.exe"

    for p, label in [
        (vst3_dll, "VST3 x64 binary"),
        (vst3_scan, "VST3 embedded SplitMixScanner.exe"),
        (clap, "CLAP x64 binary"),
        (exe, "Standalone Split Mix.exe"),
        (scanner, "SplitMixScanner.exe"),
        (ctl, "splitmix-ctl.exe"),
    ]:
        check_exists(p, label)
        check_pe_x64(p)
    ok("all Windows binaries are valid PE x64 (0x8664)")

    mod_path = art / "VST3" / "Split Mix.vst3" / "Contents" / "Resources" / "moduleinfo.json"
    check_exists(mod_path, "VST3 moduleinfo.json")
    mod = parse_moduleinfo(mod_path)
    if mod.get("Name") != "Split Mix" or mod.get("Version") != version:
        fail(f"moduleinfo.json mismatch: Name={mod.get('Name')!r}, Version={mod.get('Version')!r}")
    ok(f"Windows VST3 moduleinfo.json matches Version='{version}'")


def check_elf_x64_and_glibc(path: pathlib.Path, max_glibc: tuple[int, int] = (2, 35)) -> None:
    data = path.read_bytes()
    if len(data) < 20 or data[:4] != b"\x7fELF":
        fail(f"{path} is not a valid ELF binary")
    machine = struct.unpack_from("<H", data, 18)[0]
    if machine != 0x3E:
        fail(f"{path} ELF machine=0x{machine:02x}, expected 0x3E (x86_64)")

    out = subprocess.check_output(["objdump", "-T", str(path)], text=True, stderr=subprocess.DEVNULL)
    versions = [tuple(int(x) for x in m.split(".")) for m in re.findall(r"GLIBC_(\d+(?:\.\d+)+)", out)]
    if versions:
        highest = max(versions)
        if highest[:2] > max_glibc:
            fail(f"{path} requires GLIBC_{'.'.join(str(x) for x in highest)} (> {max_glibc[0]}.{max_glibc[1]})")


def check_linux(repo: pathlib.Path, build: pathlib.Path, version: str) -> None:
    art = build / "SplitMix_artefacts" / "Release"
    vst3_so = art / "VST3" / "Split Mix.vst3" / "Contents" / "x86_64-linux" / "Split Mix.so"
    vst3_scan = art / "VST3" / "Split Mix.vst3" / "Contents" / "x86_64-linux" / "SplitMixScanner"
    clap = art / "CLAP" / "Split Mix.clap"
    lv2_so = art / "LV2" / "Split Mix.lv2" / "libSplit Mix.so"
    lv2_scan = art / "LV2" / "Split Mix.lv2" / "SplitMixScanner"
    lv2_ttl = art / "LV2" / "Split Mix.lv2" / "manifest.ttl"
    app = art / "Standalone" / "Split Mix"
    scanner = build / "SplitMixScanner_artefacts" / "Release" / "SplitMixScanner"
    ctl = build / "SplitMixCtl_artefacts" / "Release" / "splitmix-ctl"

    check_exists(lv2_ttl, "LV2 manifest.ttl")
    for p, label in [
        (vst3_so, "VST3 x86_64 binary"),
        (vst3_scan, "VST3 embedded SplitMixScanner"),
        (clap, "CLAP binary"),
        (lv2_so, "LV2 binary"),
        (lv2_scan, "LV2 embedded SplitMixScanner"),
        (app, "Standalone binary"),
        (scanner, "SplitMixScanner"),
        (ctl, "splitmix-ctl"),
    ]:
        check_exists(p, label)
        check_elf_x64_and_glibc(p)
    ok("all Linux binaries are ELF x86_64 with glibc <= 2.35")

    mod_path = art / "VST3" / "Split Mix.vst3" / "Contents" / "Resources" / "moduleinfo.json"
    check_exists(mod_path, "VST3 moduleinfo.json")
    mod = parse_moduleinfo(mod_path)
    if mod.get("Name") != "Split Mix" or mod.get("Version") != version:
        fail(f"moduleinfo.json mismatch: Name={mod.get('Name')!r}, Version={mod.get('Version')!r}")
    ok(f"Linux VST3 moduleinfo.json matches Version='{version}'")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--platform", choices=["macos", "windows", "linux"], required=True)
    ap.add_argument("--build-dir", default="build")
    ap.add_argument("--version", required=True)
    args = ap.parse_args()

    repo = pathlib.Path(__file__).resolve().parent.parent
    repo_ver = (repo / "VERSION").read_text(encoding="utf-8").strip()
    if repo_ver != args.version:
        fail(f"VERSION file is {repo_ver!r}, expected {args.version!r}")
    ok(f"VERSION file matches {args.version}")

    for doc in ["LICENSE", "THIRD_PARTY.md", "docs/user-guide.md"]:
        check_exists(repo / doc, doc)

    build = pathlib.Path(args.build_dir)
    if args.platform == "macos":
        check_macos(repo, build, args.version)
    elif args.platform == "windows":
        check_windows(repo, build, args.version)
    else:
        check_linux(repo, build, args.version)

    print("ALL ARTIFACT CHECKS PASSED")


if __name__ == "__main__":
    main()
