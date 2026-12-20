#!/usr/bin/env bash
# The unit tests a release runs, on the engine already built: the named unit files' ctests (unit.test_online …; every
# one when none are named), then terragen's and the hot libraries' own tests. terragen's are fixed point, so every
# platform must pass them alike. Through ctest everywhere: it starts each binary itself (Git Bash refused to run
# terraverse.exe directly). A test red because the code is wrong is a doctest skip citing its job.
#   apps/game/scripts/release/unit-tests.sh [unit.test_<name>...]
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
cd "$root"
pick=()
if [[ $# -gt 0 ]]; then pick=(-R "^($(IFS='|'; echo "$*" | sed 's/\./\\./g'))\$"); fi
ctest --test-dir .output/build -L '^unit$' "${pick[@]}" -j"$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)" --output-on-failure --no-tests=error
ctest --test-dir .output/build -L '^terragen$' -L '^hot$' --output-on-failure
