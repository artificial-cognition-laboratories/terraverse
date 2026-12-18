#!/usr/bin/env bash
# TypeScript mods, headless (sprint 119): `terra prepare` on apps/game/tests/checks/mods/fixture,
# then the engine runs it with its sidecar. The fixture's mods load in order (one
# importing the other), declare blocks, run timers in game time, throw from a handler,
# take a command typed from the console (a Lua probe), and crash the sidecar once; each
# is checked in the server's log. The game's own mods (registry/mods) are prepared and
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

world="$work/save/worlds/main"
mkdir -p "$world"
printf 'gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n' > "$world/world.mt"
printf 'mg_name = singlenode\n[end_of_params]\n' > "$world/map_meta.txt"
port=$((31200 + RANDOM % 500))
# no settings but the world's: a check can't depend on the minetest.conf of whoever runs it
timeout -s INT 10 "$root/.output/bin/terraverse" --server --config /dev/null --world "$world" --probe mods \
	--server-folder "$work" --port "$port" > "$work/log.txt" 2>&1 || true

failed=0
expect() {
	if grep -qE -- "$2" "$work/log.txt"; then
		echo "  ok    $1"
	else
		echo "  FAIL  $1"
		failed=1
	fi
}
expect "mods load in dependency order, sharing exports (hello's code reading hello's settings)"  "\[@check/greeter\] CHECK greeter loaded: Hello, check\."
expect "blocks and items are registered"                 "mods: 2 blocks and 1 items from"
expect "a mod reads the server's settings and its defaults" "\[@check/hello\] CHECK settings @check/hello Hello loud=true"
expect "each mod's mod is its own, wherever it's called from" "\[@check/greeter\] CHECK greeter is @check/greeter"
expect "timers run in game time"                         "CHECK after 1\.[0-9] ticks=2 players=0"
expect "a throwing handler is reported, with its source" "\[@check/hello\] Error: CHECK a handler that throws"
expect "the trace names the mod's own file"              "hello/server/main\.ts:[0-9]+"
expect "awaits resume in later windows"                  "CHECK waited"
expect "a dead sidecar is noticed"                       "the sidecar stopped: it exited with status 3"
expect "and restarted, with the same content"            "mods: restarted"
# hello's load-time timer fires again in the restarted sidecar, a second after its first window
if [ "$(grep -cE "CHECK after [0-9.]+ ticks=2" "$work/log.txt")" -eq 2 ]; then echo "  ok    load-time timers count from the restart"; else echo "  FAIL  load-time timers count from the restart"; failed=1; fi
expect "it carries on after"                             "CHECK alive after restart"
expect "a command typed reaches its mod, its args parsed" "\[@check/hello\] CHECK command from console: 42 words after it"
expect "a command typed wrong is answered with its usage"  "\[@check/hello\] n is a whole number, not x\. Usage: /check <n> <text>"
expect "commands answer after a restart"                  "\[@check/hello\] CHECK command from console: 2 again"
expect "a skip moves game time on, and settles"            "\[@check/hello\] CHECK skipped 36[0-9][0-9]"
expect "a store keeps what's written across a restart"  "\[@check/hello\] CHECK loads 2"
if [ "$(grep -cE "CHECK ping 7" "$work/log.txt")" -eq 1 ]; then echo "  ok    a schedule is kept across a restart, and comes due once"; else echo "  FAIL  a schedule is kept across a restart, and comes due once"; failed=1; fi
expect "a paused game steps a tick at a time"              "\[@check/hello\] CHECK stepped a little"
expect "a world's land is loaded, filled, read, found and replaced"  "\[@check/hello\] CHECK blocks world bricks=31 lamp=hello:lamp left=31 big=AREA_TOO_LARGE"
expect "a block is heated and read, a substance found, a missing sound and substance refused" "\[@check/hello\] CHECK matter hot=true water=H₂O sound=ASSET_MISSING unknown=SUBSTANCE_UNKNOWN weather=null"
expect "an area is copied as data and pasted elsewhere, block for block" "\[@check/hello\] CHECK copy palette=2 bricks=120 lamp=hello:lamp"
expect "a prompt is made and removed, and one saying nothing refused" "\[@check/hello\] CHECK prompt made, removed; empty=ARGUMENT_INVALID"
expect "a body is spawned, bred within range, found, sent, hurt to death and heard" "\[@check/hello\] CHECK bodies found=true kept=true died=1 alive=false"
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
