#!/usr/bin/env bash
# What a flight waits on, the server's half (sprint 141, phase 1): a headless server on a
# world (CODE, the 2 Dec crash dump's by default), the flight probe flying east at each
# speed (FLIGHT_SPEEDS, blocks/s) for FLIGHT_SECONDS, every map block timed from asked to
# made. Lines to .output/perf/flight.txt. Builds first.
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"

code="${CODE:-TF27.anJrZGJ5eDk.BAKAqoCAAWZAgICAgICAgICCVQ}"
probe_build
probe_world terra x
# as universe::make lays a world: an atlas as many blocks round as the code's world
radius="$(python3 -I -c "import math,sys; print(int(sys.argv[1]) / (2 * math.pi))" "${SIZE:-628320}")"
height="$(python3 -I -c "print(min(int(float('$radius')), 28000))")"
sed -i "s/^mgterra_code = .*/mgterra_code = $code/; s/^chunksize = .*/chunksize = 2/; s/^planet_atlas = .*/planet_atlas = atlas-v2 radius=$radius segments=24 capLatitude=85 core=$(python3 -I -c "print(float('$radius') / 4)") rounding=0.95 height=$height/" "$world/map_meta.txt"
export FLIGHT_SPEEDS="${FLIGHT_SPEEDS:-50 500 5000}" FLIGHT_SECONDS="${FLIGHT_SECONDS:-20}"
probe_run flight 600 '(FLIGHT|ERROR).*'
mkdir -p "$root/.output/perf"
grep '^FLIGHT' "$work/log.txt" | sed "s/^/$(date -Iseconds) /" >> "$root/.output/perf/flight.txt"
grep -q '^FLIGHT speed' "$work/log.txt" || probe_said "flight"
