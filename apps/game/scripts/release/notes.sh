#!/usr/bin/env bash
# What the launcher shows for a version, written to <out>: apps/game/scripts/release/notes/<version>.md
# when one was written, else nothing (GitHub's list of changes follows it either way).
#   apps/game/scripts/release/notes.sh <version> <out>
set -euo pipefail
notes="$(cd "$(dirname "$0")" && pwd)/notes/$1.md"
if [[ -f "$notes" ]]; then cp "$notes" "$2"; else : > "$2"; fi
