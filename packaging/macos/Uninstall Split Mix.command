#!/usr/bin/env bash
# Uninstalls Split Mix on macOS. Preserves user presets and local settings.
set -euo pipefail

echo "Split Mix Uninstaller (Noise Meld)"
echo
echo "This will remove:"
echo "  - /Library/Audio/Plug-Ins/VST3/Split Mix.vst3"
echo "  - /Library/Audio/Plug-Ins/Components/Split Mix.component"
echo "  - /Library/Audio/Plug-Ins/CLAP/Split Mix.clap"
echo "  - /Applications/Split Mix.app"
echo "  - /usr/local/bin/splitmix-ctl"
echo "  - /Library/Application Support/Noise Meld/Split Mix"
echo
echo "Your presets in ~/Library/Audio/Presets/Noise Meld/Split Mix will NOT be removed."
echo

if [[ "${1:-}" != "--yes" ]]; then
  read -r -p "Continue with uninstall? [y/N] " reply
  if [[ ! "$reply" =~ ^[Yy]$ ]]; then
    echo "Cancelled."
    exit 0
  fi
fi

run_admin() {
  if [[ "$EUID" -eq 0 ]]; then
    "$@"
  else
    sudo "$@"
  fi
}

run_admin rm -rf \
  "/Library/Audio/Plug-Ins/VST3/Split Mix.vst3" \
  "/Library/Audio/Plug-Ins/Components/Split Mix.component" \
  "/Library/Audio/Plug-Ins/CLAP/Split Mix.clap" \
  "/Applications/Split Mix.app" \
  "/usr/local/bin/splitmix-ctl" \
  "/Library/Application Support/Noise Meld/Split Mix"

for pkg_id in \
  com.noisemeld.splitmix.vst3.pkg \
  com.noisemeld.splitmix.au.pkg \
  com.noisemeld.splitmix.clap.pkg \
  com.noisemeld.splitmix.standalone.pkg \
  com.noisemeld.splitmix.support.pkg; do
  run_admin pkgutil --forget "$pkg_id" >/dev/null 2>&1 || true
done

killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

echo
echo "Split Mix has been removed. Restart your DAW if it is open."
