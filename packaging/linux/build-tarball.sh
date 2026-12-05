#!/usr/bin/env bash
# Builds the portable Linux .tar.gz archive for Split Mix (x86_64) with install.sh and uninstall.sh.
# Usage: packaging/linux/build-tarball.sh --build-dir build --out-dir dist --version 1.0.0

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

stage="$(mktemp -d "${TMPDIR:-/tmp}/splitmix-tar-XXXXXX")"
trap 'rm -rf "$stage"' EXIT

top="Split-Mix-${version}-Linux-x86_64"
root="$stage/$top"
mkdir -p "$root/vst3" "$root/clap" "$root/lv2" "$root/bin" "$root/lib" "$out_dir"

cp -R "$artefacts/VST3/Split Mix.vst3" "$root/vst3/"
cp "$artefacts/CLAP/Split Mix.clap" "$root/clap/Split Mix.clap"
cp -R "$artefacts/LV2/Split Mix.lv2" "$root/lv2/"
cp "$artefacts/Standalone/Split Mix" "$root/bin/split-mix"
cp "$ctl_bin" "$root/bin/splitmix-ctl"
cp "$scanner" "$root/lib/SplitMixScanner"
chmod 755 "$root/bin/split-mix" "$root/bin/splitmix-ctl" "$root/lib/SplitMixScanner"

cp "$repo_root/LICENSE" "$root/LICENSE"
cp "$repo_root/THIRD_PARTY.md" "$root/THIRD_PARTY.md"
cp "$repo_root/docs/user-guide.md" "$root/user-guide.md"

cat > "$root/install.sh" <<'EOF'
#!/usr/bin/env bash
# Installs Split Mix for the current user (default) or system-wide (--system).
set -euo pipefail

mode="user"
if [[ $# -eq 1 ]]; then
  case "$1" in
    --system) mode="system" ;;
    -h|--help)
      echo "Usage: ./install.sh [--system]"
      echo "  (no flags)  Install for the current user (~/.vst3, ~/.clap, ~/.lv2, ~/.local/bin)"
      echo "  --system    Install system-wide (/usr/lib/*, /usr/bin) (run with sudo)"
      exit 0
      ;;
    *)
      echo "Unknown option: $1 (try --help)" >&2
      exit 1
      ;;
  esac
elif [[ $# -gt 1 ]]; then
  echo "Too many arguments (try --help)" >&2
  exit 1
fi

cd "$(dirname "$0")"
if [[ "$mode" == "system" ]]; then
  vst3_dir="/usr/lib/vst3"
  clap_dir="/usr/lib/clap"
  lv2_dir="/usr/lib/lv2"
  bin_dir="/usr/bin"
  lib_dir="/usr/lib/split-mix"
else
  vst3_dir="$HOME/.vst3"
  clap_dir="$HOME/.clap"
  lv2_dir="$HOME/.lv2"
  bin_dir="$HOME/.local/bin"
  lib_dir="$HOME/.local/lib/split-mix"
fi

mkdir -p "$vst3_dir" "$clap_dir" "$lv2_dir" "$bin_dir" "$lib_dir"
rm -rf "$vst3_dir/Split Mix.vst3" "$clap_dir/Split Mix.clap" "$lv2_dir/Split Mix.lv2"
cp -R "vst3/Split Mix.vst3" "$vst3_dir/"
cp "clap/Split Mix.clap" "$clap_dir/Split Mix.clap"
cp -R "lv2/Split Mix.lv2" "$lv2_dir/"
rm -f "$bin_dir/split-mix" "$bin_dir/splitmix-ctl" "$lib_dir/SplitMixScanner"
cp "bin/split-mix" "$bin_dir/split-mix"
cp "bin/splitmix-ctl" "$bin_dir/splitmix-ctl"
cp "lib/SplitMixScanner" "$lib_dir/SplitMixScanner"
chmod 755 "$bin_dir/split-mix" "$bin_dir/splitmix-ctl" "$lib_dir/SplitMixScanner"

echo "Installed Split Mix:"
echo "  VST3: $vst3_dir/Split Mix.vst3"
echo "  CLAP: $clap_dir/Split Mix.clap"
echo "  LV2:  $lv2_dir/Split Mix.lv2"
echo "  Apps: $bin_dir/split-mix, $bin_dir/splitmix-ctl"
EOF

cat > "$root/uninstall.sh" <<'EOF'
#!/usr/bin/env bash
# Removes Split Mix installed by install.sh. Preserves user presets in ~/Documents/Noise Meld/Split Mix/Presets.
set -euo pipefail

mode="user"
if [[ $# -eq 1 ]]; then
  case "$1" in
    --system) mode="system" ;;
    -h|--help)
      echo "Usage: ./uninstall.sh [--system]"
      echo "  (no flags)  Remove per-user installation"
      echo "  --system    Remove system-wide installation (run with sudo)"
      exit 0
      ;;
    *)
      echo "Unknown option: $1 (try --help)" >&2
      exit 1
      ;;
  esac
elif [[ $# -gt 1 ]]; then
  echo "Too many arguments (try --help)" >&2
  exit 1
fi

if [[ "$mode" == "system" ]]; then
  rm -rf "/usr/lib/vst3/Split Mix.vst3" "/usr/lib/clap/Split Mix.clap" "/usr/lib/lv2/Split Mix.lv2" \
         "/usr/bin/split-mix" "/usr/bin/splitmix-ctl" "/usr/lib/split-mix"
else
  rm -rf "$HOME/.vst3/Split Mix.vst3" "$HOME/.clap/Split Mix.clap" "$HOME/.lv2/Split Mix.lv2" \
         "$HOME/.local/bin/split-mix" "$HOME/.local/bin/splitmix-ctl" "$HOME/.local/lib/split-mix"
fi

echo "Removed Split Mix. Your presets were left untouched."
EOF

chmod 755 "$root/install.sh" "$root/uninstall.sh"

tar_path="$out_dir/${top}.tar.gz"
tar -C "$stage" -czf "$tar_path" "$top"
echo "Built Linux tarball: $tar_path"
