#!/usr/bin/env bash
# The herbs into the game (herbgen, library/universe/worlds/gen/flora/herbgen): assets/world/herbs.json drawn, each
# stage's sprite and each new item's picture written into registry/textures/base/pack, and crops.json's plants, nodes
# and items written from them. Kept data: run by hand when the herbs change (the herbgen lab's Save runs the same
# bake), never by a build.
set -euo pipefail

root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
game="$root/apps/game"
cmake --build "$root/.output/build" -j4 --target herbgen_bake > /dev/null
"$root/.output/build/src/herbgen/herbgen_bake" "$game/assets/world/herbs.json" "$game/assets/world/crops.json" \
	"$root/registry/textures/base/pack"
