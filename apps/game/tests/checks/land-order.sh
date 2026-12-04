#!/usr/bin/env bash
# Land made in any order is the same land (sprint 145, phase 3): the land-order probe makes the same
# square of blocks in two fresh worlds, in two orders, and every inner block must hash the same as
# it's made (before the world's matter and the server's after-steps change it).
# The first run also makes every block again with a client's land maker (generate/maker), and each
# must come out byte for byte the server's: what a client making the land itself relies on.
# ORDERS="forward reverse" by default (a number is a shuffle by that seed).
set -euo pipefail
source "$(dirname "$0")/lib/probe.sh"
probe_build
read -r -a orders <<< "${ORDERS:-forward reverse}"
results=()
maker=1
for o in "${orders[@]}"; do
	probe_world terra "$probe_atlas_default"
	LAND_ORDER="$o" LAND_MAKER="${maker:+1}" probe_run land-order 900 '(ORDER (done|made|maker unlike)|ERROR).*' > /dev/null
	grep -q '^ORDER done' "$work/log.txt" || probe_said "land-order"
	if [ -n "$maker" ]; then
		grep -m1 '^ORDER maker unlike' "$work/log.txt"
		grep -q '^ORDER maker unlike 0 ' "$work/log.txt" || { echo "land-order: a client's maker made land unlike the server's"; exit 1; }
		maker=
	fi
	keep="$(mktemp)"; grep '^ORDER made' "$work/log.txt" | sort -u > "$keep"; results+=("$keep")
	rm -rf "$work"; trap - EXIT
done
differ="$(diff "${results[0]}" "${results[1]}" | grep -c '^<' || true)"
echo "land-order: $(wc -l < "${results[0]}") blocks, $differ differ (${orders[0]} against ${orders[1]})"
rm -f "${results[@]}"
[ "$differ" = 0 ]
