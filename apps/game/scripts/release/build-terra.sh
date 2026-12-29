#!/usr/bin/env bash
# terra: the CLI, and the sidecar that runs TypeScript mods beside the engine. Checked, then compiled.
#   apps/game/scripts/release/build-terra.sh
set -euo pipefail
cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)/apps/cli"
bun install --frozen-lockfile
bun run check
bun run build
