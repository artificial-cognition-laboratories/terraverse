#!/usr/bin/env bash
# Land made in any order is the same land, and a client's maker makes it byte for byte (tests/game/land_order.cpp,
# in terraverse-world). ORDERS="forward reverse" by default (a number is a shuffle by that seed).
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
LAND_ORDERS="${ORDERS:-}" exec bash "$root/apps/game/tests/run/game.sh" land_order
