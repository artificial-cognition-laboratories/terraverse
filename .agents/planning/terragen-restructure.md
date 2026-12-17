# terragen: restructured, measured

Started 2 Dec 2026. terragen goes from a flat set of topic folders round a 1 900-line `world.cpp`
to layers split by **when they run**, and the per-place half (what chunk loading waits on) gets
measured stage by stage, at every width the game reads it.

## The layers

```
library/platform/fixed/          fixed point (out of terragen: the system model needs it too)
library/universe/space/system/   the star, bodies, orbits, calendar, sun; takes a SystemSeed (WorldCode::system())
library/universe/worlds/gen/terra/terragen/src/
  base/     numbers on a sphere: noise, the grid's sphere, threads, progress (Steps), stages (timers)
  spec/     what a code says: code, processes (a card's), scale (radius, cell, metre), map (u, v)
  planet/   made once per code and kept: grid/, climate/, shape/ (erosion, drainage, geology), surface/
  land/     each place, on demand: rivers/ (the runs), streams/, relief/, ground/, under/, life/
  out/      what the game reads: atlas, preview, worlds (each body as a world)
  world.h   the door: World wires planet/ to land/
```

The build holds base/, spec/ and planet/ to the layers under them (`library_boundary(... NAME ...)` in
terragen's CMakeLists). land/ and out/ aren't held yet: land/ is still World's methods (below).

Output unchanged: goldens, `bun test:hot terragen`, `bun check:terragen` (43/43) all green after.
Kept grids are rebuilt once (their hash covers file paths, and every path moved).

## Pass 2: land/ into leaves

land/ is the old world.cpp cut by stage, still one class: every stage is a `World::` method reading
World's members. Each becomes a leaf with `Opts`, in this order (each leaving output unchanged):

1. **The rivers' runs** (`land/rivers/runs.cpp`): a `Runs` leaf, made once. It reads the amplifier's
   per-cell steepness and the streams' per-cell floors, so first:
2. **Amplifier and Streams split by time**: each has a per-cell half made with the world and a
   per-place half read on demand. The per-cell halves move to planet/ (or a made-with-the-world
   layer); then the runs follow them and land/ reads only what's made.
3. `land/detail.h` (the old file-level constants) dissolves into the stage that reads each.
4. `ground()` (428 lines) splits: water, banks, rivers' lines, the putting together.
5. `World::Coarse`'s thread-locals (how coarsely a thread reads) become a parameter of the read.

## Baseline (perf:land, 2 Dec, i7-9700K 8 cores, 23 GB)

The world from the 2 Dec crash dump, TF26.anJrZGJ5eDk.BAKAqoCAAWZAgICAgICAgICCVQ, 8 squares of 80² columns
through its widest river (`bun perf:land`, .output/perf/land.jsonl):

| width | first, 8 threads | again, 8 threads | first, 1 thread | top stages (first) |
|---|---|---|---|---|
| 1 | 94 µs, 13.0 chunks/s | 57 µs, 20 chunks/s | 47 µs, 3.3 chunks/s | streams carve 54%, smooth 19%, streams grow 10% |
| 8 | 84 µs, 13.8 | 48 µs, 23 | 64 µs, 2.4 | streams carve 52%, smooth 21% |
| 64 | 28 µs, 27 | 23 µs, 37 | 28 µs, 5.5 | smooth 31%, streams carve 29% |
| 512 | 11 µs, 61 | 11 µs, 64 | 10 µs, 14 | smooth 33%, terrain 17% |
| 4096 | 9 µs, 124 | 9 µs, 121 | 9 µs, 17 | smooth 39% |

(µs a column of thread time; chunks: 80 × 80 columns.) Making the world: 3.3 s cold (erosion 2.1 s),
0.3 s with its grid kept (`bun perf:gen`).

What it says:
- **The streams are most of a block's cost**: carve (each level's branches near a place, the nearest
  point of each, a linear scan through a `std::function`) is half; ~87 index lookups a column, each
  a shard mutex.
- **Threads fight**: a column's thread time doubles on 8 threads (47 → 94 µs), so 8 cores give 3.9×.
  The locks, and branches grown twice (14 658 grown on 8 threads, 5 977 on one).
- **A second look barely helps** (94 → 57 µs): the cost is the search, not building what's searched.
- **The amplifier's smooth surface** is the floor everywhere: 3–17 µs a column at every width.
- At 13 chunks/s, flying at 1 km/s across a front 10 chunks wide needs ~125: a factor of ten.

Not measured yet: the engine's side (emerge queue, sending, meshing, the order blocks arrive in),
and other machines (perf:land records the CPU, cores and RAM with each run).

## Deep dive (2 Dec): what fits the region design

**This world's levels** (628 320 round, cells 1 503 blocks, 0.125 blocks/m): streams at spacings
1 502, 751, 375, 187, 93, 46 blocks; land nodes on the whole planet ~17k, 67k, 268k, 1.1M, 4.4M, 18M.

**How far the streams' growth reads** (streams_grow.cpp): `node` reads coarser levels round its own
point (local). `choice` reads its 26 neighbours, but takes one only if *its* choice is real: a chain
down to a coarser channel, unbounded. `area` sums every node upstream: unbounded. `edge` grows the
one below it first: the same chain. Local in practice, not by construction: a region can't be built
from a fixed halo as it stands.

**How smooth each piece is** (exact at every block of a 96² square at the widest river, against
sampled every k and interpolated; worst error, blocks):

| piece | every 4 | every 16 |
|---|---|---|
| smooth surface (amplifier) | 0.09 | 0.11 |
| streams, levels 0–1 (1 502, 751) | 0.19 | 0.24 |
| streams, levels 0–2 | 2.65 | 3.72 |
| streams, all levels | 5.64 | 7.05 |
| gullies (amplifier relief) | 7.20 | 9.43 |
| the whole column | 4.70 | 5.20 |

Smooth fields sample freely; valleys don't, not for being fine but for their creases (a valley's the
min of two surfaces: a kink at its floor, another where two valleys meet).
