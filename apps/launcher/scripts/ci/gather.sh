#!/usr/bin/env bash
# One platform's build out of Tauri's bundle folder, under the names a release carries, into
# .output/launcher-<platform>/. Run after `bunx tauri build` (appimage,deb on Linux; nsis on Windows).
#   apps/launcher/scripts/ci/gather.sh <linux|windows>
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
platform="$1"
version="$("$here/version.sh")"
bundle="$root/apps/launcher/src-tauri/target/release/bundle"
out="$root/.output/launcher-$platform"
mkdir -p "$out"

# put <name> <glob's matches>: exactly one match, copied to <name>; more means a stale build beside this one.
put() {
	local name="$1"; shift
	[[ $# -eq 1 && -f "$1" ]] || { echo "gather: for $name expected one file, found: $*" >&2; exit 1; }
	cp "$1" "$out/$name"
}

case "$platform" in
linux)
	put "terraverse-launcher-$version-x86_64.AppImage" "$bundle"/appimage/*.AppImage
	put "terraverse-launcher-$version-x86_64.AppImage.sig" "$bundle"/appimage/*.AppImage.sig
	put "terraverse-launcher_${version}_amd64.deb" "$bundle"/deb/*.deb
	;;
windows)
	put "terraverse-launcher-$version-x64-setup.exe" "$bundle"/nsis/*-setup.exe
	put "terraverse-launcher-$version-x64-setup.exe.sig" "$bundle"/nsis/*-setup.exe.sig
	;;
*) echo "gather: no platform '$platform' (linux or windows)" >&2; exit 1 ;;
esac
ls -l "$out"
