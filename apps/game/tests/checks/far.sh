#!/usr/bin/env bash
# The far view against the world: what it draws (terraSurface, its trees) is what the generator made, column by
# column, on six worlds (tests/game/far.cpp, in terraverse-world). Builds the engine first unless the caller has
# (BUILT=1). FAR_FIRST=1: the default world alone.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
if [[ -z "${FAR_FIRST:-}" ]]; then
	exec bash "$root/apps/game/tests/run/game.sh" far
fi
[[ -n "${BUILT:-}" ]] || bash "$root/apps/game/scripts/build.sh" -j > /dev/null
exec "$root/.output/bin/terraverse-world" --source-file='*tests/game/far.cpp' --test-case='*the default planet'
