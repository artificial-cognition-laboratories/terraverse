#!/usr/bin/env bash
# Puts a pinned ccache on a Linux runner's PATH. Ubuntu 22.04's own is older than the settings
# apps/game/CMakeLists.txt gives it on the command line, and refuses them.
#   scripts/ci/ccache.sh [folder]     where to put it (default /usr/local/bin)
# To bump it: the version, and the sha256 GitHub shows beside the release's musl-static .tar.gz.
set -euo pipefail
version=4.14.4
sha256=0bc8e7d2f7f23a9c31d824955d51e6b61eb4ffbe32ae2615696769d87c3a07a2
to="${1:-/usr/local/bin}"
name="ccache-$version-linux-x86_64-musl-static"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
curl -fsSL -o "$work/ccache.tar.gz" "https://github.com/ccache/ccache/releases/download/v$version/$name.tar.gz"
echo "$sha256  $work/ccache.tar.gz" | sha256sum -c --quiet -
tar -xzf "$work/ccache.tar.gz" -C "$work"
install -m 755 "$work/$name/ccache" "$to/ccache"
"$to/ccache" --version | head -1
