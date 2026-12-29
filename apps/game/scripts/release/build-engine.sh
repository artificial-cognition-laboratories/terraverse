#!/usr/bin/env bash
# Builds the engine configure.sh set up in .output/build and stages its runtime, as a release
# does. It keeps going past a failed file, so one run reports every compile error, and when the
# build fails it lists them (build-errors.sh: grouped by file, and in the job summary in CI).
#   apps/game/scripts/release/build-engine.sh
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
cd "$root"
build=.output/build
log="$build/build.log"

# sccache's server up before the build asks for it (GitHub's cache is sometimes busy)
if command -v sccache >/dev/null; then bash apps/game/scripts/release/sccache-up.sh; fi

if [[ -f "$build/build.ninja" ]]; then keep=(-- -k 0) # Ninja runs as wide as the machine itself
else keep=(-j"${JOBS:-$(getconf _NPROCESSORS_ONLN)}" -- -k); fi # JOBS: fewer compilers at once
if ! cmake --build "$build" "${keep[@]}" 2>&1 | tee "$log"; then
	bash apps/game/scripts/release/build-errors.sh "$log"
	echo "build-engine: the build failed; the whole log is $log" >&2
	exit 1
fi
# said now: sccache's server stops itself after ten idle minutes, and what it counted goes with it
if command -v sccache >/dev/null; then sccache --show-stats; fi
bash apps/game/scripts/stage-runtime.sh
