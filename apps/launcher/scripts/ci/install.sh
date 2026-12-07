#!/usr/bin/env bash
# The launcher's packages, and the game UI's: the launcher wears the game's kit, theme and fonts.
#   apps/launcher/scripts/ci/install.sh
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
(cd "$root/apps/game/src/client/app/shell/interface" && bun install --frozen-lockfile)
(cd "$root/apps/launcher" && bun install --frozen-lockfile)
