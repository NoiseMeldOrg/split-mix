#!/usr/bin/env bash
# Builds the Debian/Ubuntu .deb package for Split Mix (amd64).
# Usage: packaging/linux/build-deb.sh --build-dir build --out-dir dist --version 1.0.0

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../.." && pwd)"
build_dir="$repo_root/build"
out_dir="$repo_root/dist"
version="$(tr -d '[:space:]' < "$repo_root/VERSION")"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-dir) build_dir="$2"; shift 2 ;;
    --out-dir)   out_dir="$2"; shift 2 ;;
    --version)   version="$2"; shift 2 ;;
    *) echo "Unknown argument: $1" >&2; exit 1 ;;
  esac
done

# The sizes of the menu icon: the ones the hicolor icon theme knows. It has no 1024.
icon_sizes=(16 22 24 32 48 64 128 256 512)

artefacts="$build_dir/SplitMix_artefacts/Release"
scanner="$build_dir/SplitMixScanner_artefacts/Release/SplitMixScanner"
ctl_bin="$build_dir/SplitMixCtl_artefacts/Release/splitmix-ctl"

for req in \
  "$artefacts/VST3/Split Mix.vst3" \
  "$artefacts/CLAP/Split Mix.clap" \
  "$artefacts/LV2/Split Mix.lv2" \
  "$artefacts/Standalone/Split Mix" \
  "$scanner" \
  "$ctl_bin" \
  "$repo_root/LICENSE" \
  "$repo_root/THIRD_PARTY.md" \
  "$repo_root/docs/user-guide.md"; do
  if [[ ! -e "$req" ]]; then
    echo "Missing required artifact: $req" >&2
    exit 1
  fi
done

for px in "${icon_sizes[@]}"; do
  if [[ ! -e "$repo_root/resources/icons/linux/${px}.png" ]]; then
    echo "Missing icon: resources/icons/linux/${px}.png (make it with design/assets/make_icons.py)" >&2
    exit 1
  fi
done

stage="$(mktemp -d "${TMPDIR:-/tmp}/splitmix-deb-XXXXXX")"
trap 'rm -rf "$stage"' EXIT

root="$stage/pkg"
icon_name="com.noisemeld.splitmix"   # the same name as Icon= in split-mix.desktop
mkdir -p \
  "$root/DEBIAN" \
  "$root/usr/lib/vst3" \
  "$root/usr/lib/clap" \
  "$root/usr/lib/lv2" \
  "$root/usr/lib/split-mix" \
  "$root/usr/bin" \
  "$root/usr/share/applications" \
  "$root/usr/share/doc/split-mix" \
  "$out_dir"

cp -R "$artefacts/VST3/Split Mix.vst3" "$root/usr/lib/vst3/"
cp "$artefacts/CLAP/Split Mix.clap" "$root/usr/lib/clap/Split Mix.clap"
cp -R "$artefacts/LV2/Split Mix.lv2" "$root/usr/lib/lv2/"
cp "$artefacts/Standalone/Split Mix" "$root/usr/bin/split-mix"
cp "$ctl_bin" "$root/usr/bin/splitmix-ctl"
cp "$scanner" "$root/usr/lib/split-mix/SplitMixScanner"
chmod 755 "$root/usr/bin/split-mix" "$root/usr/bin/splitmix-ctl" "$root/usr/lib/split-mix/SplitMixScanner"

cp "$repo_root/packaging/linux/split-mix.desktop" "$root/usr/share/applications/split-mix.desktop"
# The menu icon. Its name is the app id, not "split-mix": KDE looks for "split-mix" in its
# own theme first, falls back to that theme's "split" icon, and never reaches ours.
for px in "${icon_sizes[@]}"; do
  icon_dir="$root/usr/share/icons/hicolor/${px}x${px}/apps"
  mkdir -p "$icon_dir"
  cp "$repo_root/resources/icons/linux/${px}.png" "$icon_dir/${icon_name}.png"
  chmod 644 "$icon_dir/${icon_name}.png"
done
cp "$repo_root/LICENSE" "$root/usr/share/doc/split-mix/copyright"
cp "$repo_root/THIRD_PARTY.md" "$root/usr/share/doc/split-mix/THIRD_PARTY.md"
cp "$repo_root/docs/user-guide.md" "$root/usr/share/doc/split-mix/user-guide.md"
chmod 644 \
  "$root/usr/share/applications/split-mix.desktop" \
  "$root/usr/share/doc/split-mix/copyright" \
  "$root/usr/share/doc/split-mix/THIRD_PARTY.md" \
  "$root/usr/share/doc/split-mix/user-guide.md"

installed_kb="$(du -sk "$root/usr" | awk '{print $1}')"

cat > "$root/DEBIAN/control" <<EOF
Package: split-mix
Version: ${version}
Section: sound
Priority: optional
Architecture: amd64
Installed-Size: ${installed_kb}
Maintainer: Noise Meld <michael@noisemeld.com>
Homepage: https://noisemeld.com
Depends: libc6 (>= 2.35), libstdc++6 (>= 11), libasound2t64 | libasound2, libfreetype6, libfontconfig1, libx11-6, libxext6, libxinerama1, libxrandr2, libxrender1, libxcursor1, libxcomposite1, libxi6, libgl1
Description: Parallel clean, amp, and room audio plugin by Noise Meld
 Split Mix plays one synth three ways at once: clean, through an amp, and
 through a room, with three touch-friendly mix bars. Includes VST3, CLAP,
 LV2, Standalone app, and the splitmix-ctl CLI/MCP bridge.
EOF
chmod 755 "$root/DEBIAN"
chmod 644 "$root/DEBIAN/control"

deb_path="$out_dir/split-mix_${version}_amd64.deb"
dpkg-deb --build --root-owner-group "$root" "$deb_path"
echo "Built Debian package: $deb_path"
