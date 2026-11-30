# Sprint 134: a river is a surface

Seen in the game (2026-11-30): a river's top bulges mid-stream, steps where it should slope, and stops
short of its banks. Its surface is decided column by column (each 1 m column finds its own nearest run and
reads that run's profile), stored per node (a whole node plus 4 bits of part in `param2`), risen per map
block by the weather and clamped inside its node, then averaged back together at node corners by two
renderers that do it differently. Nothing holds *one* surface for a river; every stage guesses it again
from the last one's rounding.

Sprint 122 planned this as a function (its phase 2), then chose "the map carries it" as simpler. That
choice is reversed here: the map can't carry a surface finer than its nodes, and everything downstream
has been patching that since.

## The one idea

**A river's surface is a field, and everything reads the field.** Each reach has a profile η(s) along its
centreline; any point (x, z), at any precision, maps to its distance along (s) and across (n), and its base
surface is η(s), level across the channel. The weather moves the field as a whole, a reach at a time. The
client adds only deviations: the current's look, and passing disturbances. Nothing stores a level per
node or per column.

| Layer | What it is | Owner | Tier |
|---|---|---|---|
| 1. Base surface | η(s) per reach: smooth down a ramp, a step at a fall, meeting at confluences | terragen, pure, fixed point | Function of the world code |
| 2. Hydraulic state | Discharge Q per reach → depth and speed (Manning's rating curve) | the server (`rivers::Network`), sent per reach | Settled |
| 3. Flow field | Velocity from Q over the cross-section (fast mid-stream, slow at banks); Froude → white water, standing waves | derived wherever it's read | Function |
| 4. Deviation | η′: wakes, splashes, what a body pushes aside; carried by layer 3, dies to zero | the client's shallow step (`shallow.h`) | Live, near the camera |

## Decisions

- **Sixteenths are what it's drawn and judged at, not what it's stored at.** The wet edge is where η stands
  over the fine ground, which is already at sixteenths, so the water meets the land exactly.
- **One function, `river::surface(place) → { η, s, n, reach, way }`**, in a library of its own
  (`library/world/river`, beside `rivers/`, held by `library_boundary()`). The generator carves under it;
  the server's matter, swimming, the grid and the flat drawing all sample it. It comes out of
  `terragen/src/world.cpp` (1882 lines) rather than growing it.
- **A point belongs to one reach,** chosen once by its place on the centreline network, not by each column's
  nearest run. Where reaches meet, the tributary's profile is made to end at the main river's level, so a
  confluence has no seam to average over.
- **A river node is marked, not measured.** `param2` says "river water" (and which way it's held); `fill::PART`
  goes. Whether a node is wet comes from the field: a node is river water where η covers it.
- **The wire carries Q per reach, not rise per block.** The client already runs terragen (the far view), so it
  evaluates η itself; `TOCLIENT_RIVERS` sends reach ids and discharges (protocol bump). `riseAt` and its
  bilinear blend between map blocks go.
- **Within its brim this sprint.** Q raises and lowers the surface smoothly. Past the bank lip it's held at the
  lip, marked `TEMP:` with the date; floods over the floodplain are the next sprint, built on this.
- **Lakes and the sea stay level,** and their code stays as it is. Only rivers and streams move onto the field.
- **A world-code bump.** Generation's river carving changes, so the version moves and the goldens are re-pinned.

## Phases

0. **See it fail.** A probe dumping a cross-section of the screenshot's river: each column's run, `t`, level and
   part, with and without rise. Confirms which causes bite (mixed runs, the clamp, corner averaging) and
   becomes the regression: a test that a cross-section's surface is level and a reach's falls monotonically.
1. **The field.** `library/world/river`: reaches from terragen's runs, η(s) per reach (C1 down ramps, steps at
   falls, matched at confluences), and `surface(place)`. Pure, fixed point, `tests/` under `bun test:hot river`:
   level across, monotone down, the same answer twice, confluences continuous, any precision agrees with the
   coarser one.
2. **Generation on the field.** `World::ground` takes its river from `surface`; the bed is carved under η;
   `terra_column` marks river nodes without a part. Streams likewise. Version bump, goldens, `bun check:land`.
3. **The server reads the field.** The matter's river boundary (`run/rules/river_surface`, `sandbox/world`) holds
   a river cell at η; `rivers::Network` gives Q per reach and the rating curve gives depth; `TOCLIENT_RIVERS`
   sends Q per reach. `fill::surface`, `PART` and `riseAt` removed. `check:matter`, `TestSandbox`, `TestWater`.
4. **The client draws the field.** One sampler of η + depth(Q) shared by the grid and the flat drawing, at
   sixteenths, clipped to the fine ground. `held::corners` and its clusters removed for rivers; the grid's
   level is the field, its η′ the disturbance only. Swimming (`localplayer`) reads it. Seen in the game.
5. **The flow field.** Velocity across the channel from Q and the cross-section; the surface's flow (direction
   and speed) from it, white water where Froude > 1 or it's shallow over a steep bed, standing waves below
   falls. The current carries the disturbance and pushes a swimmer and dropped items.
6. **Budget and look.** The Performance lanes within sprint 122's budget (≤ 1.5 ms typical, ≤ 3 ms worst);
   the screenshot's river walked from source to mouth.

1–4 make the bug go away for good; 5 is what makes it a river.

## Done means

- A cross-section of any river is level; along it, the surface falls smoothly, steps only at falls, and meets
  its banks at sixteenths, with no strips or gaps at the edge.
- After rain a river rises evenly along its reach, no steps at block edges, and falls back as it drains.
- Water runs visibly faster mid-stream than at the banks, white over rapids, and carries a swimmer.
- `bun check`, `bun check:land`, `bun check:matter`, `bun check:moves`, `bun check:wiki` pass; the game client
  run and the river looked at.

## Not this sprint

Floods over the floodplain (the field past its brim), lakes and the sea on the field, local solves for piers
and weirs (sprint 122 phase 7), boats, erosion, tides.

## Status

- **Phases 1–4 built (2026-11-30), not yet seen in the game.**
  - Phase 0 skipped, by the user's call. `RiverSurfaceIsAField` (terragen) now holds the field: defined on every
    river column, the written nodes stand at it, unrounded down a run.
  - The field is terragen's `Ground::surface` (unrounded, set on a river's water and its banks, and a stream's)
    with `river_t`; `library/world/rivers/field` blends each grid cell's `Rise` down a run (its cell's to its
    receiver's) or, for a stream, between the grid cells round it, and keeps each column's base (`rivers::Field`).
    Generation is unchanged in land (no code bump): river nodes are plain `HELD`; `fill::PART` is gone.
  - Server: `terraRiverField`, `terraRiseOf`; the matter holds a river's top at the field (`run/rules/river_surface`).
    `TOCLIENT_RIVERS` ends with each cell's rise (protocol 111); lakes keep their per-block rise.
  - Client: `liquids::RiverSurface` (`sim/water/surface`), the Client's; `HeldWater::top` is the one read, by the
    grid's scan, the flat drawing (`held::levelAt`) and swimming. A column's base is a terragen ground: the main
    thread reads only known columns and asks for the rest on its own runner (the first cut computed them on the
    main thread and hung the join); the flat water's thread waits for them.
  - Deferred: the river search out of `terragen/src/world.cpp` (it shares ~15 file-level constants with the rest of
    `ground()`: its own refactor); `terra.cpp` (over the limit) grew by the field's two functions.
- **Drawn by column (2026-11-30).** A river's surface drawn per column at its field over the open sixteenths of the node
  it lies in (`Faces::rivers`, `Faces::riverOver`); the grid's scan takes a bank's or bed's column beside river water
  as wet (`Scan::riverBeside`). A stream's banks have no field of their own: its water's beside them (`besideSurface`).
  Fills the matter pours into a node the river's drawn over aren't drawn again.
- **Seen with `--probe river` on the user's world** (tests/probe/river.cpp, PROBE_AT): the weather's rise put a stream
  0.73 blocks over its generated surface, over its banks. The rise is now held to each column's brim
  (`Ground::brim`: a river's lip, a stream's freeboard), not 15/16 of a block. The ground's smoothing pulls a stream's
  first bank sixteenths under its water (11.19 against 11.58): the water lies over them.
