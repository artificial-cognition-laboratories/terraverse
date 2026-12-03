# Sprint 141: land by region

The goal is land that loads as fast as a player can fly over it, with headroom for the generation
still to come. It must stay deterministic on every machine, and threads must never wait on each other.

Today a mapchunk's land is read one column at a time. Each column searches a shared, lazily filled
cache behind mutexes. 8 threads make 13 chunks a second on an i7-9700K, and each column costs twice
the thread time it does alone. The design and the measurements behind it are in
`terragen-restructure.md`.

**The design.** Land is made coarse to fine, each layer built from the one above:

```
made with the world   the grid, rivers' runs, stream levels 0–3, the per-cell halves of Amplifier and Streams
region, on demand     stream levels 4+ (grown with a bounded halo), a coarse raster of the smooth fields,
                      each tile's channel segments. Built by one thread and never changed after
chunk, far tile       smooth fields interpolated, valleys exact from the tile's segments, then gullies,
                      detail, strata and soil
```

**Rules for the whole sprint**
- Every phase ends measured: `bun perf:land` and the in-game probe (phase 1), against the row before.
- Determinism holds throughout: goldens, `check:terragen`, unit tests.
- The world code is bumped once, in phase 3, where the terrain changes on purpose. Every other
  phase leaves the output as it was, or within a stated tolerance where the change is meant (5, 6, 7).
- Old worlds aren't kept (still in development).
- The far view needs to be close, not exact: nothing you'd notice where near meets far.

## Phase 0: restructure and measure terragen (done, 2 Dec)

- terragen in layers: `base/ spec/ planet/ land/ out/`. The system model went to `library/space/system`
  and fixed point to `library/fixed`. The build checks base, spec and planet.
- Stage timers (`base/stages`) and `bun perf:land`: every width, first read and again, all cores and one.
- Baseline (`perf:land`, the 2 Dec crash dump's world, i7-9700K): width 1 at 94 µs a column and
  13 chunks/s cold; streams carve 54%, smooth 19%, streams grow 10%.

## Phase 1: measure the whole path

Before the generator is rebuilt, know what the player waits on from the moment a block is needed
until it's on screen.

- An engine probe: fly a fixed path at 50, 500 and 5000 blocks/s and log each mapblock as needed →
  queued → generated → sent → meshed. Report the time to each step, the order blocks arrived in
  against nearest-first, and the holes in view. Saved to `.output/perf/` like perf:land.
- perf:land also run on a second machine (the brother's).
- From the crash dump: each far `Tiles` registers "coarse planet" under the home code, so about 40
  open steps garble the log. Give each body's tiles its own step, and log a total, not a list.

**The server's half, measured 2 Dec** (`bun perf:flight`, the flight probe `tests/probe/flight.cpp`;
lines to `.output/perf/flight.txt`; run with `TMPDIR` under `.output`, the world outgrows /tmp's quota).
The crash dump's world at TF27, a player flying east for 20 s asking the 9 × 9 × 4 map blocks round
them, nearest first, through emerge's queue limits:

| speed (blocks/s) | made a second | wait p50 / p90 / max | under the player missing | asks refused |
|---|---|---|---|---|
| 50 | 205 | 0.07 / 0.66 / 1.1 s | 5% of steps | 0 |
| 500 | 125 | 1.2 / 10.9 / 15 s | 100% | 203 of 204 steps |
| 5 000 | 52 | 8.2 / 8.7 / 9.3 s | 100% | every step |

What it says:
- **Generation is the wall.** 500 blocks/s needs ~1 100 blocks a second (a front 9 wide and 4 high
  every 16 blocks); emerge makes 125. A factor of nine, as perf:land's 13 chunks/s said.
- **It gets slower the faster you go**: 205 → 125 → 52 blocks a second. Everything's cold: each
  new place grows its streams from nothing. The regions (phase 5) are for exactly this.
- **The queue never forgets**: once full, it's full of blocks the player has flown past, and every
  new ask is refused. Nothing ahead gets made until they're done (phase 8: drop what's behind,
  ask what's ahead).

Not yet measured: sending and meshing (a client: the headless body, `--body`).

**Done when:** we know the share of the wait that's generation, and what's wrong with the order.
That reorders phase 8 if it needs to.

## Phase 2: the region test (done, 2 Dec)

`terragen/tools/regiontest.cpp`, on the 2 Dec crash dump's world (one thread, i7-9700K). `Streams`
gained `gather` (the branches near a place, by level) and `readFrom` (a read from lists handed to
it, the same maths): every column of the chunk comes out the same both ways (0 of 6 400 differ).

| region | built (all levels, cold) | branches | memory | levels 4 / 5 start past its edge |
|---|---|---|---|---|
| 512² | 0.46 s (1.8 µs a column of it) | 329 | 0.2 MB | 205 / 58 blocks |
| 1024² | 0.70 s (0.7 µs) | 798 | 0.4 MB | 129 / 42 |
| 2048² | 1.39 s (0.3 µs) | 2 249 | 1.2 MB | 87 / 0 |

The chunk's streams, a column, warm: kept (today's read) 13.5 µs; handed (its 16² tile's list,
56 branches: 11 5 9 6 11 12 by level) 9.2 µs; without levels 0–1 (read from the raster instead,
where they're within 0.24 blocks) 5.2 µs; without 0–2, 3.8 µs. Level 0 alone is a third of it (a
drawn river has 8 points a meander loop).

What it says:
- **The search was the contention, not the maths.** Warm on one thread, lists save only 30%. But
  perf:land's carve was 51 µs a column on 8 threads cold, against 9 here: ~40 µs of it was locks,
  duplicate growth and the cache thrashing. Lists take all of that away.
- **What's left is the nearest-point scan**: ~56 branches a column. Levels 0–1 go to the raster
  (their water still exact, from the few branches within a channel's reach); levels 2+ want
  segments, not whole branches, binned to the tile.
- **The halo is small**: levels 4–5 start at most ~200 blocks past a region's edge (2–3 of their
  spacings). Levels 0–3 are made with the world, so their reach doesn't matter.
- An early out (a branch whose lowest bed isn't under the land so far) saves nothing: valleys cut, so
  nearly every bed is. Kept: it's exact and costs nothing.

**Chosen:** regions of 1 024 blocks. Each region owns the branches whose node lies in it, and a column
reads its region and the eight around it (no halo built twice; the bounded rules, phase 3, keep
the growth within the neighbours). Levels 0–1 come from the raster, levels 2+ from the tile's segments.
Expected column: carve ~5 µs, smooth <1, growth ~1 (amortised, no duplicates), the rest ~12: under
the 25 µs target, with nothing shared to fight over.

### The plan as it was

A throwaway that tests the design before anything is built on it.

- Build one region's stream levels 4–5 in one go (one thread, no cache, no locks), and its channel
  segments binned into 16² tiles. Read 6 400 columns from it with the same carve maths.
- Time it against today's 94 µs a column and check the result against the current code: the same
  land, levels 4–5 bounded by the region's halo.
- Try regions of 512, 1 024 and 2 048 blocks: build time, memory, the halo each needs.

**Done when:** the carve's real cost is measured, and the region size and halo are chosen.

## Phase 3: bounded rules (TF27, done 2 Dec)

The stream growth can't be built a region at a time while its reach is unbounded. Make the bound part
of the rules.

- `choice`: a node drains to a lower neighbour or a coarser channel. It doesn't need the neighbour's
  own choice (the chain goes). A pit drains to the nearest coarser channel.
- Every node drains within its coarser parent's neighbourhood, so a level's tree fits between the
  coarser channels.
- `area`: what drains through a node is summed within that neighbourhood, so it's bounded.
- Bump to TF27, pin new goldens, update `check:terragen`. Compare the land by eye against TF26 at the
  same seed in the planet viewer and in game: valleys in the same places, nothing visibly worse.

**Done when:** each stage's reach is a constant in code, and TF27 looks as good as TF26.

**Done 2 Dec.** In `land/streams/streams_grow.cpp`:
- `choice` takes a neighbour only if *its* `Look::Here` choice (any way out, its own neighbours
  only) is real: one step ahead, never the chain.
- `area` gathers `AREA_REACH` (6) nodes up. At 3 every stream ran dry (the ranges test); 6 and 12
  are wet alike.
- `edge` grows nothing downstream: its foot, the water's way there and its width are read off the
  node it drains to, and every bed starts at `bedAt`: the old chain's result in closed form (the
  nearest coarser channel's bed, rising at the level's channel slope, under the land and the grid's
  top). Starting a valley's depth under the node's land dried every stream; starting at the land
  shallowed every valley.
- So a level's reads reach ~8 of its nodes and the coarser levels round them: ~750 blocks at level
  4, ~370 at 5. A 1 024 region and its eight neighbours hold it.

Against TF26 at the same place (a 512-block square of hills with streams of every level):
95% of columns within 3 blocks, 0.8% more than 16, the most 52; valleys 1.3 blocks shallower on
average, in the same places. Cost unchanged (perf:land width 1: 95.5 µs on 8 threads, 48.9 on one).
TF27 everywhere a code's spelled (TF26 refused as older), and the determinism golden unskipped
(skipped since sprint 116) and pinned: 3739615867. terragen's full tier and `check:terragen` green.
Not yet: seen in game and the planet viewer.

## Phase 4: what's made with the world (measured 2 Dec: only level 0 fits)

Tried first: every node of levels 1–3 grown whole when the world's made, in parallel, filed in an
index read with no lock. On the 314k-round world (spacings 751/375/187/93/46) that cost 1.1 s for
level 1 (55k branches), 6.4 s for level 2 (220k) and 28 s for level 3 (889k): about 140 µs of
thread time a branch, four times as many each level finer. The crash dump's world is 628k round,
four times the area: level 1 alone would be ~2.8 s, levels 1–3 over two minutes, and kept on disk
hundreds of MB. Taken back out. **What's made with the world stays level 0** (the grid's runs, per
cell); every level from 1 on is built by region (phase 5), each level's regions sized by its spacing
so each holds about the same number of nodes.

What the profile found, kept (bit-identical: the golden held, all 13 terragen tests pass):
- `nearest()`: the 128-bit divide only where a point projects inside a segment, and in 64 bits where
  it fits (half the time was `__divti3`).
- One search for the nearest coarser channel (`joinOf`), shared by `choice`, `bedAt` and `edge` (it
  ran three times a node), skipping any branch whose box is no nearer than the best so far.
- perf:land width 1 on the crash dump's world: **70.6 µs a column on 8 threads, 36.7 on one** (was
  95.5 and 48.9): 17.1 chunks/s cold (was 13). Warm: 44.2 and 31.7.

Still to do here, carried into phase 5: on 8 threads carve costs 33.7 µs a column against 12.5 on
one: the index's shard mutex and its `shared_ptr` counts, shared by every thread (2.8M lookups a
square). Regions read with no lock are the fix. The `Amplifier`/`Streams` split by when they run
goes with phase 6's leaves, where the per-place halves are rewritten anyway.

## Phase 5: regions (done 2 Dec, the index half)

Built: a level's index of which branches pass each cube is a `Region` of 2³ index blocks (8 cubes a
side: ~370 blocks at the finest level, ~6 000 at level 1), built whole by the first thread to ask and
never changed after (`land/streams/streams_regions.cpp`). Others asking wait on its future, and while
they wait they grow its branches from elsewhere in its list, so a cold region isn't one thread's
work. A level keeps 128, the least recently asked for dropped first; each thread reads through its
own last 8 of each level, so a read takes no lock and touches no shared count. Filed exactly as the
old blocks were (each block: the branches whose nodes are within 2 cubes of it), so the land is
bit-identical: the golden holds.

- Found on the way: `choice()` held raw pointers to coarser branches across reads that could drop
  their region (a use after free, only under threads; a 2-cube region happened to show it). It now
  tests every way for crossings first. New slow test `RegionsAnyThreadAnyOrder`: a 628k world's
  patches read on one thread in order and eight in reverse, the same; also passes with the budget
  cut to 4 regions a level.
- Tried: 16-cube regions with no help: warm fine, cold 119 µs (eight threads waited on one builder).
- perf:land width 1, crash dump's world, 8 threads (machine under load, ±10%): **cold 49.5 µs a
  column, 23.4 chunks/s** (phase 4: 70.6, 17.1; sprint start 95.5, 13); warm 34.5 (44.2), and 8
  threads now cost ~1.3× one thread's time (was 2×).
- Not done here: memory reported with `trace::owned` (terragen can't include it: the engine side
  should ask the world); the smooth-field raster and tile lists go with phase 6, which reads them.
- `check:terragen` not run: the engine doesn't link (another session's `handleCommand_Upright`).

## Phase 6: columns from regions (in progress; target lowered to 5 µs)

- `ground()` reads its region: smooth fields interpolated, valleys and channels exact from its tile's
  segments (flat arrays, no `std::function`, no per-point search), then gullies, detail, strata, soil.
- The width a place is read at becomes an argument of the read, not `World::Coarse`'s thread-locals.
- `ground()` splits (water, banks, the rivers' lines, putting it together). `land/detail.h`
  dissolves into the stage that reads each constant. land/'s stages become leaves with `Opts`.
- Target: width 1 at ≤ 25 µs a column of thread time, and 8 threads ≥ 7× one.

**Done when:** perf:land hits the target and `check:terragen` and the goldens hold.

### Done so far (2 Dec)

- The amplifier's field (`land/relief/amplify_field.cpp`): the grid's smooth surface, steepness and
  slope on a lattice 16 blocks apart on the cube round the sphere, each node exact, kept by the
  thread that read it, a column interpolating four. Within 0.04 of a block of the kernel (mean
  0.008). Six kernel reads a column became four cached nodes: smooth 11 → 2.6 µs.
- The gullies' waves off a table (1 024 entries made by the same CORDIC) instead of CORDIC each.
- `near()` keeps each level's last cube's list on the thread (every column in a cube asks the same),
  holding its regions: carve 9.8 → 4.6 µs warm.
- Golden re-pinned (1115076674); all 15 terragen tests pass.
- Tried and taken out: carve's lists cut to 16-block tiles (no gain: what's left is `nearest()` on
  branches that really are near).
- perf:land width 1, crash dump's world (machine loaded, ±10%): warm 17.5 µs a column on one thread,
  19 on 8 (60 chunks/s); cold on one thread 22 µs.

### What's left of the 5 µs (warm, one thread)

carve 4.6, ground 3.9 (the rivers' lines, banks), relief 2.6 (27 lattice points an octave), terrain
1.6, strata 1.0, soil 1.0, surface 0.9, spot 0.8, landforms 0.4. Getting there means changing what a
column computes, not trimming it: the coarse levels' valleys read off a raster as the field is, the
finest exact; relief's octaves fewer points; a column's grid spot and climate shared by its tile.

## Phase 7: the far view on levels

- Far tiles read the made levels and the regions' rasters at their width, and never grow levels 4+
  past where they show. The "coarse planet" of the dump (70–90 s) goes.
- `check:far` measures how close near and far are (height difference at the seam, how many rivers
  both have), not exact agreement. Thresholds set by eye in game.
- Optional: build distant tiles on the GPU, if perf says the CPU is still what far waits on.

**Done when:** the whole planet's far view is there in seconds, and near against far looks right in game.

### Done so far (2 Dec)

- Far reads cost more per cell than near ones (width 4096: 942 µs fresh, 145 again; 64: 62), and
  the lattices made it worse: a far cell lands in a fresh lattice cell each time, four exact nodes
  for one read. Now a read wider than a lattice's step reads exactly (the field, the warp, the
  coarse valleys), and wider than the coarsest gully reads no slope and no gullies.
- perf:land, crash dump's world, 8 threads: width 4096 **8 µs a cell** (was 145–942), 512: 15 (48–81),
  64: 19–24 (62–65). Golden re-pinned (2092099773), all terragen tests pass.
- Not run: check:far and the coarse planet's time in game: the engine doesn't link (another
  session's packet handlers mid-move).

## Batch-built passes (phase 7's follow-on: fresh land on many threads)

- The shared memo (64 locked shards a level of nodes, choices, areas, heads) is gone. A level's work
  is passes, each built a tile of TILE³ cubes (2) at once into a flat array by one thread and never
  changed: nodes, where each drains (any way out, then ahead), the water through each, the edges.
  A pass reads only earlier passes and coarser levels, so no builder waits on its own pass
  (`streams_tiles.cpp`). Lookups go through the thread's own direct-mapped tiles, no lock.
- A region's builder, and anyone waiting on it, first builds the region's edge tiles no one has
  begun, each from its own place in the list: threads split a region, never duplicating work.
- Tried: 4³ tiles (cold 117 µs on 8 threads: a coarse level's tile is kilometres, everyone waits
  on it), and each tile preparing its inputs' tiles ahead (overbuilt: one thread cold 57 µs).
- Golden back to 1111357679 at any tile size, thread and order: the old memo's 2092099773 was its
  first asker's read leaking in.
- perf:land width 1, crash dump's world: cold, 8 threads **37 µs, 192–199k columns/s, 30 chunks/s**
  (phase 5: 49.5, 23.4); one thread 24 µs. Warm 16.5 on 8, 14.9 on one. Same branches grown on 8
  threads as on one (41 416): what's left of the gap is waiting on coarser levels' regions.

## Phase 8: the engine's half

From what phase 1 found. Expected:
- Blocks sent and generated in the order the player sees them: ahead first, along the way they're
  going, near before far.
- Emerge threads and queue limits set for the new cost, and the pager's lead matched to it.
- The probe from phase 1 as a check: a fixed flight with no holes in view at 1 km/s.

**Done when:** flying at 1 km/s over the crash dump's world leaves nothing missing in view, on this
machine and the brother's.

### Done so far (2 Dec)

- Emerge's queue is ranked by where the players are going (`server/world/load/focus.h`, a leaf
  emerge holds): the server tells it each send step every player's place and velocity, and a thread
  takes the queued block nearest a player's way 1.5 s ahead, from any thread's queue (one ranking,
  so none idles while another has a backlog; a new block wakes them all). A block a player asked for
  that's out of every player's reach (what's sent them, and two blocks) and hasn't been asked for in a
  second is let go (EMERGE_CANCELLED); asked again, it comes back. Forced asks, and anything asked
  by no player (spawn, rules, mods, probes), are never dropped. With no players, the queue's order is
  as it was.
- A block already queued is asked for again whatever the limits (it was refused when the queue was
  full: the server's re-asks failed exactly when they mattered).
- The flight probe asks as the server does: the box round the player and a cone ahead to the
  generate distance, as a peer, telling emerge where it's going; counts drops, and the block ahead.
- perf:flight, crash dump's world (wait p50 / p90):

  | speed | before (tiles, old queue) | now |
  |---|---|---|
  | 500 | 0.89 / 1.51 s | 0.08 / 0.35 s |
  | 5 000 | 3.65 / 6.41 s | 0.07 / 0.24 s |

- What's left is throughput: emerge makes ~65 chunks (2³ blocks) a second, ~52 ms a chunk a thread,
  every thread busy; 500 blocks/s needs ~3× that for a cone ahead. Where a chunk goes: trees 30%
  (`flora::grown`, `voxels`, `cut`, leaves), the atlas 12%, relief and noise 11%, streams 8%.
- Fixed on the way: `check:atlas-land` (red since trees stood in wood; CI doesn't run test:checks):
  a rise under anything walkable is let go after planting, not only at a tree's own foot in its own
  chunk (a wide trunk, a tree reaching in from the next chunk, a cactus).
- `check:far`'s one red is the canopy average (7 578 crowns' columns against 6 188, 20% allowed),
  as before this phase.

### Throughput (3 Dec)

perf:flight now reports emerge's chunks generated a second (`EmergeManager::completed`), the honest
rate (the probe's own "made" is capped by the peer's queue limit). Where a chunk's time went (call
graph, emerge threads): planting 42% (growing trees 26%), terrain 34% (the atlas's per-node
`exists` 16–17%, terragen's columns 16.5%), light 10%.

| | 500 blocks/s | 5 000 blocks/s |
|---|---|---|
| start (tiles, ordered queue) | 111 chunks/s | 142 |
| a tree grown once (the rest wait: 80% were grown again by another thread; saves CPU, not rate) | 111 | 142 |
| `Atlas::exists` keeps its column's clearance (`TestAtlas.testExistsAlongColumns`) | 132–139 | 166–195 |
| the generator grows only a tree's graph and wood, never its voxels (`flora::Parts::Wood`) | 170 | 212 |

Next by the profile: `cut` (a tree's wood rasterized per chunk, 7%), lighting (~10%), terragen's
noise and river lines (~8%), the trees' graphs.

## Phase 9: headroom

- SIMD over a tile's columns where perf shows it pays (carve, gullies, noise).
- What's left in perf:land's top stages, until none is worth a day.
- Docs: AGENTS.md's terragen row, `perf:land` in the checks, this file's "Built".

## Not this sprint

Generation that's still to come (it builds on the regions), the GPU for the land itself (it would
need deterministic integer shaders plus a CPU path for servers), and changes to what the land looks
like beyond what TF27 needs.
