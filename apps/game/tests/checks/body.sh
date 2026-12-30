#!/usr/bin/env bash
# A mind's body, headless (sprint 209): tests/game/ways.cpp, a TestGame with a body (`--body`) joined to it by a run
# secret, asked its skills over its pipe. Needs a staged runtime (bun run stage). What the body said and its log are left
# in .output/body-check.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
[[ "${BODY_BUILT:-}" ]] || bash "$root/apps/game/scripts/build.sh" -j4 > /dev/null
export WAYS_FOLDER="$root/.output/body-check"
mkdir -p "$WAYS_FOLDER"
export TERRA_LOCAL_SECRET="$(head -c 24 /dev/urandom | od -An -tx1 | tr -d " \n")" TERRAVERSE_BIN="$root/.output/bin/terraverse"
cd "$root"
timeout -s INT 900 "$root/.output/bin/terraverse" --config /dev/null --run-game-tests --test-case='body:*' --no-skip > "$WAYS_FOLDER/test.txt" 2>&1 \
	|| { grep -aE "ERROR: CHECK|FATAL|values:|logged:|: ERROR|MESSAGE|^  " "$WAYS_FOLDER/test.txt" | tail -80; echo "body check failed ($WAYS_FOLDER)"; exit 1; }
echo "body check: ok"
