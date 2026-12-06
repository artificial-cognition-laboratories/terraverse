#!/usr/bin/env bash
# The unit tests a release runs, on the engine already built: the named engine modules (every
# one when none are named), then terragen's and the hot libraries' own tests. terragen's are
# fixed point, so every platform must pass them alike. Tests in apps/game/tests/run/skip.txt are
# skipped by name, as `bun run test` does.
#   apps/game/scripts/release/unit-tests.sh [Module...]
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
cd "$root"

case "$(uname -s)" in
MINGW* | MSYS*)
	# Through cmd, one module at a time: Git Bash refused to run terraverse.exe directly,
	# so engine.sh's parallel runner can't either.
	[[ $# -gt 0 ]] || { echo "unit-tests: name the modules on Windows" >&2; exit 1; }
	TF_TEST_SKIP="$(bash apps/game/tests/run/skips.sh)"
	export TF_TEST_SKIP
	for module in "$@"; do
		(cd .output/bin && cmd.exe //C "terraverse.exe --test-module $module")
	done
	;;
*)
	BUILT=1 bash apps/game/tests/run/engine.sh "$@"
	;;
esac

ctest --test-dir .output/build -L '^terragen$' -L '^hot$' --output-on-failure
