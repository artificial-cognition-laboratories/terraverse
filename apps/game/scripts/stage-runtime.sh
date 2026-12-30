#!/usr/bin/env bash
set -euo pipefail

root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
out="$root/.output"

# What a part took, said as it ends when it's a second or more: on a release's slow disk that adds up, and the log
# should say where it went
took() {
	local spent=$((SECONDS - began))
	if ((spent > 0)); then echo "stage: $1 in $spent s"; fi
	began=$SECONDS
}
began=$SECONDS

stage() {
    local source=$1 target=$2
    mkdir -p "$out/$target"
    if command -v rsync >/dev/null; then
        rsync -a --delete "$root/$source/" "$out/$target/"
    else # Git Bash on Windows has no rsync
        rm -rf "${out:?}/$target"
        cp -a "$root/$source" "$out/$target"
    fi
}

# The executable uses its parent directory as both share and user path in
# RUN_IN_PLACE builds. Mirror only resources here; user worlds and account
# data in .output are deliberately outside these targets.
stage apps/game/assets/game games/terraverse
stage apps/game/assets/motion games/terraverse/motion # the motion store (after the game's own: its --delete drops it)
stage apps/game/assets/sound games/terraverse/sound # the sound store (bun sweep:sound; library/render/sound reads it)
rm -rf "$out/games/terrafirma" # the game's old id (rename step 2): its folder here would be a second game
stage registry/shaders client/shaders
stage registry/textures textures
stage apps/game/assets/fonts fonts
stage apps/game/assets/matter matter
stage apps/game/assets/world world
stage apps/game/assets/misc misc
took "resources"

# The sky's galaxy, baked by the engine once (seconds, every core) and shipped in
# client/ (planetarium/space/picture.h), so a player's first world isn't made
# beside it. The engine skips it if this version's there; staged before a build, it waits.
engine="$out/bin/terraverse"; [[ -x "$engine.exe" ]] && engine="$engine.exe"
[[ -x "$engine" ]] && "$engine" --bake-galaxy "$out/client"
took "the galaxy"
# The motion store, baked (library/universe/entities/figure/src/baked.h): its JSON read once, here, into the one file the game reads
# at launch. Staged before a build, the game refuses to start and says to stage again.
[[ -x "$engine" ]] && "$engine" --bake-motion "$out/games/terraverse/motion"
took "the motion store"
# Every material's texture, painted from its matter (library/universe/matter/look): the blocks registry.cpp makes
# from the tables name them. Staged before a build, the materials are drawn as the missing texture until staged again.
if [[ -x "$engine" ]]; then
	mkdir -p "$out/games/terraverse/textures/materials"
	"$engine" --bake-materials "$out/games/terraverse/textures/materials"
fi
took "the materials"

# A server folder prepared, quietly, unless it fails: then what it said, and staging stops. From inside the folder,
# as terral prepare runs there: the bundler names each source from where it's run, and a build that reads the same
# as the last keeps its baked assets (sprint 198), rather than baking them all again
# The bake's engine starts the sidecar as TERRA_CLI: terral, the source one, except on Windows, which can't start a
# shell script ("not a valid Win32 application"); there it's the terra.exe built beside the engine (sidecar/terra.cpp's
# locate), which `bun run build` in apps/cli makes from the same source, before the engine in a release
cli="$root/apps/cli/bin/terral"; [[ -x "$out/bin/terra.exe" ]] && cli="$out/bin/terra.exe"
# A server never prepared here starts from the art the ones before it drew (.terra/art, each picture named by what
# it's drawn from): they run many of the same mods, and drawing them is most of a first stage.
prepared=()
prepare() {
	local said began=$SECONDS other
	if [[ ! -d "$1/.terra/art" ]]; then
		mkdir -p "$1/.terra/art"
		for other in ${prepared[@]+"${prepared[@]}"}; do cp -R "$other/.terra/art/." "$1/.terra/art/"; done
	fi
	said="$(cd "$1" && TERRA_ENGINE="$out/bin" TERRA_CLI="$cli" bun "$root/apps/cli/bin/terra.ts" prepare . 2>&1)" \
		|| { echo "$said" >&2; echo "stage: preparing $1 failed" >&2; exit 1; }
	prepared+=("$1")
	echo "stage: prepared ${1#"$root/"} in $((SECONDS - began)) s"
}

# The game's own server folder (apps/game/server): its official TypeScript mods, prepared
# from source here, then only what runs (.terra's build and manifest, which point nowhere
# outside it) staged as the engine's default server folder, with its blocks and items as the
# engine baked them (.terra/assets, sprint 198): prepare runs the staged engine, so it's built first.
[[ -d "$root/apps/cli/node_modules" ]] || (cd "$root/apps/cli" && bun install --frozen-lockfile >/dev/null)
prepare "$root/apps/game/server"
rm -rf "$out/server"
mkdir -p "$out/server/.terra"
cp "$root/apps/game/server/package.json" "$root/apps/game/server/server.config.ts" "$out/server/"
cp -a "$root/apps/game/server/.terra/build" "$root/apps/game/server/.terra/manifest.json" "$root/apps/game/server/.terra/assets" "$out/server/.terra/"

# The games the game ships (registry/servers: Holdout, sprint 186), each prepared the same way into servers/<name>,
# its package.json saying what the Online tab shows. Played as a world of the home's own (shell/bridge/games.h).
rm -rf "$out/servers"
for dir in "$root"/registry/servers/*/; do
	name="$(basename "$dir")"
	# a game still being designed (only its game.md) isn't a server yet: said, and left out
	if [ ! -f "$dir/server.config.ts" ]; then echo "stage: registry/servers/$name has no server.config.ts yet, not staged" >&2; continue; fi
	prepare "$dir"
	mkdir -p "$out/servers/$name/.terra"
	cp "$dir/package.json" "$dir/server.config.ts" "$out/servers/$name/"
	# its page's readme (the library's game page), when it has one
	if [ -f "$dir/README.md" ]; then cp "$dir/README.md" "$out/servers/$name/"; fi
	cp -a "$dir/.terra/build" "$dir/.terra/manifest.json" "$dir/.terra/assets" "$out/servers/$name/.terra/"
	# what the menu reads of it (games.h): its title and world code from server.config.ts (its system, made a
	# disc or a cube by its world: apps/cli's worldCode), its line from package.json
	bun -e 'globalThis.defineServer = c => c
		const [dir, out, cli] = process.argv.slice(1)
		const { PLANE_DEFAULTS, worldCode } = await import(cli + "/src/terra/project/server/world.ts")
		const config = (await import(dir + "/server.config.ts")).default
		const pkg = await Bun.file(dir + "/package.json").json()
		const world = config.world && { ...PLANE_DEFAULTS, ...config.world }
		await Bun.write(out, JSON.stringify({ title: config.title, description: pkg.description ?? "", system: worldCode(config.system, world) }, null, 4))' \
		"$dir" "$out/servers/$name/game.json" "$root/apps/cli"
done

# CMake writes translated .mo files here when gettext is available. Keep
# bundled translations as a fallback without deleting generated output.
if [[ -d "$root/apps/game/assets/locale" ]]; then
    mkdir -p "$out/locale"
    cp -a "$root/apps/game/assets/locale/." "$out/locale/"
fi
