# Sprint 157: art is baked once, never drawn at boot

`bun perf:boot` (sprint 153's tail, `apps/game/tests/checks/perf-boot`) measured a world's start: **27 s of a 44 s
boot is the TypeScript mods loading, 24 s of it `@terraverse/vehicles`**. A CPU profile of the load: 23.8 s is
`art.icon` ray-marching each item's shape (32 × 32 rays, each stepped through the whole distance field), ~4 s is
`art.held` sampling each shape into sixteenth cells, the rest is noise. Every boot, warm or cold, redraws every
picture, though the PNGs it writes are already on disk from the last: a drawn picture is named by the hash of its
pixels, so the runtime can't know a name without drawing. The planes and the jet (4 Dec) made it 10×. **A picture
is a function of the mod's source: it's made when the mod is prepared, and a boot only looks it up.**

## What's wrong, and where

| Seen | Why | Where |
|---|---|---|
| Every boot draws every icon, 24 s for vehicles | `art.icon` traces at load; nothing is kept between loads | `runtime/api/art/art.ts`, `light/icon.ts` |
| A held shape is sampled every boot, ~4 s | `art.held` voxelises at load | `light/voxels.ts`, `content/items.ts` |
| A drawn picture can't be found without drawing it | named by its pixels' hash | `content/media.ts` (`draw`) |
| A shape can't be named without drawing it | nodes are closures, with no identity | `runtime/api/shape/node.ts` |
| A player installing a mod pays the drawing too | published mods are source; only a server's prepare builds them | `terra/registry/pack.ts`, `project/prepare.ts` |

## Decided

- **Every shape and material has a key:** a hash of what it is, made as it's built. A node's key is its kind,
  its checked values and its children's keys, and a material's is its checked definition. Building a shape tree is
  milliseconds; only drawing it costs, so a key is free where a picture isn't.
- **A drawing is keyed by what makes it:** what's drawn (icon, surface, rings, texture, held), its inputs' keys and
  options, and `ART_VERSION`. A golden test pins a reference icon's, face's and held shape's bytes: change how art
  draws without bumping `ART_VERSION` and the test fails and says so (as terragen's goldens pin a world code).
- **`terra prepare` bakes.** After the server's mods are built, a `bake` step loads them once with no engine (the
  dry run `terra art` has) and draws everything they declare, into each built mod's `art/`, with an index
  (`art/baked.json`: key → its picture's file, or its held cells). Drawings already made are taken from the
  project's art cache (`.terra/art`, content-addressed by key, what this bake didn't use pruned), so a `terra dev`
  edit redraws only what changed.
- **The runtime never draws.** In the sidecar, `art.*` and an item's icon and held shape are looked up in the
  mod's `baked.json`. A miss is a loud failure (`ART_NOT_BAKED`: "prepare the server again: terra prepare"), never
  a silent draw: a boot can't fall back to waiting on art.
- **Prepare runs where it's needed:** a server's `terra prepare`, `terra dev`'s re-prepare on save, the game's
  staging (`stage-runtime.sh` prepares the game's own server folder), a world's own server (the shell's
  `world_server.cpp` prepares on install), release packaging (which stages). The engine itself doesn't change: it
  gets files.
- **A published mod ships its bake.** `terra publish` already prepares: a mod's prepare bakes it too (the mod and
  the mods it builds on, loaded in a dry run of its own) into `baked/`, which the package carries; a server's bake
  takes each mod's shipped drawings before drawing any. A player installing a mod doesn't wait on its art.

## Phases

0. **Measured** (done): `bun perf:boot`. The default world, cold, from launch: in the world at 33.8 s, the far
   view at the horizon at 44.0 s; the mods 26.6 s of it (vehicles 24.3, tools 1.1, arms 0.8).
1. **Keys.** `key` on every `Node` and `Material`; tests that the same source gives the same key, and that any
   value, material or child changed gives another.
2. **Bake and look up.** The art store (bake mode: cache, draw, write; baked mode: look up, miss fails),
   `ART_VERSION` and its golden, `baked.json` per built mod, held cells included.
3. **Prepare bakes.** The `bake` step after `build`, its progress shown; the sidecar's runtime in baked mode;
   `.terra/art` cache and pruning; `terra art` drawing through the same store.
4. **Publish ships it.** A mod's prepare bakes it into `baked/`; the pack carries it; a server's bake reads
   installed mods' `baked/` first.
5. **Proved:** terra's tests, the game staged and booted, `bun perf:boot` before and after (the mods' step from
   ~27 s to well under a second), `bun check:mods`.

## Log

- **10 Dec, phases 1–5 done.** Shape nodes and materials have keys. The art store either bakes (draws, with
  `.terra/art` as the cache by key) or reads what was baked (a lookup, where a miss is `ART_NOT_BAKED`).
  `ART_VERSION` is pinned by a golden test (`tests/runtime/baked.test.ts`). Prepare bakes as its last step, and
  first takes in the previous build's art and each mod's `baked/`.
  - A folder prepared before baking existed gets baked once, by `terra runtime`. It says so on stderr and fits
    in the engine's 60 s load window.
  - `terra publish` (and `--dry-run`) bakes into the mod's `baked/`, which `pack.ts` ships.
  - The mods fixture now has a drawn item, so `check:mods` covers a real boot finding baked art, through a
    restart.
- **Measured** (`BUILT=1 bun perf:boot`, Xvfb, default world). Cold boot, before → after:
  - the mods step: 26.6 s → 0.36 s (vehicles 24.3 s → 54 ms);
  - into the world: 33.8 s → 6.4 s;
  - the far view to the horizon: 44.0 s → 14.5 s.

  Warm, into the world: 37.3 s → 2.7 s; to the horizon: 47.7 s → 8.0 s.
- **Prepare's cost:** the first stage (cold cache) bakes in about 23 s. After that a restage takes 0.7 s.
  Publishing vehicles takes about 21 s and ships 53 files (2.2 MB, mostly `baked.json`'s held voxels).
- **Tests:** 182 terra tests, typecheck, lint and `check:mods` all pass.
