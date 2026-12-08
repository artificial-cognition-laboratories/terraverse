# Sprint 150: the streams at scale

Sprint 149 surveyed a far tile instead of reading every column, chose its plants on a lattice and sketched only its
lattice: flying low at 1 000 b/s on two workers, near ground stood in 26% → 9.8%, an L3 tile 48 → 16 ms. Still 4×
from a tile in 4 ms, and what's left is terragen's. A tile sketched first, as a flight meets new ground (TestFarCost,
Red Steppe, one thread, 7 Dec):

| where it goes | share of a cold tile |
|---|---|
| streams: branches grown the first time (their points carved, the runs round a cell gathered, the index) | ~43% |
| streams: the reads' own carve | ~10% |
| the rest of terragen (the ground put together, the smooth surface, finding a place's triangle) | ~16% |
| the far view's own (plants' kinds and shapes, painting cells) | ~31% |

Of the stream carve's 400 000 calls, 314 000 are a branch being grown: each of an edge's 7 inner points carved
exactly through every coarser level (~43 branches visited each) to find the land its bed can't rise over. A flight
always meets new ground, so it always pays them; and the near world grows the same branches as it generates.

**Goal:** the same as 149's: a far tile in a few milliseconds, cold; 1 000 b/s low on two workers with no coarser
ground under the eye. And the near world's own generation cheaper by what the streams save.

## The rule

**A stream is grown at the scale it's seen.** What a branch needs of the land under it (the land the coarser levels
left, so its bed never climbs over it) is the coarse levels' lattice, as a column's read already takes it (sprint
141, phase 6), not each point cut exactly. Its line stays exact where water's drawn. Generation changes, so the
world code's version goes up and the goldens move with it, once, deliberately.

## Measures

- **TestFarCost** (149): cold (`FAR_COST_FIRST`, `FAR_COST_SKETCHED`) and warm, by level, with terragen's stages.
- **The carve split by who asks**: a read, a coarse lattice node, a branch grown, as their own stages (perf:gen and
  TestFarCost show them).
- **perf:gen and perf:land**: the near world's generation, cold and warm, before and after.
- **TestFarPass** on two workers, three flights a side (runs vary by a third).
- **The land's look**: `bun check:land`, and the render tool's relief and rivers before and after the version bump,
  side by side: valleys where they were, rivers joined.

## Phases

0. **Measure.** The carve's stages split; the baseline of all of the above.
1. **Branches grown cheaper.** An edge's points: the land under them from the coarse levels' lattice (and only the
   levels between it and the edge's own exactly); the level-0 runs round a cell gathered without growing each
   neighbour's whole run where only its box is needed. Version bump, goldens re-pinned, check:land.
2. **A tile's reads gather once.** The branches near a tile at each level found once for its box (sprint 141's
   `gather`, a tile wide), each read visiting only those; a branch's segments boxed in runs so its nearest point
   skips most. No generation change: the same land, byte for byte (check:terragen).
3. **A column's slow fields once a tile.** Finding a place's grid triangle is ~40 calls a column, the smooth surface
   7: what doesn't change across a tile (its triangles, their fields) worked out once for its survey.
4. **Plants as a field, trees as instances** (149's phase 4, carried): `choose` from a weight table per clump cell;
   trees a list drawn instanced; `Stands`' visit of every block goes.
5. **The boundary** (149's phase 5): the far heights through the near ground's smoothing at level 0, levels meeting
   without a step, the far's colours against the near's lit ground. Seen in game.
6. **What's left goes** (149's phase 6): `World::Coarse`'s thread-locals, the paths nothing reads.

Order (decided 7 Dec): 0, then what leaves the land byte for byte the same (2, 3, and any exact pruning of the
carve), then every change to the land at once (1, and 4's `choose` table) under one bump, TF27 → TF28, near the
sprint's end; then 5, 6. A TF27 world doesn't open on the new build, so it's bumped once, not per change.

## Targets

- A far tile, any level, cold: p50 under 4 ms, p95 under 10.
- 1 000 b/s low on two workers: no hole, near ground stood in under 1%, the main thread under 1 ms.
- The near world's generation (perf:gen) no slower, the streams' share of it smaller.

## Not this sprint

- More far workers; the survey on the GPU.
- New stream behaviour: the same valleys and rivers, cheaper.

## Log

**7 Dec: phase 0, and what the flight waits on isn't what the plan said.** Red Steppe, as sprint 149's.

- The carve's stages split by who asks (`streams carve`: a column's read; `streams lattice`: a coarse node's;
  `streams under`: a branch's point as it's grown). Cold, sketched first (TestFarCost): under 1.31 s, grow 0.78,
  rings 0.67, carve 0.36, index 0.16, lattice 0.13 of terragen's 5.1 s, the whole run's 7.2. Spacings 1 502 blocks
  (level 0) halving to 46; under's calls spread evenly over the branch levels. perf:land (one thread): a column read
  the first time 23 µs at width 1, 37 at 8, 18 at 64; again 14, 21, 13.
- **But in flight the workers wait on sketches and warm builds, not cold growth.** A warm sketch was 4 ms at every
  level, the same as a cold one at L0–L2: its 185 reads (16% of its tile's cells) at ~20 µs. At 1 000 b/s, sketches
  were 16 of the flight's 24 worker-seconds; builds L1–L4 10–17 ms, read-bound (300–650 reads); level 0 every cell,
  20 ms. Cold growth only shows from L3 up (first p50 11–36 ms).
- **Sketches read only where their lines cross** (`survey::Ask::Reading::Crossings`, 49 reads; the lattice reading
  gone). What a sketch is seen for is its level's grain: read every 4 cells its land was already a coarser tile's. Warm
  sketch 4 → 2 ms; over four flights each (the machine busy, runs vary by half): 1 000 b/s stood in 13.9% → 9.8%
  (5.8, 5.8, 11.8, 15.6 against 12.4, 12.5, 12.2, 18.4), 500 b/s 0.89% → 0.63% (every run better). A build after a
  crossings sketch pays for more of its region's streams than one after a lattice sketch did (L7 5 → 10 ms): moved,
  not added (the whole run 11.2 → 9.7 s).
- The year's insolation: its 16 declinations worked out once a tilt, the latitude's sine once (`space/system/sun`),
  the same to the bit (goldens, check:terragen 43/43).
- Tried and dropped, each measured: skipping branches that can't cut (a lower bound on the valley at their box: 0.8%,
  within noise) and segments that can't be nearer (8% *slower*), both exact; the coarse lattice only for reads under
  2 blocks (L2–L3 no faster); a build taking its sketch's reads (15–50% off builds in TestFarCost, but at 1 000 b/s a
  sketched tile's build comes hundreds of sketches later, past any keeping, and never fired in flight); `choose`'s
  draw run soonest-first, stopping where none could win (exact over 200 000 calls, 1.8% slower: with RARE 0 and the
  region to the 18th, the bound never bites).
- Measures: TestFarCost `FAR_COST_LEVEL`, `FAR_COST_AGAIN` (one level; each tile again n times, to profile warm).
  For an A/B, `perf stat -e cycles:u` over TestFarCost (two runs within 0.7%), not its CPU-time numbers (a fifth).

**Where the flight's work goes now** (one flight, 500 then 1 000 b/s, two workers): sketches 3 195 × 2.5 ms = 10.8 s,
level-0 builds 458 × 20 ms = 11 s (every cell read: the hand-over), L1–L3 builds 6.6 s. So, in order:
1. A column's warm read (~20 µs): every bucket above is reads. Phase 3 (a tile's slow fields once), and the streams'
   read (a third of a read).
2. Level 0: read every cell for the hand-over; surveyed, a tenth of its cells stood a block off (sprint 149).
3. Plants: `choose` is a tenth of all the far work, in sketches' kinds and builds' trees; L2 builds' stamping 9 of
   their 17 ms (the trees: cover, `choose`, the merged shape; the visit of every block 3).
Cold growth (phase 1, the batched bump) matters from L3 up.

