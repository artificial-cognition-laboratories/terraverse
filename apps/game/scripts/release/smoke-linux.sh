#!/usr/bin/env bash
# The Linux package on its own: every library it needs resolves from the package or the system
# (package-linux.sh bundles what a desktop may lack), then a world boots from it (smoke-server.sh).
#   apps/game/scripts/release/smoke-linux.sh <version>
# Run after package-linux.sh <version>, on a system with a desktop's libraries (CI installs them).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
version="$1"
pkg="$root/.output/releases/terraverse-$version-linux-x86_64"

missing="$(LD_LIBRARY_PATH="$pkg/lib" ldd "$pkg/bin/terraverse" | grep "not found" || true)"
if [[ -n "$missing" ]]; then
	echo "smoke-linux: libraries the package needs and doesn't find:" >&2
	echo "$missing" >&2
	exit 1
fi
"$here/smoke-server.sh" "$pkg/terraverse" "$version"
