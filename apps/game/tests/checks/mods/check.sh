#!/usr/bin/env bash
# TypeScript mods, headless (sprint 119): `terra prepare` on apps/game/tests/checks/mods/fixture,
# then the engine runs it with its sidecar. The fixture's mods load in order (one
# importing the other), declare blocks, run timers in game time, throw from a handler,
# take commands typed at the console, and crash the sidecar once (tests/game/mods.cpp);
# then a player's verbs, on a headless body joined to a running server. The game's own mods (registry/mods) are prepared and
# type-checked too.
# Runs terra's unit tests and builds it (apps/cli); needs .output/bin/terraverse.
set -euo pipefail

root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

(cd "$root/apps/cli" && bun run gen:check && bun test 2>&1 | tail -1 && bun run build > /dev/null)

cp -r "$root/apps/game/tests/checks/mods/fixture/." "$work/"
"$root/.output/bin/terra" prepare "$work"

# the fixture compiles against the types prepare wrote: the declarations match what runs
tsc="$root/apps/cli/node_modules/.bin/tsc"
for frame in tsconfig.json mods/hello/tsconfig.json mods/hello/server/tsconfig.json mods/greeter/tsconfig.json mods/greeter/server/tsconfig.json; do
	"$tsc" -p "$work/$frame"
done

# the game's own mods (registry/mods, run by apps/game/server) compile against theirs too
"$root/.output/bin/terra" prepare "$root/apps/game/server" > /dev/null
"$tsc" -p "$root/apps/game/server/tsconfig.json"
for mod in "$root"/registry/mods/*/mod.config.ts; do
	dir="$(dirname "$mod")"
	"$root/.output/bin/terra" prepare "$dir" > /dev/null
	"$tsc" -p "$dir/tsconfig.json"
	[[ ! -f "$dir/server/tsconfig.json" ]] || "$tsc" -p "$dir/server/tsconfig.json"
done

# the fixture in a real server (tests/game/mods.cpp, skipped unless asked: it needs this preparing)
failed=0
TERRA_MODS_FIXTURE="$work" timeout 120 "$root/.output/bin/terraverse" --config /dev/null --run-game-tests \
	--test-case='mods*' --no-skip > "$work/log.txt" 2>&1 || { tail -40 "$work/log.txt"; echo "  FAIL  the fixture in a server (tests/game/mods.cpp)"; failed=1; }
expect() {
	if grep -qE -- "$2" "$work/log.txt"; then
		echo "  ok    $1"
	else
		echo "  FAIL  $1"
		failed=1
	fi
}
world="$work/save/worlds/main"
# A player (sprint 186): a headless body joined by the run's secret; the fixture tries each player verb on
# it as it joins, and the body presses F at the prompt made round its head.
export TERRA_LOCAL_SECRET="$(head -c 24 /dev/urandom | od -An -tx1 | tr -d " \n")"
rm -rf "$world" && mkdir -p "$world"
printf 'gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\ncreative_mode = false\nenable_damage = true\n' > "$world/world.mt"
printf 'mg_name = singlenode\n[end_of_params]\n' > "$world/map_meta.txt"
port=$((31800 + RANDOM % 500))
timeout -s INT 30 "$root/.output/bin/terraverse" --server --config /dev/null --world "$world" \
	--server-folder "$work" --port "$port" > "$work/players.txt" 2>&1 &
server=$!
mkfifo "$work/link"; exec 3<>"$work/link"
until grep -q "listening on" "$work/players.txt" 2>/dev/null; do sleep 0.5; kill -0 "$server" 2>/dev/null || break; done
"$root/.output/bin/terraverse" --body --address 127.0.0.1 --port "$port" --name body <&3 > "$work/body.txt" 2>&1 &
body=$!
for _ in $(seq 1 60); do grep -q "CHECK prompt ready" "$work/players.txt" && break; sleep 0.5; done
echo '{"t":"cmd","ch":"/hands","seq":1,"v":[0,0,1]}' >&3
sleep 2
echo '{"t":"leave"}' >&3
kill -INT "$server" 2>/dev/null || true
wait "$server" 2>/dev/null || true
kill "$body" 2>/dev/null || true
cat "$work/players.txt" >> "$work/log.txt"
expect "a player is given, has taken and holds what they carry"  "\[@check/hello\] CHECK player items over=0 taken=1 count=2 held=greeter:token"
expect "a player's HUD piece and toast are shown"                "\[@check/hello\] CHECK player hud shown"
expect "a player is hurt, and it's heard"                         "\[@check/hello\] CHECK player hp ([0-9]+)-3=[0-9]+ heard=hurt 3"
expect "a player hurt past their health dies, is heard and revived" "\[@check/hello\] CHECK player died hp=[0-9]+ heard=hurt 3,hurt [0-9]+,died revived=true"
expect "a creature sent after a player strikes them, and it's heard" "\\[@check/hello\\] CHECK player struck by a creature=true"
expect "a player pressing F at a prompt uses it"                 "\[@check/hello\] CHECK prompt used by body"

if grep -qE "ART_NOT_BAKED|art isn't baked|baked it once" "$work/log.txt"; then echo "  FAIL  a boot found art not baked"; failed=1; fi
if grep -q "their content changed" "$work/log.txt"; then echo "  FAIL  a restart declared different content"; failed=1; fi
if pgrep -f "terra runtime $work" > /dev/null; then echo "  FAIL  the sidecar outlived the server"; failed=1; fi

if [ "$failed" -ne 0 ]; then
	echo "mods check failed. The log:"
	grep -E "mods|ERROR" "$work/log.txt" | sed 's/^/    /' | head -40
	exit 1
fi
echo "mods check: ok"
