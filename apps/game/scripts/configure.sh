#!/usr/bin/env bash
# Configures the dev engine build in .output/build: how bun dev, bun run build and agents configure it.
# (A release configures with scripts/release/configure.sh instead.)
#   apps/game/scripts/configure.sh [cmake args...]
# Ninja when it's installed (a build with nothing to do takes a tenth of a second, make's most of one), ccache
# and mold when they are (CMakeLists.txt finds them), precompiled headers on, no link-time optimisation. A
# folder made by another generator is made again for this one: CMake can't switch one in place. CEF, downloaded
# into it, is kept.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
build="$root/.output/build"
mkdir -p "$root/.output"

generator="Unix Makefiles"
command -v ninja >/dev/null && generator="Ninja"

configure() {
	if [[ -f "$build/CMakeCache.txt" ]] && ! grep -qx "CMAKE_GENERATOR:INTERNAL=$generator" "$build/CMakeCache.txt"; then
		echo "configure: $build was made for $(sed -n 's/^CMAKE_GENERATOR:INTERNAL=//p' "$build/CMakeCache.txt"); making it again for $generator"
		local kept="$root/.output/build-deps.$$"
		[[ -d "$build/_deps" ]] && mv "$build/_deps" "$kept"
		rm -rf "$build"
		mkdir -p "$build"
		[[ -d "$kept" ]] && mv "$kept" "$build/_deps"
	fi
	cmake -S "$root/apps/game" -B "$build" -G "$generator" \
		-DRUN_IN_PLACE=TRUE -DENABLE_LTO=FALSE -DPRECOMPILE_HEADERS=ON "$@"
}

# Builds in this tree take turns on one lock (scripts/build.sh): a folder made again under a running build
# would corrupt it.
export -f configure
export root build generator
exec flock "$root/.output/build.lock" bash -c 'configure "$@"' configure "$@"
