#!/usr/bin/env bash
# Holdout, headless (sprint 186): the staged game (.output/servers/holdout, as the menu plays it) on its own
# world, made from its code as the menu makes it (a disc since sprint 188), and a body joined to it as an admin. The yard is built and the body put in it, round 1's zombies come,
# /horde cull kills them and pays, round 2 comes after the breather, and /horde end ends the match and builds
# the yard again for the next. Needs .output/bin/terraverse and a staged runtime (bun run stage).
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"

game="$root/.output/servers/holdout"
[[ -f "$game/game.json" ]] || { echo "holdout: not staged (bun run stage)"; exit 1; }
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
world="$work/world"; mkdir -p "$world" # (its map_meta made from the code below, by the engine, as the menu's Play makes it)
code="$(bun -e "console.log((await Bun.file('$game/game.json').json()).system)")"
printf 'gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\ncreative_mode = false\nenable_damage = true\n' > "$world/world.mt"
printf '{ "roles": { "body": ["admin"] } }\n' > "$world/access.json"

export TERRA_LOCAL_SECRET="$(head -c 24 /dev/urandom | od -An -tx1 | tr -d " \n")"
port=$((32800 + RANDOM % 400))
log="$work/server.txt"
timeout -s INT 150 "$root/.output/bin/terraverse" --server --config /dev/null --gameid terraverse --world "$world" --world-code "$code" --server-folder "$game" --port "$port" > "$log" 2>&1 &
server=$!
mkfifo "$work/link"; exec 3<>"$work/link"
until grep -q "listening on" "$log" 2>/dev/null; do sleep 0.5; kill -0 "$server" 2>/dev/null || break; done
"$root/.output/bin/terraverse" --body --address 127.0.0.1 --port "$port" --name body <&3 > "$work/body.txt" 2>&1 &
body=$!
say() { printf '{"t":"say","text":"%s"}\n' "$1" >&3; }
waitfor() { for _ in $(seq 1 "$2"); do grep -qE -- "$1" "$log" && return 0; sleep 1; done; return 1; }

failed=0
check() { if waitfor "$2" "$3"; then echo "  ok    $1"; else echo "  FAIL  $1"; failed=1; fi; }
check "the game's mods load, with nothing wild"          "mods: [0-9]+ blocks and [0-9]+ items from .*servers/holdout" 30
check "a match begins: the yard built"                   "\[@terraverse/horde\] a match begins" 60
if grep -q "views: horde--view.js kept for the page" "$work/body.txt"; then echo "  ok    the body was sent horde's view, as media"; else echo "  FAIL  the body was sent horde's view, as media"; failed=1; fi
if grep -q "views: horde--music--shredder.mp3 kept for the page" "$work/body.txt"; then echo "  ok    and its music, kept for the page"; else echo "  FAIL  and its music, kept for the page"; failed=1; fi
check "round 1 comes"                                    "\[@terraverse/horde\] round 1: 6 coming" 20
sleep 10 # (a few of them in)
say "/horde cull"
check "a culled zombie is a kill, paid to who culled it" "\[@terraverse/horde\] a kill by body" 10
# the wall: a mod's panel, opened, and a sale asked of it as a page asks (sprint 187)
say "/horde shop"
check "the wall's panel opens for the body"              "\[@terraverse/horde\] the wall opened for body" 10
printf '{"t":"ui","name":"panel.event","payload":{"mod":"@terraverse/horde","id":"1","name":"buy","args":["shells"]}}\n' >&3
check "the panel's ask reaches its mod"                  "\[@terraverse/horde\] body asks the wall for shells" 10
printf '{"t":"ui","name":"panel.close","payload":{"mod":"@terraverse/horde","id":"1"}}\n' >&3
# G: the wiki's key, taken by horde for the shop, pressed as a client sends it (sprint 187)
printf '{"t":"ui","name":"key","payload":{"key":"wiki"}}\n' >&3
again() { [ "$(grep -c "\[@terraverse/horde\] the wall opened for body" "$log")" -ge 2 ]; }
for _ in $(seq 1 10); do again && break; sleep 1; done
if again; then echo "  ok    G, the key horde took, opens the wall"; else echo "  FAIL  G, the key horde took, opens the wall"; failed=1; fi
printf '{"t":"ui","name":"panel.close","payload":{"mod":"@terraverse/horde","id":"2"}}\n' >&3
say "/horde cull"; sleep 4; say "/horde cull"; sleep 4; say "/horde cull"
check "the round's last dead, round 2 comes"             "\[@terraverse/horde\] round 2: 9 coming" 40
say "/horde end"
check "the match ends, overrun"                          "\[@terraverse/horde\] overrun in round 2" 10
began() { [ "$(grep -c "\[@terraverse/horde\] a match begins" "$log")" -ge 2 ]; }
for _ in $(seq 1 30); do began && break; sleep 1; done
if began; then echo "  ok    and a new one begins, the yard built again"; else echo "  FAIL  and a new one begins, the yard built again"; failed=1; fi
if grep -qE "ERROR\[Server\]: mods: \[@terraverse/horde\]" "$log"; then echo "  FAIL  horde threw:"; grep -A2 "ERROR\[Server\]: mods: \[@terraverse/horde\]" "$log" | head -8; failed=1; fi

echo '{"t":"leave"}' >&3
kill -INT "$server" 2>/dev/null || true
wait "$server" 2>/dev/null || true
kill "$body" 2>/dev/null || true
cp "$log" "$root/.output/holdout-check.txt"
[ "$failed" -eq 0 ] || { echo "holdout check failed (the server's log: .output/holdout-check.txt)"; exit 1; }
echo "holdout check: ok"
