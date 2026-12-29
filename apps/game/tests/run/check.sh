#!/usr/bin/env bash
# The check before a commit (a minute or two): the tuning headers and error catalogues, the libraries' quick tests,
# the engine's unit tests and the UI's types. CI runs the rest (the slow
# tests, a headless world, the check:* harnesses).
#   bun check                    all of them
#   bun check --changed [base]   only what uncommitted changes reach (or everything since base)
set -euo pipefail
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
# (the libraries' tuning headers first: a stale one means its tuning.json isn't what's built)
bun "$root/apps/game/scripts/gen/tuning.ts" --check
# (and the error catalogues': a stale one names codes the engine doesn't throw)
bun "$root/apps/game/scripts/gen/errors.ts" --check
(cd "$root/apps/game" && bun test scripts/gen scripts/check)
# (and the UI's pure rules: the inventory's hand)
(cd "$root/apps/game/src/client/app/shell/interface" && bun test src)
# (and scenes, the runtime's world.scenes: their tests; props typed; and Holdout's scenes, each passing its check)
(cd "$root/apps/cli" && bun test tests/runtime/scene)
(cd "$root/registry/mods/props" && bunx tsc --noEmit -p server)
(cd "$root/registry/servers/holdout" && TERRA_ENGINE="$root/.output/bin" bun "$root/apps/cli/bin/terra.ts" view > /dev/null) \
	|| { echo "holdout's scenes fail their check (terra view in registry/servers/holdout to see why)"; exit 1; }
# (and src/'s boundaries: nothing new crosses between engine, server and client, the record only shrinks)
bun "$root/apps/game/scripts/check/boundaries.ts"
if [[ "${1:-}" == --changed ]]; then exec bash "$root/apps/game/tests/run/test.sh" --hot "$@"; fi
bash "$root/apps/game/tests/run/library.sh" hot
bash "$root/apps/game/tests/run/unit.sh"
bun run --cwd "$root/apps/game/src/client/app/shell/interface" typecheck
# the docs' examples (```ts check) against the types mods get: the docs can't drift from the API
bun run --cwd "$root/apps/cli" check:docs
