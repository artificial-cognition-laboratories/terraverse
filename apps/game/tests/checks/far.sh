#!/usr/bin/env bash
# The far view against the world: generate areas of a terra world headless
# and check, column by column, that core.terra.surface (what the far view
# draws) is what the generator made: the ground's block and height and the
# water over it, in the middle of regions of an atlas planet. (Trees are
# planted per map chunk, which a place's column isn't: surface has none on
# a planet.) And the trees: the far view's finest tile stands the
# trunks the generator stood, in the areas and the woods found by their cover.
# Builds the engine first.
set -euo pipefail

root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
[[ -n "${BUILT:-}" ]] || bash "$root/apps/game/scripts/build.sh" -j > /dev/null # (BUILT=1: the caller built it)
check() { # <code> <atlas> [body]: its output in its own log, its status its own
work="$(mktemp -d -p "$logs")"
world="$work/world"
mkdir -p "$world"
printf 'gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n' > "$world/world.mt"
printf 'mg_name = terra\nmgterra_code = %s\nseed = 1\nchunksize = 1\nplanet_atlas = %s\n[end_of_params]\n' "$1" "$2" > "$world/map_meta.txt"

port=$((30700 + 10 * checks + RANDOM % 10)) # (each check its own: they run together)
# no settings but the world's and this check's: a check can't depend on the minetest.conf of whoever
# runs it. Its own: the areas stay loaded till they're compared (under load, generating the rest took
# past the server's 29 s and it unloaded the first, read back as ignore: a miss that wasn't the land's)
printf 'server_unload_unused_data_timeout = 3600\n' > "$work/server.conf"
FAR_BODY="${3:-}" timeout 300 "$root/.output/bin/terraverse" --server --config "$work/server.conf" --world "$world" --probe far --port "$port" 2>&1 | grep -oE '(FAR|ERROR).*' > "$work/log.txt" || true
cat "$work/log.txt"

python3 -I - "$work/log.txt" <<'PY'
import sys
line = next((l for l in open(sys.argv[1]) if l.startswith("FAR columns")), None)
if not line:
    sys.exit("far check: no result (did the server start?)")
f = line.split()
n = dict(zip(f[1::2], f[2::2]))
columns = int(n["columns"])
ok = True
for what, need in (("ground", 0.9999), ("water", 0.9999)):
    share = int(n[what]) / columns
    print(f"far check: {what} {int(n[what])} of {columns} columns, {share:.3%} (need {need:.2%})")
    ok &= share >= need
# the trees: the far view's finest tile stands the generator's trunks (its hand-over to the near world)
trees = next((l for l in open(sys.argv[1]) if l.startswith("FAR trunks")), None)
if not trees:
    sys.exit("far check: no trunks counted")
t = trees.split()
world, far, both = int(t[3]), int(t[5]), int(t[7])
if world == 0 and far == 0:
    print("far check: no trees on either side (a barren body): nothing to hold the far view to")
elif world < 50:
    print(f"far check: only {world} trunks in the areas: too few to hold the far view to")
    ok = False
for what, share in ([] if world == 0 and far == 0 else [("of the world's trunks the far view has", both / max(world, 1)), ("of the far view's trunks the world has", both / max(far, 1))]):
    print(f"far check: {share:.1%} {what} ({both} of {world} and {far})")
    # (the far view's voxels are the near world's trees: its trunks the generator's own cut, terra::woodNodes)
    ok &= share >= 0.98
# and from afar, where it's averaged: as many trees as the generator stands, crowns over as much of the ground as
# the trees stamped there cover (Generator::canopy against Stands)
counted = next((l for l in open(sys.argv[1]) if l.startswith("FAR trees world")), None)
canopy = next((l for l in open(sys.argv[1]) if l.startswith("FAR canopy stamped")), None)
if counted and canopy:
    w, a = int(counted.split()[3]), float(counted.split()[5])
    cs = canopy.replace(",", "").replace(";", "").split()
    stamped, averaged = float(cs[3]), float(cs[8])
    if w or a:
        print(f"far check: the average counts {a:.0f} trees where the world stands {w}")
        ok &= abs(a - w) <= max(10, 0.15 * w)
    if stamped or averaged:
        print(f"far check: the average's crowns cover {averaged:.0f} columns, the stamped trees' {stamped:.0f}")
        # (crowns against crowns: the plants under them are the stamped tiles' own, not trees')
        ok &= abs(averaged - stamped) <= max(200, 0.2 * stamped)
sys.exit(0 if ok else "far check: FAILED")
PY
}
# The worlds don't share anything, so they're checked side by side (FAR_JOBS
# at once, all six by default), each one's
# report printed whole when it's done, in order
most="${FAR_JOBS:-6}"
logs="$(mktemp -d)"
trap 'rm -rf "$logs"' EXIT
checks=0
run() {
	(( checks == 0 )) || [[ -z "${FAR_FIRST:-}" ]] || return 0 # (FAR_FIRST=1: the default world alone)
	while (( $(jobs -rp | wc -l) >= most )); do wait -n || true; done
	( if check "$@" > "$logs/$checks.txt" 2>&1; then echo 0; else echo 1; fi > "$logs/$checks.status" ) &
	checks=$((checks + 1))
}

# TF27.dGVycmE: the default size, 16384 round: an atlas of radius 8192 / 2π, the standard layout
run TF27.dGVycmE "atlas-v2 radius=2607.5945876176133 segments=24 capLatitude=85 core=651.8986469044033 rounding=0.95 height=256"
# size 157088, large enough for the Moon to be stood on: the far view on another body
run TF27.dGVycmE.AgKAqoCAAG1mgICAgICAgICCVQ "atlas-v2 radius=25001.331700419654 segments=24 capLatitude=85 core=6250.3329251049136 rounding=0.94999999999999996 height=256" moon
# a world facing its star, its Moon held to it: the climate round the star's point, the far view and the clock
run TF27.dGVycmE.AQKAqoCAAG1mgICAgICAgICCVQ.AgVlYXJ0aAVFYXJ0aICAgP8TAAAAACIrBFmZgAAABG1vb24ETW9vboCAgAAIkTdQxAJYBFkNgAAA "atlas-v2 radius=10000.023384349968 segments=24 capLatitude=85 core=2500.005846087492 rounding=0.95 height=256"
# a double planet, on its other half: as much a world as the one you start on
run TF27.dGVycmE.AQKAqoCABG1mgICAgICAgICCVQ "atlas-v2 radius=10000.023384349968 segments=24 capLatitude=85 core=2500.005846087492 rounding=0.95 height=256" b7
# two suns, the seed's: the world their combined light warms
run TF27.dGVycmE.AQKAqoCAA21mgICAgICAgICCVQ "atlas-v2 radius=10000.023384349968 segments=24 capLatitude=85 core=2500.005846087492 rounding=0.95 height=256"
# and a close pair the code chooses, round the home system: Earth under both
run TF27.dGVycmE.AQKAqoCAAG1mgICAgICAgICCVQEBgGk "atlas-v2 radius=10000.023384349968 segments=24 capLatitude=85 core=2500.005846087492 rounding=0.95 height=256"
wait
failed=0
for ((k = 0; k < checks; k++)); do
	cat "$logs/$k.txt"
	[[ "$(cat "$logs/$k.status")" == 0 ]] || failed=1
done
exit "$failed"
