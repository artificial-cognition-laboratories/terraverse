#!/usr/bin/env bash
# What must hold before a release is tagged, checked here in minutes rather
# than found by CI in half an hour: the engine builds, the libraries' tests pass, the UI
# typechecks and builds, and a world boots headless without Lua errors.
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
cd "$root"

# The key the game trusts must be the key CI signs with.
grep -qF "$(sed -n 2p apps/game/scripts/release/update-key.pub)" apps/game/src/engine/platform/release/release.cpp \
	|| { echo "gate: release.cpp's UPDATE_KEY isn't apps/game/scripts/release/update-key.pub" >&2; exit 1; }
grep -qF "$(sed -n 2p apps/game/scripts/release/update-key.pub)" apps/game/scripts/release/install.sh \
	|| { echo "gate: install.sh's PUBLIC_KEY isn't apps/game/scripts/release/update-key.pub" >&2; exit 1; }
bash apps/game/scripts/release/install-check.sh

cmake -S apps/game -B .output/build -DRUN_IN_PLACE=TRUE
cmake --build .output/build -j"$(nproc)"
# terra runs the game's TypeScript mods beside the engine; the boot below needs it, as CI builds it.
(cd apps/cli && bun install --frozen-lockfile && bun run build)
# Staged, then all of it baked again from nothing: what a release ships is never something kept that should have changed.
bun apps/game/tests/checks/stage.ts
# The libraries' tests, hot and slow: terragen's goldens pin what a world code means, and CI
# runs only the hot ones. The engine's modules are CI's (release.yml's Linux job runs them
# all, before anything is published): run here as well they were minutes of every release.
bash apps/game/tests/run/library.sh all
(cd apps/game/src/client/app/shell/interface && bun install --frozen-lockfile && bun run typecheck && bun run build)

world=$(mktemp -d)
trap 'rm -rf "$world"' EXIT
set +e
timeout 60 ./.output/bin/terraverse --server --gameid terraverse --world "$world/w" --world-code TF30.dGVycmE --port 30501 >"$world/boot.log" 2>&1
set -e
grep -q 'listening on' "$world/boot.log" || { cat "$world/boot.log"; echo "gate: the server didn't start" >&2; exit 1; }
if grep -q 'ERROR\[' "$world/boot.log"; then grep 'ERROR\[' "$world/boot.log"; echo "gate: errors booting a world" >&2; exit 1; fi
echo "gate: ok"
