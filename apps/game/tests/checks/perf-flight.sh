#!/usr/bin/env bash
# What a flight waits on, the server's half (sprint 141, phase 1): tests/game/flight.cpp, on a world as the game makes
# it from CODE (the 2 Dec crash dump's by default), flying east at each speed (FLIGHT_SPEEDS, blocks/s) for
# FLIGHT_SECONDS, every map block timed from asked to made. Lines to .output/perf/flight.txt. Builds first.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
bash "$root/apps/game/scripts/build.sh" -j > /dev/null
export FLIGHT_CODE="${CODE:-}" FLIGHT_SPEEDS="${FLIGHT_SPEEDS:-50 500 5000}" FLIGHT_SECONDS="${FLIGHT_SECONDS:-20}"
out="$(mktemp)"; trap 'rm -f "$out"' EXIT
status=0
"$root/.output/bin/terraverse-world" --test-case='flight:*' --no-skip > "$out" 2>&1 || status=$?
mkdir -p "$root/.output/perf"
grep -oE 'FLIGHT.*' "$out" | sed "s/^/$(date -Iseconds) /" | tee -a "$root/.output/perf/flight.txt"
[ "$status" = 0 ] || { tail -30 "$out"; exit 1; }
