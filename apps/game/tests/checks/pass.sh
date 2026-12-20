#!/usr/bin/env bash
# A pass near the ground (sprint 145, phase 0): tests/game/pass.cpp, a TestGame served in real time and a body
# (`--body --pace`) joined to it by a run secret, carried east at each speed (PASS_SPEEDS, m/s) for PASS_SECONDS.
# The server's PASS lines and the body's PACE lines, to .output/perf/pass.txt. LOW=1 pins both to 2 cores, standing
# in for the low end; PASS_WRAP runs the server under a command (as "perf record -g -o <file>").
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
bash "$root/apps/game/scripts/build.sh" -j > /dev/null
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
pin=""; [ -n "${LOW:-}" ] && pin="taskset -c 0,1"
export TERRA_LOCAL_SECRET="$(head -c 24 /dev/urandom | od -An -tx1 | tr -d " \n")" PASS_SPEEDS="${PASS_SPEEDS:-15 30 60 90}" \
	PASS_SECONDS="${PASS_SECONDS:-20}" PASS_PIN="$pin" PASS_BODY_LOG="$work/body.txt" TERRAVERSE_BIN="$root/.output/bin/terraverse"
status=0
(cd "$root" && ${PASS_WRAP:-$pin} "$root/.output/bin/terraverse" --config /dev/null --run-game-tests --test-case='pass:*' --no-skip) \
	> "$work/server.txt" 2>&1 || status=$?
grep -oE 'PASS.*' "$work/server.txt" > "$work/log.txt" || true
grep -oE 'PACE.*' "$work/body.txt" > "$work/pace.txt" || true
mkdir -p "$root/.output/perf"
{ echo "== $(date -Iseconds) ${LOW:+low }speeds $PASS_SPEEDS"; cat "$work/log.txt" "$work/pace.txt"; } >> "$root/.output/perf/pass.txt"
cp "$work/body.txt" "$root/.output/perf/pass-body.txt"
cat "$work/log.txt" "$work/pace.txt"
echo "PASS natural blocks the body made unlike the server's: $(grep -c 'unlike the server' "$work/server.txt" || true)"
[ "$status" = 0 ] || { tail -30 "$work/server.txt"; tail -20 "$work/body.txt"; exit 1; }
