#!/usr/bin/env bash
# The starter set's plant species (sprint 176): registry/mods/flora/server/species.json, what @terraverse/flora
# declares. Drawn once from flora::STARTER_SEED's founders and the floragen lab's favourites
# (library/universe/worlds/gen/flora/floragen/lab/candidates.json), then kept as data: a world grows a species as it's written, so this is
# run by hand when the set should change, never by a build.
set -euo pipefail

root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
game="$root/apps/game"
bash "$game/scripts/build.sh" -j > /dev/null
tool="$root/.output/tools/flora-starter"
mkdir -p "$(dirname "$tool")"
flora="$game/library/universe/worlds/gen/flora/floragen"
g++ -std=c++20 -O2 -I"$game" -I"$game/library/vendors/jsoncpp" -o "$tool" \
	"$flora/tools/starter.cpp" "$game/src/engine/build/define/species/species.cpp" "$game/library/vendors/jsoncpp/jsoncpp.cpp" \
	"$flora/genes/genes.cpp" "$flora/genes/presets.cpp" "$flora/genes/lineages.cpp" "$flora/genes/species.cpp" \
	"$flora/common/colour.cpp" \
	"$root/.output/build/src/terragen/libterragen.a" "$root/.output/build/src/fixed/libfixed.a"
"$tool" "$flora/lab/candidates.json" "$root/registry/mods/flora/server/species.json"
