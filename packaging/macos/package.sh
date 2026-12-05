#!/usr/bin/env bash
# Builds (and optionally Developer ID signs + notarizes) the universal macOS Split Mix .pkg.
# Works locally on a Mac mini or inside GitHub Actions.
#
# Usage:
#   packaging/macos/package.sh \
#     --build-dir build \
#     --out-dir dist \
#     --version 1.0.0 \
#     [--sign-app "Developer ID Application: Bensolutions LLC (P8PLTH44DF)"] \
#     [--sign-installer "Developer ID Installer: Bensolutions LLC (P8PLTH44DF)"] \
#     [--keychain /path/to/signing.keychain-db] \
#     [--notary-profile "rapture-mac-notary"] \
#     [--notary-key /path/to/AuthKey.p8 --notary-key-id KEYID --notary-issuer ISSUER_UUID]

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../.." && pwd)"
build_dir="$repo_root/build"
out_dir="$repo_root/dist"
version="$(tr -d '[:space:]' < "$repo_root/VERSION")"
sign_app=""
sign_installer=""
keychain=""
notary_profile=""
notary_key=""
notary_key_id=""
notary_issuer=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-dir)      build_dir="$2"; shift 2 ;;
    --out-dir)        out_dir="$2"; shift 2 ;;
    --version)        version="$2"; shift 2 ;;
    --sign-app)       sign_app="$2"; shift 2 ;;
    --sign-installer) sign_installer="$2"; shift 2 ;;
    --keychain)       keychain="$2"; shift 2 ;;
    --notary-profile) notary_profile="$2"; shift 2 ;;
    --notary-key)     notary_key="$2"; shift 2 ;;
    --notary-key-id)  notary_key_id="$2"; shift 2 ;;
    --notary-issuer)  notary_issuer="$2"; shift 2 ;;
    *) echo "Unknown argument: $1" >&2; exit 1 ;;
  esac
done

artefacts="$build_dir/SplitMix_artefacts/Release"
ctl_bin="$build_dir/SplitMixCtl_artefacts/Release/splitmix-ctl"
mac_dir="$repo_root/packaging/macos"

for req in \
  "$artefacts/VST3/Split Mix.vst3" \
  "$artefacts/AU/Split Mix.component" \
  "$artefacts/CLAP/Split Mix.clap" \
  "$artefacts/Standalone/Split Mix.app" \
  "$ctl_bin" \
  "$repo_root/LICENSE" \
  "$repo_root/THIRD_PARTY.md" \
  "$repo_root/docs/user-guide.md"; do
  if [[ ! -e "$req" ]]; then
    echo "Missing required artifact: $req" >&2
    exit 1
  fi
done

stage="$(mktemp -d "${TMPDIR:-/tmp}/splitmix-pkg-XXXXXX")"
trap 'rm -rf "$stage"' EXIT

mkdir -p "$stage/roots/vst3" "$stage/roots/au" "$stage/roots/clap" "$stage/roots/standalone" \
         "$stage/roots/support/Library/Application Support/Noise Meld/Split Mix" \
         "$stage/roots/support/usr/local/bin" \
         "$stage/components" "$stage/resources" "$out_dir"

cp -R "$artefacts/VST3/Split Mix.vst3" "$stage/roots/vst3/"
cp -R "$artefacts/AU/Split Mix.component" "$stage/roots/au/"
cp -R "$artefacts/CLAP/Split Mix.clap" "$stage/roots/clap/"
cp -R "$artefacts/Standalone/Split Mix.app" "$stage/roots/standalone/"
cp "$ctl_bin" "$stage/roots/support/usr/local/bin/splitmix-ctl"
chmod 755 "$stage/roots/support/usr/local/bin/splitmix-ctl"

support_dir="$stage/roots/support/Library/Application Support/Noise Meld/Split Mix"
cp "$repo_root/LICENSE" "$support_dir/LICENSE.txt"
cp "$repo_root/THIRD_PARTY.md" "$support_dir/THIRD_PARTY.md"
cp "$repo_root/docs/user-guide.md" "$support_dir/User Guide.md"
cp "$mac_dir/Uninstall Split Mix.command" "$support_dir/Uninstall Split Mix.command"
chmod 755 "$support_dir/Uninstall Split Mix.command"

# Strip extended attributes/resource forks so codesign and pkgbuild never embed ._ AppleDouble files.
xattr -cr "$stage/roots" 2>/dev/null || true
export COPYFILE_DISABLE=1

# Optional Developer ID Application signing (strictly inside-out).
if [[ -n "$sign_app" ]]; then
  echo "== Signing macOS bundles and helpers with: $sign_app"
  kc_args=()
  if [[ -n "$keychain" ]]; then
    kc_args=(--keychain "$keychain")
  fi

  sign_one() {
    local target="$1"
    shift
    codesign --force --timestamp --options runtime ${kc_args[@]+"${kc_args[@]}"} "$@" --sign "$sign_app" "$target"
  }

  # 1. Inner SplitMixScanner helpers first (needs disable-library-validation to scan 3rd-party plugins).
  for bundle in \
    "$stage/roots/vst3/Split Mix.vst3" \
    "$stage/roots/au/Split Mix.component" \
    "$stage/roots/clap/Split Mix.clap" \
    "$stage/roots/standalone/Split Mix.app"; do
    sign_one "$bundle/Contents/Helpers/SplitMixScanner" --entitlements "$mac_dir/scanner.entitlements"
  done

  # 2. Standalone CLI/MCP binary.
  sign_one "$stage/roots/support/usr/local/bin/splitmix-ctl"

  # 3. Plugin bundles (no entitlements needed).
  sign_one "$stage/roots/vst3/Split Mix.vst3"
  sign_one "$stage/roots/au/Split Mix.component"
  sign_one "$stage/roots/clap/Split Mix.clap"

  # 4. Standalone app (needs disable-library-validation + audio-input).
  sign_one "$stage/roots/standalone/Split Mix.app" --entitlements "$mac_dir/standalone.entitlements"

  # 5. Strict verification on every signed helper, binary, and bundle (no deprecated --deep),
  #    plus verify TeamIdentifier matches the signing identity's team code.
  expected_team=""
  if [[ "$sign_app" =~ \(([A-Z0-9]{10})\)$ ]]; then
    expected_team="${BASH_REMATCH[1]}"
  fi
  for target in \
    "$stage/roots/vst3/Split Mix.vst3/Contents/Helpers/SplitMixScanner" \
    "$stage/roots/au/Split Mix.component/Contents/Helpers/SplitMixScanner" \
    "$stage/roots/clap/Split Mix.clap/Contents/Helpers/SplitMixScanner" \
    "$stage/roots/standalone/Split Mix.app/Contents/Helpers/SplitMixScanner" \
    "$stage/roots/support/usr/local/bin/splitmix-ctl" \
    "$stage/roots/vst3/Split Mix.vst3" \
    "$stage/roots/au/Split Mix.component" \
    "$stage/roots/clap/Split Mix.clap" \
    "$stage/roots/standalone/Split Mix.app"; do
    codesign --verify --strict --verbose=2 "$target"
    if [[ -n "$expected_team" ]]; then
      actual_team="$(codesign --display --verbose=4 "$target" 2>&1 | awk -F= '/^TeamIdentifier=/{print $2; exit}')"
      if [[ "$actual_team" != "$expected_team" ]]; then
        echo "TeamIdentifier mismatch on $target: got '$actual_team', expected '$expected_team'" >&2
        exit 1
      fi
    fi
  done
else
  echo "== Skipping Developer ID Application signing (unsigned rehearsal)"
fi

# Build non-relocatable component packages so installs always land in /Library/Audio/Plug-Ins and /Applications.
build_bundle_component() {
  local name="$1" root="$2" id="$3" loc="$4"
  local plist="$stage/${name}.plist"
  pkgbuild --analyze --root "$root" "$plist" >/dev/null
  python3 - "$plist" <<'PY'
import plistlib, sys
p = sys.argv[1]
with open(p, "rb") as f:
    items = plistlib.load(f)
if not items:
    sys.exit(f"pkgbuild --analyze produced no bundle items in {p}")
for item in items:
    item["BundleIsRelocatable"] = False
    item["BundleIsVersionChecked"] = False
    item["BundleHasStrictIdentifier"] = False
with open(p, "wb") as f:
    plistlib.dump(items, f)
PY
  pkgbuild \
    --root "$root" \
    --component-plist "$plist" \
    --identifier "$id" \
    --version "$version" \
    --install-location "$loc" \
    --ownership recommended \
    "$stage/components/${name}.pkg" >/dev/null
}

build_bundle_component "SplitMix-VST3"       "$stage/roots/vst3"       "com.noisemeld.splitmix.vst3.pkg"       "/Library/Audio/Plug-Ins/VST3"
build_bundle_component "SplitMix-AU"         "$stage/roots/au"         "com.noisemeld.splitmix.au.pkg"         "/Library/Audio/Plug-Ins/Components"
build_bundle_component "SplitMix-CLAP"       "$stage/roots/clap"       "com.noisemeld.splitmix.clap.pkg"       "/Library/Audio/Plug-Ins/CLAP"
build_bundle_component "SplitMix-Standalone" "$stage/roots/standalone" "com.noisemeld.splitmix.standalone.pkg" "/Applications"

pkgbuild \
  --root "$stage/roots/support" \
  --identifier "com.noisemeld.splitmix.support.pkg" \
  --version "$version" \
  --install-location "/" \
  --ownership recommended \
  "$stage/components/SplitMix-Support.pkg" >/dev/null

# Prepare Distribution.xml and installer resources.
sed "s/@VERSION@/$version/g" "$mac_dir/Distribution.xml" > "$stage/Distribution.xml"
cp "$mac_dir/welcome.html" "$stage/resources/welcome.html"
cp "$mac_dir/logo.png" "$stage/resources/logo.png"
cp "$mac_dir/logo-dark.png" "$stage/resources/logo-dark.png"
cp "$repo_root/LICENSE" "$stage/resources/LICENSE.txt"

unsigned_pkg="$stage/Split-Mix-${version}-macOS-unsigned.pkg"
final_pkg="$out_dir/Split-Mix-${version}-macOS.pkg"

productbuild \
  --distribution "$stage/Distribution.xml" \
  --resources "$stage/resources" \
  --package-path "$stage/components" \
  "$unsigned_pkg" >/dev/null

if [[ -n "$sign_installer" ]]; then
  echo "== Signing product archive with: $sign_installer"
  kc_args=()
  if [[ -n "$keychain" ]]; then
    kc_args=(--keychain "$keychain")
  fi
  productsign --timestamp ${kc_args[@]+"${kc_args[@]}"} --sign "$sign_installer" "$unsigned_pkg" "$final_pkg"
  pkgutil --check-signature "$final_pkg"
else
  echo "== Skipping Developer ID Installer signing (unsigned rehearsal)"
  cp "$unsigned_pkg" "$final_pkg"
fi

notary_args=()
if [[ -n "$notary_profile" ]]; then
  notary_args=(--keychain-profile "$notary_profile")
elif [[ -n "$notary_key" || -n "$notary_key_id" || -n "$notary_issuer" ]]; then
  if [[ -z "$notary_key" || -z "$notary_key_id" || -z "$notary_issuer" ]]; then
    echo "Partial --notary-* arguments: provide all of --notary-key, --notary-key-id, and --notary-issuer." >&2
    exit 1
  fi
  notary_args=(--key "$notary_key" --key-id "$notary_key_id" --issuer "$notary_issuer")
fi

if [[ ${#notary_args[@]} -gt 0 ]]; then
  echo "== Submitting to Apple Notary Service"
  notary_log="$stage/notary.log"
  xcrun notarytool submit "$final_pkg" "${notary_args[@]}" --wait 2>&1 | tee "$notary_log"
  if ! grep -Fq "status: Accepted" "$notary_log"; then
    echo "Apple notarization was not accepted. Check log above." >&2
    exit 1
  fi
  xcrun stapler staple "$final_pkg"
  xcrun stapler validate "$final_pkg"
  spctl --assess --type install --verbose=4 "$final_pkg"
fi

echo "== Verifying installer structure, resources, and choices"
xar_list="$(xar -tf "$final_pkg")"
grep -Fq "logo.png" <<< "$xar_list"
grep -Fq "logo-dark.png" <<< "$xar_list"
installer -showChoicesXML -pkg "$final_pkg" -target / > "$out_dir/Split-Mix-${version}-macOS-choices.plist"
python3 - "$out_dir/Split-Mix-${version}-macOS-choices.plist" <<'PY'
import plistlib, sys
with open(sys.argv[1], "rb") as f:
    choices = plistlib.load(f)
by_id = {}
def walk(items):
    for item in items:
        if isinstance(item, dict):
            cid = item.get("choiceIdentifier")
            if cid:
                by_id[cid] = item
            walk(item.get("childItems") or [])
walk(choices)
for cid in ("vst3", "au", "clap", "standalone", "support"):
    c = by_id.get(cid)
    if not c:
        sys.exit(f"Missing installer choice: {cid}")
    if not c.get("choiceIsVisible") or not c.get("choiceIsSelected"):
        sys.exit(f"Choice {cid} not visible/selected: {c}")
    if cid != "support" and not c.get("choiceIsEnabled"):
        sys.exit(f"Choice {cid} is not enabled: {c}")
    if cid == "support" and c.get("choiceIsEnabled"):
        sys.exit(f"Choice support should be required (disabled toggle): {c}")
PY
: > "$out_dir/Split-Mix-${version}-macOS-payload.txt"
for comp_pkg in "$stage/components/"*.pkg; do
  echo "=== $(basename "$comp_pkg") ===" >> "$out_dir/Split-Mix-${version}-macOS-payload.txt"
  pkgutil --payload-files "$comp_pkg" >> "$out_dir/Split-Mix-${version}-macOS-payload.txt"
done

for expected in "Split Mix.vst3" "Split Mix.component" "Split Mix.clap" "Split Mix.app" "splitmix-ctl" "Uninstall Split Mix.command"; do
  grep -Fq "$expected" "$out_dir/Split-Mix-${version}-macOS-payload.txt" || {
    echo "Missing expected payload entry: $expected" >&2
    exit 1
  }
done

echo "Built macOS installer: $final_pkg"
