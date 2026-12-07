#!/usr/bin/env bash
# The launcher's version, as tauri.conf.json declares it (Cargo.toml agrees: release.ts gate).
#   apps/launcher/scripts/ci/version.sh            prints it
#   apps/launcher/scripts/ci/version.sh <tag>      fails unless the tag (launcher-v<version>) names it
set -euo pipefail
conf="$(cd "$(dirname "$0")/../.." && pwd)/src-tauri/tauri.conf.json"
declared="$(jq -r .version "$conf")"
if [[ $# -eq 0 ]]; then echo "$declared"; exit 0; fi
tagged="${1#launcher-v}"
[[ "$tagged" == "$declared" ]] || { echo "version: tag says $tagged, tauri.conf.json says $declared" >&2; exit 1; }
