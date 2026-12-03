#!/usr/bin/env bash
# Checks a Split Mix build on this Mac the way a strict DAW would, before a phase is called done:
# pluginval 1.0.4 at strictness 10 (with its window tests) on the VST3 and the AU, and auval.
# pluginval is downloaded once into build/tools/ (it is not in git). The AU is checked from
# ~/Library/Audio/Plug-Ins/Components, so run scripts/install-local.sh first.
#
# Usage: scripts/check-local.sh [build folder]   (default: build)

set -euo pipefail

cd "$(dirname "$0")/.."
build_dir="${1:-build}"
artefacts="$build_dir/SplitMix_artefacts/Release"
tools="$build_dir/tools"
pluginval="$tools/pluginval/pluginval.app/Contents/MacOS/pluginval"

if [[ ! -x "$pluginval" ]]; then
  mkdir -p "$tools/pluginval"
  curl -sSfL -o "$tools/pluginval.zip" "https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_macOS.zip"
  unzip -q -o "$tools/pluginval.zip" -d "$tools/pluginval"
fi

echo "== pluginval, VST3"
"$pluginval" --strictness-level 10 --validate-in-process "$artefacts/VST3/Split Mix.vst3"

echo "== auval"
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 2
auval -v aumf Spmx Nmld | tail -3

echo "== pluginval, AU"
"$pluginval" --strictness-level 10 --validate-in-process "$HOME/Library/Audio/Plug-Ins/Components/Split Mix.component"
