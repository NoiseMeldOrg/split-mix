#!/usr/bin/env bash
# Copies a Split Mix build into this Mac's plugin folders, so a DAW can find it.
# Until the installers come in phase 6, this is how to install by hand.
#
# Usage: scripts/install-local.sh [build folder]   (default: build)

set -euo pipefail

cd "$(dirname "$0")/.."
build_dir="${1:-build}"
artefacts="$build_dir/SplitMix_artefacts/Release"

if [[ "$(uname)" != "Darwin" ]]; then
  echo "This script is for the Mac. On Linux, copy the .vst3, .clap and .lv2 folders into ~/.vst3, ~/.clap and ~/.lv2." >&2
  exit 1
fi

if [[ ! -d "$artefacts" ]]; then
  echo "No build in $artefacts. Build first: cmake --build $build_dir" >&2
  exit 1
fi

plugins="$HOME/Library/Audio/Plug-Ins"
mkdir -p "$plugins/VST3" "$plugins/Components" "$plugins/CLAP"

copy() {
  local from="$1" to="$2"
  if [[ -e "$from" ]]; then
    rm -rf "$to/$(basename "$from")"
    cp -R "$from" "$to/"
    echo "Installed $(basename "$from") in $to"
  else
    echo "Not built, skipped: $from"
  fi
}

copy "$artefacts/VST3/Split Mix.vst3" "$plugins/VST3"
copy "$artefacts/AU/Split Mix.component" "$plugins/Components"
copy "$artefacts/CLAP/Split Mix.clap" "$plugins/CLAP"
copy "$artefacts/Standalone/Split Mix.app" "$HOME/Applications"

ctl_bin="$build_dir/SplitMixCtl_artefacts/Release/splitmix-ctl"
if [[ -f "$ctl_bin" ]]; then
  if [[ -w /usr/local/bin ]]; then
    rm -f /usr/local/bin/splitmix-ctl
    cp "$ctl_bin" /usr/local/bin/splitmix-ctl
    echo "Installed splitmix-ctl in /usr/local/bin"
  else
    mkdir -p "$HOME/.local/bin"
    rm -f "$HOME/.local/bin/splitmix-ctl"
    cp "$ctl_bin" "$HOME/.local/bin/splitmix-ctl"
    echo "Installed splitmix-ctl in $HOME/.local/bin"
  fi
fi

# macOS keeps a list of Audio Units. Restarting its helper makes it see the new one.
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo "Done. Rescan plugins in your DAW."
