#!/usr/bin/env bash
# The engine's unit tests moved to doctest (tests/unit, sprint E): each file a ctest (unit.<stem>), in
# terraverse-world or the game binary, side by side. Builds the engine first unless the caller has (BUILT=1).
#   bash apps/game/tests/run/unit.sh                          every one
#   bash apps/game/tests/run/unit.sh unit.test_far unit.test_map   those
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
cpus="$(getconf _NPROCESSORS_ONLN)"
[[ -n "${BUILT:-}" ]] || bash "$root/apps/game/scripts/build.sh" -j"$cpus" > /dev/null
cd "$root/.output/build"
pick=()
if [[ $# -gt 0 ]]; then pick=(-R "^($(IFS='|'; echo "$*" | sed 's/\./\\./g'))\$"); fi
exec ctest -L '^unit$' "${pick[@]}" -j"$cpus" --output-on-failure --no-tests=error
