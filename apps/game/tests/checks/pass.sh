#!/usr/bin/env bash
# A pass near the ground (sprint 145, phase 0): a headless server running the pass probe, and a
# body (`--body --pace`) joined to it by a run secret, carried east at each speed (PASS_SPEEDS,
# m/s) for PASS_SECONDS. The server's PASS lines and the body's PACE lines, to
# .output/perf/pass.txt. LOW=1 pins both to 2 cores, standing in for the low end; PASS_WRAP runs the server under a
# command (as "perf record -g -o <file>").
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

probe_build
probe_world terra "$probe_atlas_default"
# (the body joins from this machine, where the server would send every block whole)
echo "tf_client_generate = ${PASS_CLIENT_GENERATE:-always}" >> "$world/world.mt"
export TERRA_LOCAL_SECRET="$(head -c 24 /dev/urandom | od -An -tx1 | tr -d " \n")" PASS_SPEEDS="${PASS_SPEEDS:-15 30 60 90}" PASS_SECONDS="${PASS_SECONDS:-20}"
port="$((30700 + RANDOM % 500))"
pin=(); [ -n "${LOW:-}" ] && pin=(taskset -c 0,1)
# (its stdin held open by a fifo this script keeps: a body leaves when its link closes)
mkfifo "$work/link"; exec 3<>"$work/link"
until grep -q "listening on" "$work/server.txt" 2>/dev/null; do sleep 1; done && exec "${pin[@]}" "$root/.output/bin/terraverse" --body --pace ${PASS_VISION:+--vision "$PASS_VISION"} --address 127.0.0.1 --port "$port" --name passer \
	<&3 > "$work/body.txt" 2>&1 &
body=$!
PROBE_PORT=$port PROBE_WRAP="${PASS_WRAP:-${pin[*]}}" probe_run pass 900 '(PASS|ERROR).*'
kill "$body" 2>/dev/null || true
timeout 10 tail --pid="$body" -f /dev/null || kill -9 "$body" 2>/dev/null || true
grep -oE 'PACE.*' "$work/body.txt" > "$work/pace.txt" || true
mkdir -p "$root/.output/perf"
{ echo "== $(date -Iseconds) ${LOW:+low }speeds $PASS_SPEEDS"; cat "$work/log.txt" "$work/pace.txt"; } >> "$root/.output/perf/pass.txt"
cp "$work/body.txt" "$root/.output/perf/pass-body.txt"
cat "$work/pace.txt"
echo "PASS natural blocks the body made unlike the server's: $(grep -c 'unlike the server' "$work/server.txt" || true)"
grep -q "^PASS done" "$work/log.txt" || {  tail -20 "$work/body.txt"; probe_said "pass"; }
