#!/usr/bin/env bash
# The pure libraries' tests (each library's tests/, as library/universe/worlds/gen/terra/terragen/tests): builds only their small
# binaries, never the engine, then runs them side by side through ctest.
#   bun test:hot [library]    the quick cases: the loop to keep running while you work
#   bun test:slow [library]   the slow ones (goldens, Earth-sized worlds)
#   bash apps/game/tests/run/library.sh all [library]
# The first run after a change to a world model's sources works its planets
# out again (they're kept by the sources' hash); later runs read them.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
tier="${1:?usage: test-library.sh hot|slow|all [library]}"
library="${2:-}"
cpus="$(getconf _NPROCESSORS_ONLN)"
case "$tier" in
	hot|slow) labels=(-L "^$tier\$") ;;
	all) labels=() ;;
	*) echo "test-library: no tier '$tier' (hot, slow or all)" >&2; exit 1 ;;
esac
if [[ -n "$library" ]]; then
	target="${library}_tests"
	labels+=(-L "^$library\$")
else
	target=all_library_tests
fi
# (quiet, unless it fails: then what the compiler said)
said="$(bash "$root/apps/game/scripts/build.sh" --target "$target" -j"$cpus" 2>&1)" || { echo "$said" >&2; exit 1; }
cd "$root/.output/build"
if [[ "$tier" != all || -n "$library" ]]; then
	exec ctest "${labels[@]}" -j"$cpus" --output-on-failure --no-tests=error
fi
# all: the game's tests (whole worlds, each with a time budget for a step or a frame) run on their own,
# one at a time, after the rest: side by side with every other test they're measured under a loaded
# machine, and their budgets fail on what isn't theirs (game.magic's step, game.world.atlas_window's frame)
ctest -LE '^game$' -j"$cpus" --output-on-failure --no-tests=error
exec ctest -L '^game$' -j1 --output-on-failure --no-tests=error
