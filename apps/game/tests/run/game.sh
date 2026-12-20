#!/usr/bin/env bash
# The game's tests (tests/game): doctest cases against a TestGame, each test file its own process,
# side by side through ctest. Builds the engine first unless the caller has (BUILT=1).
#   bash apps/game/tests/run/game.sh            every one
#   bash apps/game/tests/run/game.sh matter     tests/game/matter.cpp's
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
cpus="$(getconf _NPROCESSORS_ONLN)"
[[ -n "${BUILT:-}" ]] || bash "$root/apps/game/scripts/build.sh" -j"$cpus" > /dev/null
cd "$root/.output/build"
exec ctest -L '^game$' ${1:+-R "^game\.(world\.)?$1\$"} -j"$cpus" --output-on-failure --no-tests=error
