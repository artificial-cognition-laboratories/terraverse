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

# Mirrors a folder; what's baked inside it (the names after) is left as it is, for stage/bakes.ts to keep or make
stage() {
    local source=$1 target=$2 baked kept=()
    shift 2
    for baked in "$@"; do kept+=(--exclude="/$baked"); done
    mkdir -p "$out/$target"
    if command -v rsync >/dev/null; then
        rsync -a --delete ${kept[@]+"${kept[@]}"} "$root/$source/" "$out/$target/"
    else # Git Bash on Windows has no rsync
        rm -rf "${out:?}/$target"
        cp -a "$root/$source" "$out/$target"
    fi
}

# The executable uses its parent directory as both share and user path in
# RUN_IN_PLACE builds. Mirror only resources here; user worlds and account
# data in .output are deliberately outside these targets.
stage apps/game/assets/game games/terraverse motion sound textures # (textures/: only the materials the engine paints)
stage apps/game/assets/motion games/terraverse/motion motion.bin stage.key # the motion store
stage apps/game/assets/sound games/terraverse/sound # the sound store (bun sweep:sound; library/render/sound reads it)
rm -rf "$out/games/terrafirma" # the game's old id (rename step 2): its folder here would be a second game
stage registry/shaders client/shaders
stage registry/textures textures
stage apps/game/assets/fonts fonts
stage apps/game/assets/matter matter
stage apps/game/assets/world world
stage apps/game/assets/misc misc
took "resources"

# What's made rather than copied: the engine's own bakes, and the servers the game ships, prepared by the staged
# engine. Each is made again only when what it's made from changes; --fresh makes them all
# (--draw: and every picture the mods draw, minutes).
[[ -d "$root/apps/cli/node_modules" ]] || (cd "$root/apps/cli" && bun install --frozen-lockfile >/dev/null)
bun "$root/apps/game/scripts/stage/index.ts" "$@"

# CMake writes translated .mo files here when gettext is available. Keep
# bundled translations as a fallback without deleting generated output.
if [[ -d "$root/apps/game/assets/locale" ]]; then
    mkdir -p "$out/locale"
    cp -a "$root/apps/game/assets/locale/." "$out/locale/"
fi
