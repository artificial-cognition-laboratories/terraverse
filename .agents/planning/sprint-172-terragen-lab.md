# Sprint 172: the terragen lab

A dev client for tuning the generator by eye. `bun dev:terragen` opens a window with the planetarium
we use in game and a panel of terragen's tuning constants. Changing one rebuilds the planet while the old
one stays on screen. Save writes the change into the repo, where it shows up in the git diff. Asked for
by Cody, 15 Dec 2026, as the first of a pattern: floragen, movement and the rest get labs of their own.

**The measure:** Cody changes a river constant, sees the new planet within a few seconds from the same
camera, flips A/B between the saved planet and the new one, saves, and the git diff shows only
`tuning.json` and its generated header.

## What's there today

- **terragen's tuning is scattered.** About 286 file-local `const` values across `src/` (63 in
  `out/atlas.cpp`, 40 in `land/rivers/runs.cpp`), mixed in with plain locals. Some are tuning
  (`RIVER_FROM`, `LAKE_DEPTH`, `DETAIL_M`), some aren't. None can change while the program runs.
- **Worlds are cached by their code, and nothing else.** `worldFor` keeps the 4 most recent by the
  code's text (`world.cpp`). `gridFor` keeps 4 by `grid_key`, and on disk by build + key
  (`grid_file.cpp`). Neither knows about tuning, so a tuned world needs its own key (invariant 9).
- **The planet is served already.** `shell::Planetarium` (`client/views/scenes/kinds/planetarium.h`) is a
  manager. The page asks for a body, whoever is serving makes it on a worker, and the old body stays on
  screen until the new one's coarse layer is built. Layers (elevation, temperature, plates) and their
  rail are already in the page (`worldgen/LayerRail.vue`). The lab is a new server for this, not a
  new viewer.
- **Bodies are found by code string.** The planetarium decodes `horizon.code` in about six places
  (`planetarium.cpp`, `space/sky.cpp`, `overlays/tinting.cpp`, `far/land/terrain.cpp` via
  `bodyWorlds`). Tuning has to travel with the horizon to all of them.
- **A cold planet grid takes ~3.5 s at any size** (step 1: 2.5 s of it erosion), the grid being 64 002
  cells; a `World` over a kept grid takes 0.1 to 0.2 s. So a small world buys nothing for a rebuild.
- **A precedent for generated code:** the wire's ops are written in `ops.ts` and generated into
  `sidecar/ops.h` by `bun run gen`.

## Decisions

- **Tuning is a table, one per library.** `library/world/terragen/tuning.json` declares each constant
  once:
  - `name` (`rivers.from`), dotted by group
  - `value` as a decimal string, so it converts exactly to fixed point
  - `min`, `max`, `unit` and a one-line reason (`why`)
  - `tier`, what a change rebuilds:
    - `grid`: the planet grid, about 3 s
    - `world`: the `World` over a kept grid (runs, streams, detail), under a second
- **Shipped values are compiled in.** `bun gen:tuning` turns each `tuning.json` into a `tuning.gen.h`
  beside it, as `ops.ts` becomes `ops.h`:
  - a `Tuning` struct whose fields are the knobs (`t.rivers.from`), defaulting to the shipped values
  - a table of each knob's name, field, range, unit, tier and reason, for the lab to read
  The generator is shared by every library that has a `tuning.json`; what every table shares (a
  knob's shape, reading a value, hashing a tier) is `library/tune/tune.h`, header-only, namespace `tune`.
  The header is checked in, and `bun check` fails if it's stale (as `check:palette` does). The generator
  also writes the JSON back in one form (keys in schema order, tabs), since the lab saves it through
  jsoncpp, which sorts keys: a saved change is only its values in the diff. The shipped game reads no
  file at runtime.
- **A world is made from (code, tuning).** `WorldCode` gains `std::shared_ptr<const Tuning> tuning`.
  `decode(text)` gives the shipped tuning; `decode(text, tuning)` gives a tuned one. Most of terragen
  already receives the code or the `World`, so a constant read deep in the code becomes
  `code.tuning->rivers.from`, with no globals. Constants that size arrays stay `constexpr` and are never
  tunable. A `WorldCode` is still only what its text says: tuning is the generator's, never the code's.
- **Caches are keyed by tuning.** `grid_key` gains a hash of the grid-tier knobs, and `worldFor` a
  hash of all of them, **only when they differ from shipped**. Shipped worlds keep their keys, so no kept
  grid is thrown away. The recent-4 caches make an A/B flip instant.
- **Moving a constant into the table changes nothing.** Every golden stays as it is. That's the proof the
  move was exact, and it's checked at every step.
- **Saving tuning changes world codes.** Saving rewrites `tuning.json`, and the next build makes different
  land. So a saved change is a generator change: the goldens move and it rides the batched TF bump. The
  lab says so when you save.
- **The host is the launcher with another page.** `terraverse --lab terragen` boots the shell as for the
  menu, but loads `lab.html#terragen` and runs no menu (main checks the lab can run before the window
  opens). A `lab::Terragen` serves the shell's planetarium bodies made from (code, tuning) and answers
  the lab's verbs. A new folder, `client/app/shell/lab/` (listed in the shell's CMake, where sprint 171
  wasn't working), so no god file grows. Making a planet from a code was the menu's alone; it's now a
  leaf both share (`shell::Bodies`).
- **The lab's verbs are shared by every lab** (`bridge/types.ts`):
  - `lab.knobs`: every knob, with its value, shipped value, range, unit, tier and reason
  - `lab.set`: change one; the engine answers with the tier it's rebuilding, and the page waits for the
    planet's event
  - `lab.reset`: one knob, or all of them, back to shipped
  - `lab.flip`: show the saved tuning or the edited one (A/B)
  - `lab.save`: write `tuning.json` and say which knobs changed
  The engine is the authority: the page shows what `lab.knobs` last said, never a value it assumed.
- **The page is a lab, laid out once.** Knobs grouped and searchable, each with its tier, a slider snapped
  to fixed steps, and its reason. Beside them, the knobs that differ from shipped, the A/B switch, save,
  the code field, the layer rail and the rebuild status. The panel and the diff list go in the kit, ready
  for the next lab.
- **`bun dev:terragen`** runs the engine with `--lab terragen` against Vite (page hot reload), as `bun dev`
  does, and regenerates `tuning.gen.h` whenever `tuning.json` changes.
- **Any world.** The page's code field shows any code; the default world to start (step 1: size doesn't
  change what a rebuild costs).

## Open

- **Which constants come next** after the first stage. Moved a stage at a time, when someone comes to
  tune it; this sprint doesn't move all 286.
- **Labs for floragen and movement.** Movement's tuning is mostly in `game/moves.json` and
  `vehicles.json` already, so its lab may edit those rather than a `tuning.json`. Settled when that lab
  is planned.
- **The name.** "Lab", so it doesn't collide with the crafting bench or `--planetarium-bench`.

## Steps

1. **Measure.** Time a cold grid and a `World` over a kept grid, at 2k and the default size, so the tiers'
   costs are real numbers, not guesses.
2. **The table and its generator.** `tuning.json`, `bun gen:tuning`, `tuning.gen.h`, its staleness
   check. `WorldCode` carries the tuning; caches are keyed by it as decided. The first knobs: the water
   stage (`planet/climate/water.cpp`: `LAKE_DEPTH`, `PAN_WET`, `RIVER_FROM`, `RIVER_TO`, a grid tier) and
   the world's detail (`DETAIL_M`, `DETAIL_SLOPE`, the world tier). `test:hot` and `test:slow terragen`:
   goldens unchanged. A unit test: a tuned code makes different land under a different key, and the
   shipped key is unchanged.
3. **Tuning reaches the planetarium.** `far::Horizon` carries it; every decode in the planetarium and
   `bodyWorlds` passes it on. `--planetarium <code>` still draws the same planet.
4. **The host.** `--lab terragen`, `lab::Terragen` serving bodies, `lab.*` verbs on both sides of the
   bridge. A headless check: set a knob, the world rebuilds under a new key, reset returns the shipped
   key.
5. **The page.** The kit's knob panel and diff list, the lab page, A/B, save. `bun dev:terragen`. Seen by
   Cody in the window.
6. **AGENTS.md.** The lab and `dev:terragen` under Running and checking, `tuning.json` under Content is
   data, and the repo map's stale paths fixed (planetarium and terragen have moved).

## Log

- **16 Dec, steps 1 to 5 built** (Claude, with Cody's go-ahead to build it as a sprint, 15 Dec).
  - Step 1: grid 3.3 to 3.6 s cold at 4k, 16k and 314k round; the world over it 0.1 to 0.2 s.
  - Step 2: six knobs moved (water: lake_depth, pan_wet, river_from, river_to; detail: metres,
    slope). `test:hot` and `test:slow terragen` pass, goldens unmoved; `tests/tuning.cpp` holds the
    parse rule, the header against its text, and the keys (shipped unchanged, a world knob leaves the
    grid's key alone, a grid knob doesn't).
  - Step 3: `far::Horizon` carries the tuning (`world()`, `tuned()`); the far tiles kept on disk are keyed
    by it too (a third cache, found on the way). `check:terragen` passes (43/43). `check:far` fails on
    its tree sample (36 trunks, wants 50) with ground and water at 100%: the trees are sprint 171's
    uncommitted planting work, not this.
  - Step 4: `--lab`, `lab::Terragen`, `Knobs`, the `lab.*` verbs. `TestLab` passes (set, refused,
    flip, reset, save read back). A bad `--lab` exits 1 with its reason. Found: the debugger's page was
    worked out from the shell's URL, and `lab.html#terragen` made it `lab.html#terragen/debugger.html`;
    `besides()` drops the hash now.
  - Step 5: the page (kit `Knob`, the lab's `KnobList`, `Changes`, `TerragenLab`), `bun dev:terragen`
    (regenerates the header as the lab saves). Typecheck and the Vite build pass. Run on a headless
    sway (never the desktop) and screenshotted: it boots, its knobs and the planet show. **Not seen:**
    a change going through, since the headless sway takes no clicks. Cody's to try in the window.
