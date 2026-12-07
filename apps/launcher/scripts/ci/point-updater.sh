#!/usr/bin/env bash
# Uploads <dir>/rolling/ (rolling.sh's files, launcher.json signed) to the rolling release
# `launcher`, which installed launchers poll; made on first use. Files are replaced, never
# accumulated. Needs GH_TOKEN.
#   apps/launcher/scripts/ci/point-updater.sh <dir>
set -euo pipefail
dir="$1"
gh release view launcher >/dev/null 2>&1 || gh release create launcher --title "Launcher updates" \
	--notes "What installed launchers read to update themselves. Not a game version." --latest=false --prerelease
gh release upload launcher "$dir"/rolling/* --clobber
