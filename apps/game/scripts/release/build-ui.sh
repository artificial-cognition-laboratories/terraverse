#!/usr/bin/env bash
# The production UI (menus, HUD, inventory, wiki), typechecked and bundled as a release carries it.
#   apps/game/scripts/release/build-ui.sh
set -euo pipefail
cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)/apps/game/src/client/app/shell/interface"
bun install --frozen-lockfile
bun run build
