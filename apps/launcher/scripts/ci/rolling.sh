#!/usr/bin/env bash
# The rolling release `launcher`, written into <dir>/rolling/ from every platform's gathered build
# in <dir> (gather.sh's files, merged):
#   - the builds under names that never change, for the download page (apps/site/app/config/downloads.ts)
#   - latest.json, which installed launchers read to update themselves (tauri.conf.json: plugins.updater)
#   - launcher.json, which install.sh reads: this version's AppImage and the icon, by hash. The AppImage
#     is named by version, so what's signed (sign-manifest.sh) can't change under it.
#   apps/launcher/scripts/ci/rolling.sh <dir> <owner/repo>
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
dir="$1"
repo="$2"
version="$("$here/version.sh")"
base="https://github.com/$repo/releases/download"
linux="terraverse-launcher-$version-x86_64.AppImage"
windows="terraverse-launcher-$version-x64-setup.exe"
out="$dir/rolling"
mkdir -p "$out"

cp "$dir/$linux" "$out/terraverse-launcher-x86_64.AppImage"
cp "$dir/terraverse-launcher_${version}_amd64.deb" "$out/terraverse-launcher_amd64.deb"
cp "$dir/$windows" "$out/terraverse-launcher-setup.exe"
cp "$root/apps/launcher/src-tauri/icons/128x128.png" "$out/terraverse.png"

jq -n --arg v "$version" --arg date "$(date -u +%Y-%m-%dT%H:%M:%SZ)" \
	--arg lsig "$(cat "$dir/$linux.sig")" --arg lurl "$base/launcher-v$version/$linux" \
	--arg wsig "$(cat "$dir/$windows.sig")" --arg wurl "$base/launcher-v$version/$windows" \
	'{version: $v, notes: "", pub_date: $date, platforms: {
		"linux-x86_64": {signature: $lsig, url: $lurl},
		"windows-x86_64": {signature: $wsig, url: $wurl}}}' \
	> "$out/latest.json"

sha() { sha256sum "$1" | cut -d' ' -f1; }
jq -n --arg v "$version" \
	--arg url "$base/launcher-v$version/$linux" --arg sum "$(sha "$dir/$linux")" \
	--arg icon "$base/launcher/terraverse.png" --arg iconsum "$(sha "$out/terraverse.png")" \
	'{version: $v, appimage: {url: $url, sha256: $sum}, icon: {url: $icon, sha256: $iconsum}}' \
	> "$out/launcher.json"

cat "$out/latest.json" "$out/launcher.json"
