#!/usr/bin/env bash
# Plants on a contact sheet, without a window (library/universe/worlds/gen/flora/floragen/tools/sheet.cpp, sprint 178): what an agent finds
# species by. Builds the tool from flora's sources, then runs it with what it's given:
#   bash apps/game/scripts/bake/flora-sheet.sh draw broadleaf 1 24 temperate /tmp/oaks
set -euo pipefail

root="$(cd "$(dirname "$0")/../../../.." && pwd)"
game="$root/apps/game"
flora="$game/library/universe/worlds/gen/flora/floragen"
tool="$root/.output/tools/flora-sheet"
sources=$(find "$flora" -name '*.cpp' -not -path '*/tools/*' -not -path '*/tests/*' -not -path '*/lab/*')
newest=$(ls -t $sources "$flora/tools/sheet.cpp" "$game/src/engine/build/define/species/species.cpp" | head -1)
if [ ! -x "$tool" ] || [ "$newest" -nt "$tool" ]; then
	mkdir -p "$(dirname "$tool")"
	g++ -std=c++20 -O2 -I"$game" -I"$game/library/vendors/jsoncpp" -o "$tool" \
		"$flora/tools/sheet.cpp" $sources "$game/src/engine/build/define/species/species.cpp" "$game/library/vendors/jsoncpp/jsoncpp.cpp" \
		"$root/.output/build/src/terragen/libterragen.a" "$root/.output/build/src/fixed/libfixed.a" -lz
fi
"$tool" "$@"
