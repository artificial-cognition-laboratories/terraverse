# Sprint 149: the far land, made for its distance

Sprints 147 and 148 made the far view keep up by cutting what it asks for and trimming what each column costs. Flying
low at 1 000 b/s it still shows ground one level coarser under the eye 2–7% of the time, on every core there is. A
level-0 tile is 20 ms, an L3 60, and the trimming's done: a far tile reads terragen's full column at each of its 34²
cells, and a column costs the same at every cell width (perf:land, Red Steppe, one thread, 7 Dec):

| cell width (blocks) | first read | again |
|---|---|---|
| 1 (L0) | 18.0 µs | 11.3 µs |
| 8 (L3) | 28.9 µs | 15.0 µs |
| 32 (L5) | 19.7 µs | 12.4 µs |
| 128 (L7) | 12.2 µs | 10.2 µs |

An L3 tile pays for one-block detail it can't show, and an L0 tile works out kilometre-scale climate, the smooth
surface and the coarse stream levels again at each of its 1 156 cells. Of a flight's far work (profile of 7 Dec, 500
and 1 000 b/s): terragen ~41% (streams 15, the gullies' relief 6.5, noise 3.3), plants ~25% (`Forest::choose` 11 of
it), cells to places ~9%, the far view's own ~12%.

**The decision (7 Dec).** The far view doesn't have to evaluate the land as the near world does: it has to look like
it, so you can't tell where they meet. Today you can: by size and colour at the boundary. Floats are fine out there.

**The ceiling.** 1 000 b/s is the extreme case (creative flight, low). ~100 m/s is a realistic top speed on an
Earth-sized planet.

**Goal:** a far tile at any level in a few milliseconds, 1 000 b/s low on two workers with no coarser ground under the
eye, and near and far that can't be told apart where they meet.

## The rule

**A far tile is surveyed, not sampled.** It asks terragen for its land as a grid at its own cell width: what changes
slowly (climate, biome, the smooth surface, hardness, lakes, the warp) worked out on a coarse lattice once a tile and
interpolated; what changes fast (the gullies, noise, craters, streams) only in the bands at least a cell wide. The
same stages, organised by scale; one land, read two ways.

## Measures

- **TestFarPass** (already the game's path: boxes, only plants meshed). `FAR_PASS_THREADS` to run it on two
  workers. Per level, a tile's build p50/p95; work per second of flight.
- **TestFarCost** (`FAR_COST=1`): what a tile costs to make, the same land tiles under the flight's path at each
  level, one thread, timed by its CPU clock so the machine's other work doesn't move it (the flight's wall-clock zones
  vary by a third run to run). Each tile's first build (its region's caches filling, as a flight meets it), a build
  again, a sketch; `FAR_COST_FIRST` the first alone (to profile), `FAR_COST_SKETCHED` sketched first; terragen's own
  stages over the run.
- **A survey's closeness by level** in terragen's own tools, no engine: `tools/survey_probe.cpp`
  (`survey_probe <code> [tiles]`, WIDTHS, STRIDES): a tile's 34² cells read at each width against anchors every
  STRIDE cells with the cells between interpolated: the ground's error in blocks, wet and biome wrong. (Its timings
  aren't a tile's: its tiles are scattered, and thrash the caches.)
- **Closeness, near against far**: for many places, a far cell (each level) against the near world's columns under
  it: height (mean and p95 difference, in blocks), water (where one has it and the other doesn't), the top's block,
  and colour (the far top's against the near blocks' palette colours, ΔE). `check:far` becomes this, thresholds
  set by eye in game; its old exact-agreement test (and its crowns failure) goes.
- Each number logged here with what it was taken on.

## Phases

0. **Measure.** The three measures above, and the baseline: today's tiles by level, on two workers, at 500 and
   1 000.
1. **The survey, read where the land changes** (done: `far/land/survey`). A tile's columns read on lines every 8
   cells, each stretch's and rectangle's middle read, finer where that isn't what its ends make it (half a cell),
   filled between (a Coons patch); edges decided along themselves so neighbours agree. Level 0, the near world's
   hand-over, reads every cell; a sketch only its lattice.
2. **A column's cost by scale** (terragen). What a survey still reads is a whole column. The slow fields on a
   lattice a few per tile side, interpolated; bands finer than a cell left out; the width an argument, not
   `World::Coarse`'s thread-locals. The streams first: their carve is a quarter of a cold tile.
3. **Streams as a raster.** A tile's channels gathered once (sprint 141's `gather`), the levels at least a cell
   wide, each segment stamped into the cells its valley reaches: no per-cell nearest search.
4. **Plants as a field, trees as instances.** (Begun: a tile's kinds chosen every 4 cells; trees stamped to level 2,
   merged shapes from level 1; trees on the tile's own ground.) `choose` from a weight table per clump cell (one hash
   and a lookup a spot; the world code bumped). A tile's plants: per cell its cover and the lineages holding it; its trees a list
   (where, which shape, turn, size) drawn instanced from one mesh a shape, as the near plants are (sprint 136);
   farther, the canopy as the field's colour and height on the boxes. `Stands`' visit of every block goes.
5. **The boundary: size and colour.** The far heights through the near ground's smoothing at level 0 (sprint 146's
   phase 4), levels meeting without a step, and the far's colours against the near's textured, lit ground. Measured
   where it can be (closeness), seen in game.
6. **What's left goes.** What nothing reads any more: the 34² column path, `World::Coarse`, sketches, `Stands`'
   visit. The Planetarium on surveys too.

Order: 0, 1, 2 (to see it in game early), 3, 4, 5, 6.

## Targets

- A far tile, any level: p50 under 4 ms, p95 under 10.
- 1 000 b/s low on two workers: no hole, near ground stood in under 1%, the main thread under 1 ms.
- Closeness thresholds as set in phase 0 by eye; the boundary not visible in game.

## Not this sprint

- The near world's own generation at speed (sprint 141's emerge numbers). The far view is the ground at speed.
- Evaluating surveys on the GPU (once they're floats it's open; only if the CPU's still what waits).
- More far workers.

## Log

**7 Dec: the survey, plants on a lattice, cheaper stamping, lattice sketches.** Red Steppe
(`TF27.Z3E3cTNyZnc.BAKAqoCAAWZAgICAgICAgICCVQ`), TestFarPass on two workers, 6 s at each speed, three flights against
the baseline's one (runs vary by a third; the machine was busy throughout):

| | baseline | now |
|---|---|---|
| 1 000 b/s: near ground stood in, mean after the first second | 26.2% | 9.8% |
| 1 000 b/s: worst second | 73% | 48% |
| 500 b/s: stood in | 1.2% | 1.5% |
| build p50 L0 / L1 / L2 / L3 (ms) | 18 / 20 / 28 / 48 | 19 / 9.5 / 18 / 16 |
| sketch p50 (ms) | 5.2 | 4.1 |
| main thread's update, mean (ms) | 0.46 | 0.54 |
| holes | 0 | 0 |

- **The survey** (`far/land/survey`): reads 29–52% of a fine tile's cells (L1–L3) on rough Red Steppe, 16–25% of a
  coarse one's. On the test planet (8 192 blocks round, the steepest) an L1 tile's cells are a quarter of a cell off
  their columns on average, under one at p90; the worst, a step missed between reads, 5 cells. TestFarSurvey holds
  its rules (smooth land sparse and true, cliffs and shores read where they are, land's end, neighbours alike).
  Where land ends in a coarse tile (most L7–L10 tiles straddle a seam) only the land's runs are read: reading every
  cell there was 150–350 reads a tile, the forehand's L7 tiles 15 s of a flight's work, now 10.
- **Level 0 reads every cell.** Surveyed, one filled cell in ten stood a block off, and `check:far`'s trunks (the
  world's own, at the hand-over) fell to 96.5%: a trunk's wood no longer a block over the far cell's ground. Level 0 is
  built only where the eye's slow, so it costs the flight nothing; back to 99.7–100%.
- **Plants:** a tile's kinds (undergrowth's, the canopy's tree) chosen every 4 cells and taken by the cells between,
  at every level: per surveyed column they were half a tile. Trees stamped to level 2 (L3's every block visited
  for its trees was over half its 40 ms); merged reference shapes from level 1 (each tree there grew its own shape,
  two thirds of its first making); trees stand on, and turn downhill by, the tile's own columns (each read its own:
  40% of a fine tile's trees).
- **Sketches only on their lattice.** As dear as half their tile, they stood in no sooner: lattice-only, 10× cheaper
  in TestFar. Without sketches at all, 1 000 b/s stood in 84%: the stand-in that arrives first is what's seen. A
  sketch in flight is still ~4 ms because it's what meets new ground first: it pays for the region's caches.
- **Where a cold tile goes** (TestFarCost, sketched first, one thread): terragen 69%, the streams most of it (the
  carve 25% of everything, at 2.6 calls a column: the read, the coarse lattice's nodes, the branches grown; gathering
  a cell's runs and growing branches the first time another 20%). The far view's own: plants' shapes grown, `choose`.
- `check:far`: ground and water 100%, trunks 99.7–100% in every world with trees. One world's crowns fail (averaged
  7 578 columns, stamped 6 188: more than the 20% allowed); neither side changed this sprint (the average's crown
  model and level 0's stamped trees), so it's taken to be the failure phase 0 named.

**Closed 7 Dec**, seen clean in game. Phases 2–6 carry on in sprint 150 (`sprint-150-streams-at-scale.md`).

**Where that leaves the targets.** Tiles are 1.5–3× cheaper, still 4× from 4 ms; 1 000 b/s is a third of the way
to under 1%. What's left is terragen's per-column cost, the streams first (phase 2), and plants (phase 4).
