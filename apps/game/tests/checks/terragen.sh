#!/usr/bin/env bash
# terragen end to end: a world made by the terra generator, each column of a grid against terragen in the same
# process, and what the world model and the weather say there (tests/game/terragen.cpp, in terraverse-world); then
# terragen's own unit tests. Builds the engine first unless the caller has (BUILT=1).
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
bash "$root/apps/game/tests/run/game.sh" terragen
# (NOUNIT=1: the caller runs them, alongside)
[[ -n "${NOUNIT:-}" ]] || bash "$root/apps/game/tests/run/library.sh" hot terragen
