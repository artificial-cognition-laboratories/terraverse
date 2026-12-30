#!/usr/bin/env bash
# Builds a commit as the release's Linux job does (Ubuntu 22.04, g++-12, the release's flags), in a
# container here: what the release would refuse, found before it's started. A newer local GCC takes
# code g++-12 refuses (v0.1.28), and pushes build no engine.
#   bun ci:linux                      the last commit
#   bun ci:linux <ref>                any commit; "$(git stash create)" is the tracked files as they are now
#   bun ci:linux [ref] --tests        then the release's unit tests (every engine module, terragen, hot)
#   JOBS=6 bun ci:linux               compilers at once (default 3, which leaves the desktop usable)
# Needs docker. It builds its own clone, .output/ci-linux/tree, kept so the next run compiles only what
# changed; your checkout and your build are never touched. Delete .output/ci-linux to start from nothing.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
ref=HEAD tests=false
for arg in "$@"; do
	case "$arg" in
	--tests) tests=true ;;
	-*) echo "ci:linux: unknown option $arg" >&2; exit 1 ;;
	*) ref="$arg" ;;
	esac
done
sha="$(git -C "$root" rev-parse --verify "$ref^{commit}")"
jobs="${JOBS:-3}"
home="$root/.output/ci-linux"
tree="$home/tree"
mkdir -p "$home/home"

# One at a time: two builds in one tree corrupt each other's objects
exec 9>"$home/lock"
flock -n 9 || { echo "ci:linux: another run is building in $tree" >&2; exit 1; }

[[ -d "$tree/.git" ]] || git clone -q --no-checkout "$root" "$tree"
git -C "$tree" fetch -q "$root" "$sha"
git -C "$tree" checkout -q --force --detach "$sha"
git -C "$tree" clean -fdq
# What terra and the servers install is only installed where there's none: kept, it's an older lockfile's
find "$tree" -path "$tree/.output" -prune -o -name node_modules -type d -prune -exec rm -rf {} +

docker build -q -t terraverse-ci-linux -f "$root/scripts/ci/linux.Dockerfile" \
	"$root/apps/game/scripts/release" >/dev/null

steps='apps/game/scripts/release/configure.sh dev >.output/configure.log 2>&1 || { tail -40 .output/configure.log; exit 1; }
apps/game/scripts/release/build-engine.sh'
if $tests; then steps+='
apps/game/scripts/release/unit-tests.sh'; fi

# A network with IPv6, as the runner has: on docker's default one localhost resolves only to 127.0.0.1
# (twice), and TestAddress.testResolve fails where the release passes
docker network inspect terraverse-ci >/dev/null 2>&1 || docker network create -q --ipv6 terraverse-ci >/dev/null

echo "ci:linux: $(git -C "$root" log -1 --format='%h %s' "$sha")"
mkdir -p "$tree/.output"
# The tree at its own path, so an error's path opens here; as you, so what it makes is yours.
# Low priority and a cap on memory: a build never takes the desktop down.
docker run --rm --init --network terraverse-ci --user "$(id -u):$(id -g)" --cpu-shares 128 --cpus "$jobs" --memory "$((jobs * 2))g" \
	-e HOME="$home/home" -e JOBS="$jobs" -v "$home:$home" -w "$tree" \
	terraverse-ci-linux bash -euo pipefail -c "$steps"
echo "ci:linux: builds as the release's Linux job does"
