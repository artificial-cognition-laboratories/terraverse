#!/usr/bin/env bash
# Contact sheets of the figure's moves: bun pose-sheet [out-dir] (default .output/pose-sheet)
set -euo pipefail
cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
out="${1:-.output/pose-sheet}"
mkdir -p "$out"
g++ -std=c++17 -O1 -Iapps/game -Iapps/game/src -Iapps/game/src/engine -Iapps/game/library -Iapps/game/library/world -Iapps/game/library/space -Iapps/game/library/matter -Iapps/game/library/life -Iapps/game/library/geometry -Iapps/game/library/vendors/irr/include -Iapps/game/library/vendors/jsoncpp \
	apps/game/library/figure/pose.cpp apps/game/library/movement/reach.cpp apps/game/library/movement/walk.cpp apps/game/library/figure/skeleton.cpp apps/game/library/figure/motion.cpp apps/game/library/figure/flight.cpp apps/game/library/figure/seated.cpp apps/game/library/figure/catalogue.cpp apps/game/library/vendors/jsoncpp/jsoncpp.cpp \
	apps/game/library/figure/tools/sheet.cpp -o "$out/sheet"
"$out/sheet" "$out"
