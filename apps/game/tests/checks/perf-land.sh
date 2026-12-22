#!/usr/bin/env bash
# What reading the land costs once a world's made, stage by stage, at the widths
# the game reads it at (terragen/tools/perf_land.cpp), as `bun perf:land`: on all
# cores (as the map generator reads) and on one (each stage's own cost, no
# contention). Each run's a line in .output/perf/land.jsonl, with the machine.
#   [CODE=TF30.Y3gyMzlqNHY] [SQUARES=8] [WIDTHS="1 8 64 512 4096"] bun perf:land
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
code="${CODE:-TF30.Y3gyMzlqNHY}"
out="$root/.output/perf"
tool="$out/perf_land"
mkdir -p "$out"
bash "$root/apps/game/library/universe/worlds/gen/terra/terragen/tools/tool.sh" "$tool" "$root/apps/game/library/universe/worlds/gen/terra/terragen/tools/perf_land.cpp" 2> >(grep -v DT_TEXTREL >&2)
# grids kept between runs (a world's made once; what's measured is reading it)
keep="$out/land-grids"
mkdir -p "$keep"
for threads in "$(nproc)" 1; do
	echo "== $threads thread(s)"
	THREADS="$threads" KEEP="$keep" JSON="$out/land.jsonl" "$tool" "$code"
done
