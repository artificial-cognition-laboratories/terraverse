#!/usr/bin/env bash
# The engine's unit tests, every module in its own process, side by side:
# the same tests as `terraverse --run-unittests`, in a fraction of the time.
#   bun run test [Module...]   build once, run the named modules (default all)
# Prints each module's time, slowest first, and for each failure its log and
# the command that reproduces it. Modules in apps/game/tests/run/serial.txt time
# themselves against the wall clock, so they run alone, after the rest. Tests in apps/game/tests/run/skip.txt are skipped
# by name and listed, each citing the job that tracks it.
set -euo pipefail
# Portable to macOS: no nproc or date +%N there, and its bash 3.2 has no EPOCHREALTIME (perl does).
cpus="$(getconf _NPROCESSORS_ONLN)"
usecs() {
	if [[ -n "${EPOCHREALTIME:-}" ]]; then echo "${EPOCHREALTIME/[.,]/}"
	else perl -MTime::HiRes=time -e 'printf "%d\n", time * 1e6'; fi
}
export -f usecs
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
bin="$root/.output/bin/terraverse"
[[ -n "${BUILT:-}" ]] || bash "$root/apps/game/scripts/build.sh" -j"$cpus" > /dev/null

skips="$(bash "$root/apps/game/tests/run/skips.sh")"
export TF_TEST_SKIP="$skips"

# The unit files moved to doctest (unit.<stem>) run through unit.sh, after the TestBase modules (sprint E: this
# script goes with the last module).
units=() named=()
for a in "$@"; do if [[ "$a" == unit.* ]]; then units+=("$a"); else named+=("$a"); fi; done
unit=0
run_units() { BUILT=1 bash "$root/apps/game/tests/run/unit.sh" ${units[@]+"${units[@]}"} || unit=$?; }
if [[ $# -gt 0 && ${#named[@]} -eq 0 ]]; then run_units; exit $unit; fi
# (no mapfile: macOS's bash 3.2 lacks it)
if [[ ${#named[@]} -gt 0 ]]; then modules=("${named[@]}")
else
	modules=()
	while IFS= read -r m; do modules+=("$m"); done < <("$bin" --list-test-modules 2>&1 | grep -E '^Test')
fi
[[ ${#modules[@]} -gt 0 ]] || { echo "test: no modules listed" >&2; exit 1; }

logs="$(mktemp -d)"
trap 'rm -rf "$logs"' EXIT
start=$(usecs)
# Each process writes its log, its status and its milliseconds. (doctest's are terraverse-world's and the game's:
# bun run test:game.)
# The module comes as the last argument ($2), not through -I{}: BSD xargs (macOS) caps
# what -I substitutes at 255 bytes, and this script is longer.
run() { # <jobs>, module names on stdin
	xargs -r -n 1 -P "$1" bash -c '
		s=$(usecs)
		if "$0" --test-module "$2" > "$1/$2.log" 2>&1; then r=0; else r=$?; fi
		echo "$r $(( ($(usecs) - s) / 1000 ))" > "$1/$2.status"
	' "$bin" "$logs"
}
serial="$(sed 's/#.*//' "$root/apps/game/tests/run/serial.txt" | awk 'NF {print $1}')"
printf '%s\n' "${modules[@]}" | grep -vxF -f <(echo "$serial" | grep .) | run "$cpus" || true
printf '%s\n' "${modules[@]}" | grep -xF -f <(echo "$serial" | grep .) | run 1 || true
wall=$(( ($(usecs) - start) / 1000000 ))

for m in "${modules[@]}"; do
	read -r r t < "$logs/$m.status"
	printf '%8.1fs  %s%s\n' "$(( t / 1000 )).$(( t % 1000 / 100 ))" "$m" "$([[ $r == 0 ]] || echo '  FAILED')"
done | sort -rn
failed=()
for m in "${modules[@]}"; do
	read -r r _ < "$logs/$m.status"
	[[ $r == 0 ]] && continue
	failed+=("$m")
	echo "== $m failed (exit $r): reproduce with"
	echo "   TF_TEST_SKIP='$skips' $bin --test-module $m"
	grep -E -B3 '\[FAIL\]|Caught|Segmentation|Aborted|terminate' "$logs/$m.log" | tail -40 || tail -20 "$logs/$m.log"
done
skipped=$(cat "$logs"/*.log | grep -c '^\[SKIP\]' || true)
grep -h '^\[SKIP\]' "$logs"/*.log > /dev/null 2>&1 && grep -vE '^\s*(#|$)' "$root/apps/game/tests/run/skip.txt" | sed 's/^/   skipped: /'
printf 'test: %d modules, %d failed, %d tests skipped, %ds wall\n' "${#modules[@]}" "${#failed[@]}" "$skipped" "$wall"
[[ $# -gt 0 && ${#units[@]} -eq 0 ]] || run_units
[[ ${#failed[@]} -eq 0 && $unit -eq 0 ]]
