#!/usr/bin/env bash
# Runs a workflow step's command, and when it fails says so on the run's own page: which command, how to run
# it here, the lines that name what broke, and the end of what it said. Nobody should have to open the log.
#   scripts/ci/step.sh <command> [args...]
# It exits as the command did. By hand it's the command, with the same report after a failure.
set -uo pipefail
[[ $# -gt 0 ]] || { echo "usage: scripts/ci/step.sh <command> [args...]" >&2; exit 2; }
root="$(git rev-parse --show-toplevel)" || exit 2
log="$(mktemp)" || exit 2
trap 'rm -f "$log"' EXIT

"$@" 2>&1 | tee "$log"
status="${PIPESTATUS[0]}"
[[ "$status" == 0 ]] && exit 0

# What names a failure: gcc and clang, the linkers, TypeScript, CMake, a doctest check, ctest's list of the failed,
# bun test, cargo, apt, the smoke tests, the game's own error log, and publish-mods.
names='(: (fatal )?error:|undefined reference to|error TS[0-9]+:|^CMake Error|: ERROR: |^[[:space:]]+[0-9]+ - .*\((Failed|Timeout|Not Run|SEGFAULT|Subprocess aborted|ILLEGAL|Child aborted)|^\(fail\)|^error(\[E[0-9]+\])?: |^test .* \.\.\. FAILED$|^Undefined symbols|^E: |^smoke(-linux)?: |ERROR\[|^[[:space:]]+FAIL )'
said="$(LC_ALL=C sed -E $'s/\x1b\\[[0-9;]*[A-Za-z]//g; s/\r$//' "$log" | LC_ALL=C sed "s#$root/##g")"
broke="$(grep -E "$names" <<<"$said" | awk '!seen[$0]++' | head -40)"
here="$(git rev-parse --show-prefix)"
again="${here:+cd ${here%/} && }$(printf '%q ' "$@")"

report="### Failed (exit $status): \`${again% }\`"$'\n\n'"To see it on your machine, run that from the repo's root."$'\n'
[[ -n "$broke" ]] && report+=$'\nWhat broke:\n````\n'"$broke"$'\n````\n'
report+=$'\n<details><summary>The last 60 lines</summary>\n\n````\n'"$(tail -60 <<<"$said" | cut -c1-500)"$'\n````\n</details>\n'

if [[ -n "${GITHUB_STEP_SUMMARY:-}" ]]; then
	printf '%s\n' "$report" >>"$GITHUB_STEP_SUMMARY"
	first="$(head -1 <<<"$broke" | cut -c1-300)"
	first="${again% }: ${first:-exit $status, see the job summary}"
	echo "::error title=Failed::${first//%/%25}"
else
	printf '\n%s\n' "$report" >&2
fi
exit "$status"
