#!/usr/bin/env bash
# Delve, headless (sprint 196): tests/game/delve.cpp, a TestGame on the staged game (.output/servers/poe, as the
# menu plays it) with a body (`--body`) joined to it by a run secret and driven over a JSON-line pipe. Needs a staged
# runtime (bun run stage). The server's log, to .output/delve-check.txt.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
bash "$root/apps/game/scripts/build.sh" -j4 > /dev/null
game="$root/.output/servers/poe"
[[ -f "$game/game.json" ]] || { echo "delve: not staged (bun run stage)"; exit 1; }
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
export TERRA_LOCAL_SECRET="$(head -c 24 /dev/urandom | od -An -tx1 | tr -d " \n")" DELVE_FOLDER="$game" \
	DELVE_CODE="$(bun -e "console.log((await Bun.file('$game/game.json').json()).system)")" \
	DELVE_BODY_LOG="$work/body.txt" TERRAVERSE_BIN="$root/.output/bin/terraverse"
status=0
(cd "$root" && timeout -s INT 400 "$root/.output/bin/terraverse" --config /dev/null --run-game-tests --test-case='delve:*' --no-skip) \
	> "$work/server.txt" 2>&1 || status=$?
cp "$work/server.txt" "$root/.output/delve-check.txt"; grep -v "\"t\":\"read\"" "$work/body.txt" > "$root/.output/delve-body.txt" || true
[ "$status" = 0 ] || { tail -40 "$work/server.txt"; tail -20 "$work/body.txt"; echo "delve check failed (the server's log: .output/delve-check.txt)"; exit 1; }
echo "delve check: ok"
