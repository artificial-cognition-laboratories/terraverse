# Sprint 147: far tiles, fast

Sprint 146 put the far land on the GPU: a tile is a heightmap and its boxes stand in the shader, so drawing it is
cheap. Making a tile isn't. Flying low, the far view wants tiles faster than its workers make them, and what isn't
made yet shows as stand-ins: coarse slabs and walls, sometimes two levels fighting over one place, sometimes nothing
but the backdrop. The trace of 6 Dec (`perf-1796578715`, 20 s flying low) has it:

| A tile's build | p50 | p95 | max |
|---|---|---|---|
| all of it | 97 ms | 307 ms | 923 ms |
| columns (terragen, its cells and margin) | 56 ms | 150 ms | 422 ms |
| stands (each tree stood, levels 0–3) | 32 ms | 204 ms | 834 ms |
| shape grown (a species' shape) | 5 ms | 36 ms | 283 ms |
| plants' mesh | 2 ms | 12 ms | 119 ms |
| relief, corners, pack, upload | < 1 ms | 2–3 ms | |

By level: L3 (the coarsest stood) 199 ms p50, 923 max; L2 87; L4 68. 629 built in 20 s: 81 s of work on 4–5
workers, every one of them full. On the main thread the far view is ~3 ms a frame (update 1.6, render 1.6), with
spikes to 25 ms (`Far view: want`, `choose`).

**Goal:** the far view cheap enough to forget. A tile built in a few milliseconds (p95 under 10 ms, nothing over
50), the main thread's share well under a millisecond a frame, and flying low at speed with no stand-in near the eye.

## Measures

- **TestFarPass** (`FAR_PASS=1`, low and fast): stand-ins near the eye, tiles wanted, update ms, each second. The
  baseline first, rerun after every phase.
- **A tile's stages** as the trace has them (the `Far tile:` zones), from the debugger's Performance report, flown in
  game; and from the test's own run (it builds through the same workers).
- **`bun perf:land`** for columns, **`bun perf:flora`** for shapes.
- Every number logged here with the commit it was taken at.

## The heading (decided 6 Dec)

What a far tile costs is columns: one world-model column a cell (34² a tile, every level), each 13–38 µs computed
from nothing (river carving and smoothing most of it). Flying low wants ~100 tiles a second; four workers make ~40.
More workers isn't the way (the machine's full). So: **less work, cheaper work, and the coarse work done before
play.**

- **Cut dead work first:** tiles built for places already passed or never seen; what's ahead and under the eye first.
- **Sample at what shows:** a cell several blocks wide doesn't need the sub-cell smoothing or a river carved exactly,
  nor a column for every cell of a coarse tile. Level 0 (and the seam with the near world) stays exact.
- **Share what the near world already reads:** its client-made land (sprint 145) computes the columns level-0 tiles
  read again.
- **Shift the coarse work upstream:** levels 6 and up made when the world's created and kept with it (at radius 50k:
  ~7.6k tiles, ~18 MB, ~35 s on 8 cores, worked from today's 30 ms a tile); and, if they measure as cheap, the river
  regions, so no column pays a region's first read (~2× a column today).
- **Default world radius 50k** (from 100k): a quarter of the surface, so the precompute fits creation. Codes keep
  their meaning (the code stores its size); only what a new world starts at changes (`NEW_WORLD_SIZE`).

## Phases

1. **Baseline.** Done (log). Every later phase reruns it (TestFarPass over Red Steppe, low, 90 and 200 m/s, cold).
2. **Dead work and priority.** Count it first: tiles built and never drawn, built and let go within a second, wanted
   behind the eye. Then the order: under and ahead of the eye (its heading and speed) before the sides and behind,
   cancelled once passed; nothing queued that won't be drawn by the time it's built. Measure: wanted at 200 m/s
   stays bounded, near stand-ins none.
3. **Sample at what shows.** `World::Coarse` from level 1 or 2 up leaves out what's finer than a cell (smoothing's
   sub-cell samples, a river's exact carving: it shows by its middle, as now). Then fewer columns on coarse tiles:
   a sparser grid, the cells between filled from it, as far as the look holds. Level 0 untouched; check:far, the
   seam test and `bun check:terragen` (the generated world itself must not change).
4. **Stands.** A tile's trees: each tree's voxels counted one by one into a map, at levels where a voxel holds
   hundreds. A species' shape merged per level once, kept, and stamped; shapes grown once.
5. **Share with the near world.** Level-0 tiles read the columns the client's own land maker already made (or the
   two read one cache), so the ring at the seam is read once.
6. **Upstream.** Measure the river regions (how many a world, bytes, time); build them at creation if they fit.
   Levels 6+ made at creation, kept in the world, read before any is built; the cache only for the levels made in
   play. The default radius to 50k. The create-world screen says what it's doing while it does.
7. **Main thread and stand-ins.** `want` / `choose` spikes (to 25 ms): what they walk, redone only when the eye's
   moved a cell. A box's walls and skirts back-face culled; the overlap case that's left found and fixed.

Each phase: its numbers in the log beside the baseline's.

## Targets

A tile p50 a few ms, p95 under 10, nothing over 50 (now 39 / 86 / 557). The main thread's far share under 1 ms a
frame (now ~3, spikes 25). 200 m/s low: wanted bounded, no near stand-in (now 864, 12–17 every frame).

## Not this sprint

- The near world's loading and its meshes (the trace's other hitches: adopt meshes, mesh detail); its own sprint,
  though phase 5 shares its columns.
- The near land showing through far land when the eye's caught up with it: the far view draws first and its depth
  is cleared, so the near world draws over it. Only past the near world's edge, where far land shouldn't be; phase
  2 keeps it there.
- Trees as one model across levels (the tree pass), though phase 4 shares its counting.
- Levels under 6 at creation: too many (L5 alone ~70 MB and minutes at 50k).

## Log
- **Phase 1, baseline (6 Dec, uncommitted on 4317519b6).** TestFarPass now builds as the game does (boxes: the workers
  make reliefs whenever boxes are on, card or not), cold (its own empty tile cache), at the game's sight (2 px on
  900, FAR_PASS_PIXELS / FAR_PASS_SCREEN), over any world code (FAR_PASS_CODE: an empty atlas window, as the client
  lays a big world), and reads each `Far tile` stage a tile at a time from the trace's spans (FARSTAGE lines).
  Over Red Steppe (TF27.Z3E3cTNyZnc…, radius 100 000), 30 m up, 6 s at 90 then 6 s at 200 m/s, 4 workers:
  - wanted: 3 → 105 at 90 m/s; 207 → 864 at 200, never caught up. Near stand-ins: none at 90; 12–17 in every frame
    from 2 s into 200. Update 0.8–2.8 ms mean, 6 ms worst (it grows with what's wanted).
  - a tile: p50 39, p95 86, max 557 ms. Columns p50 30, p95 50, max 327; stands p50 7.5, p95 45, max 292; shape
    grown p95 10, max 153; mesh 1.3; relief 0.3; pack 0.2; cache write 0.5.
  - by level: L0 37, L1 37, L2 45, L3 89 (p95 201), L4 50, L5 49 ms p50. Even a level-0 tile is ~30 ms of columns.
  (The test planet, radius 2608, is ten times cheaper: p50 8 ms. Measure on a game world.)
- **Phase 2, dead work counted (6 Dec).** Held counts tiles built whole and never drawn (`Held::waste`, by level;
  TestFarPass prints it per speed). held.cpp split first (letting go → held_release.cpp). At STANDS 2: 19% of tiles
  built at 200 m/s never drawn (896 of 4555), nearly all L2–L5: the ancestors `order` queues before each tile as
  stand-ins. A coarse tile costs what a fine one does (~35 ms: columns a cell, every level), so a stand-in ancestor
  is a whole tile's work bought to cover a hole for the moment its child is built in.
  - STANDS 1: 9% unseen, 3876 built, near stand-ins worst 21. STANDS 0: 7% (only the roots' sketches, which stand in
    for the planet), 3120 built (−31%), near stand-ins worst 12 (from 20). Set to 0 until coarse tiles are cheap
    (phase 3), then measured again.
  - Wanted still climbs to ~900 at 200 m/s: the dead work wasn't the gap. Throughput is (phases 3–6); the order
    (ahead before behind, cancelled once passed) is next.
- **Phase 2, the order (6 Dec).** Passed tiles were already cancelled: the workers' queue is replaced at every choosing.
  The lean to the heading (a tile's distance × (1 − k · ahead)) measured at 200 m/s, near stand-ins worst / mean
  late in the run: k 0.85 → 19 / 15; 0.6 (was) → 20 / 16; 0.3 → 8 / 6; 0.15 → 10 / 7; 0 → 9 / 5. Leaning ahead
  starved the land beside and just behind the eye, which is still near. Set to 0.3. Wanted still ~900: throughput.
- **Phase 3, the wide lattice (6 Dec).** Read wider than FIELD_STEP (16 blocks), the amplifier's field was exact at
  every column (5 smooth reads over ~96 grid cells each): a spacing-32 column cost more than a spacing-1 one. Now a
  second cached lattice, FIELD_STEP_WIDE = 256 blocks, up to that width; exact past it (each read would make four
  nodes). perf:land, one thread, again: spacing 32 23.1 → 14.5 µs (smooth 9.6 → 2.3), 64 → 14.2, 256 16.3, 1024
  8.3 (unchanged). Width 1 untouched: test:hot terragen, check:terragen green.
  - TestFarPass: columns p50 30 ms, unchanged. The flight's tiles are L0–L3 (cells 1–8 blocks, under 16): the fine
    lattice already. Their column is ~26 µs on a first visit, half of it the streams (carve 7.6, grow 3.7, rings,
    index) and ~13 µs once a region's grown. The levers for L0–L3: the streams' first read (regions grown up front:
    phase 6, measured next), sharing with the near world (L0), and stands at L3 (L3 tile p50 91 ms).
- **Phase 6's question, the river regions (6 Dec).** A scratch probe (scratchpad regions.cpp, against terragen's
  tools build) read the land every 32 blocks over a square on Red Steppe, 8 threads: 100 km² 1.4 s, 400 km² 6.5 s;
  growing the streams ~26 ms of thread time a km² (carving what's grown as much again). At radius 50k (31 400 km²,
  all of it, the sea included, as the probe reads) ~14 min of thread time, ~1.7 min on 8 cores; land only perhaps a
  third. Kept, they're held in a bounded cache (TILES_KEPT) and RSS grew 48 → 69 MB as it evicted: the whole planet's
  would be GBs, so precomputed they'd need a format on disk and reading back, which a column would still pay.
  **Not doing it:** minutes at creation, GBs, a new format, and only the first visit's half of a column saved.
  - The streams report no memory to the debugger (`trace::owned`): an AGENTS.md rule missed. Noted, not this sprint's.
- **The wide lattice broke small planets (6 Dec, found in game).** The main menu's planet (TF27.dGVycmE, radius
  2608, grid cells ~36 blocks apart) threw "Amplifier::smooth: no cell within reach" at every wide read: a 256-block
  lattice coarser than the grid it samples. The step is now at most a quarter of the grid's cells, and none (exact,
  as before) where that's no wider than FIELD_STEP. A scratch sweep (scratchpad wide.cpp: 80 000 places at widths
  32–256 on both planets) has no throw; TestFar, TestFarRelief, TestFarPalette, TestPlanetarium, test:hot terragen
  green. TestFar's order test now follows order::STANDS.
- **Phase 2/5, level 0 under the near world (6 Dec).** The mask (tiles/mask.h) now keeps which map block columns
  of each region the near world has, and answers `covers` for a tile's square; Tiles::Opts::near asks it (View::near),
  and Choice doesn't ask for a level-0 tile the near world has all of (what's held stands in behind it where the
  near world hasn't drawn its ground). TestFarPass stands in for the near world with NEAR (96 blocks round the eye;
  FAR_PASS_NO_NEAR builds every tile) and counts no stand-in over a hole it covers. L0 built 1656 → 1603: little,
  since L0 runs from the cut out to ~390 blocks past it. In game flying ≥100 m/s the near world is 64 blocks
  (movement FLIGHT_TIERS), so the gain is walking (viewing_range 210), not flight.
- **Coarser sampling, measured as voxel_pixels (6 Dec).** Sampling a column per 2×2 cells is building each tile a
  level up, so FAR_PASS_PIXELS stands for it. 200 m/s, wanted late / near stand-ins worst late: 2 px 900 / 8;
  3 px 569 / 6 (worst 12 early); 4 px 393 / 11 (worst 25). Fewer tiles wanted, the near ones no sooner: the land
  beside the eye is level 0 whatever the pixels, and at 200 m/s a level-0 tile (32 blocks) is crossed in 0.16 s while
  one takes ~35 ms to build behind a queue of them. **Not doing it:** the throughput near the eye is a level-0
  tile's cost and its latency, not the count of coarse tiles.
- **Option b, where a column's time goes (6 Dec).** perf:land over a 3.2 km strip at width 1 (40 squares, the way a
  flight reads): 16.4 µs a column first, 15.2 again: the river regions' first build is small over a strip (0.6 µs).
  Timed by part inside a far tile's columns (temporary, removed): the world model's column (atPlace) 16 µs a cell,
  place 0.14, cellOf 0.2, cover 0.3, canopy 1.6, and **undergrowth 11.2 µs**: `Forest::choose` weighing every lineage
  that fits, two noise patches each, at every cell, only to tint the ground.
  - Its kind is now chosen a cell in UNDERGROWTH_BLOCKS (4) each way, the cells between taking it; each keeps its own
    share (its cover's density). Herb and shrub clumps are 8–10 blocks (flora SCALES). Level 2 up, every cell.
  - Undergrowth 11.2 → 3.8 µs a cell. Columns p50 31 → 18.8 ms; a tile p50 39 → 31; L0 35 → 26, L1 35 → 28.
    200 m/s: near stand-ins worst late 8 → 4, wanted late 900 → 822. TestFar green; check:far as before (trunks
    100% / 99.7%; only its old crowns failure, 7578 vs 6188).
- **Phase 4, stands merged (6 Dec).** Timed by part and level (temporary, removed): L3 a tile's stands were visit
  18.8, a spot's column and cover 16.2, standing 10.6, **its trees' voxels counted 44.6 ms**; L2 the voxels 17.9.
  - Stands::MERGED (4): at cells 4 blocks or wider a tree's stamped from a merged shape. Merged per tree, turn and
    rise, each merge served six stamps and merging was 93% of it; per tree alone, each grew its own shape (3 ms).
    Now a lineage's reference shape (grown at an even site, as the canopy's footprintOf) scaled to the tree's height
    in eighths (HEIGHT_STEPS), its leaves by volume and wood by length, merged once per lineage, cell size and
    height; turned and mirrored voxel by voxel as it's stamped; its foot at its voxel's middle (half a voxel off at
    most); colours each tree's own (traitsOf). 493 merges a flight for 400 000 stamps.
  - The voxels: L3 44.6 → 1.0 ms, L2 17.9 → 0.5. A tile by level, p50 / p95 / max: L2 68 / 175 / 428 → 41 / 54 / 86;
    L3 137 / 329 / 632 → 70 / 101 / 144. All tiles 31 / 91 / 553 → 29 / 71 / 513 (the max: the roots' sketches).
    200 m/s: near stand-ins worst 2, in a third of frames late (from 4 in every one); wanted late 784.
  - TestFar green; check:far as before (it holds the fine levels; L2–L3's merged trees are to be judged in game).
    stands.cpp at 399 lines: split before it grows.
- **Split stands.cpp (6 Dec):** stamping a tile (stands.cpp, 213 lines) and its shapes, grown, kept, merged and
  footprinted (stands_shapes.cpp, 203); floor division once, Stands::down.
- **Phase 7, the main thread (6 Dec).** TestFarPass now also reports the main thread's `Far view:` zones, a call at a
  time. At 200 m/s the update was 2.4 ms late in the run (worst 4.2): choose p50 1.09 / p95 2.25, roots 0.24, want
  0.05, install cheap. perf: all of it inlined into Choice::choose, a quarter in its `finer` lambda. Counted
  (temporary, removed): 2 407 tiles visited a choosing, and **11 257 finer searches**, an unbuilt tile looking for
  built ones under it, where over new land there are none.
  - Held counts each tile's ready tiles BELOW (3) levels under it (Held::readyBelow, kept as tiles are taken and let
    go); finer stops where there are none. 11 257 → 440 a choosing; choose p50 1.09 → 0.68.
  - Held's tiles hashed (std::map → unordered_map: references stay put on a rehash, what Choice holds). choose p50
    0.68 → 0.51, p95 1.37. Update late in the run 2.4 → 1.5 ms mean, worst ~3. TestFar, TestFarRelief,
    TestPlanetarium green. Under 1 ms still to go: 2 400 visits at ~200 ns each, chosen every frame in flight.
- **Phase 7, the walk's cost (6 Dec).** Places looked up once a visit (distance and sight each looked it up), the
  frame's scale worked out once a choosing, the held entry found once; a tile wholly in sight (Choice::Sight::All)
  spares its children the sight test. choose p50 0.51 → 0.46. With line info (choice.cpp alone, `-g`, temporary),
  perf: half of choose is the hash lookups (places, held) and the key's hash. A flat, linearly probed places table was
  tried and was no faster (0.53, first slower still: Key::Hash's z and level lie above an 18-bit mask): reverted.
  Update late at 200 m/s ~1.4 ms mean (2.4 at the phase's start); under 1 ms not reached flying fast at low height,
  where 2 400 tiles are walked every frame.
- **Phase 7, walls facing away (6 Dec).** The vertex shader collapses a box's wall or skirt facing away from the eye,
  its way out found from its cell's own corners (a region laid mirrored would turn the triangles' winding round, so
  not the material's back-face culling). Its own box stands in front of it; drawn, a stand-in's far walls showed
  through the land before it. glslangValidator clean; staged. To be seen in game: the overlap when flying low.
- **Phase 6, the default (6 Dec).** NEW_WORLD_SIZE 628320 → 314160 (radius 50k): the create screen's draft and
  terra's project create both read it; codes keep their meaning. UI typecheck clean.
- **Phase 6, levels 6+ at creation: a snag (6 Dec).** A far tile is kept by FAR_SOURCES (a hash of the far view's
  code: every build that touches it, every release, makes every kept tile stale) and by the horizon as the server
  sends it, block ids included (the server's registry: not known in the create screen, before any server). So made
  at creation, they'd be made against ids the menu doesn't have, and thrown away at the next release. And in the
  flight they're hardly built: L4 98, L5 28 of 3 400, L6+ only the roots' sketches. Raised before building it.
- **Phase 6, the coarse land made ahead (6 Dec; the user chose this over making it at creation).** order::forehand
  lists every tile from level 6 up within the tiling, coarsest first (from the first level under 20 000 tiles in all,
  on a planet too big for level 6). The game's far view (Tiles::Opts::forehand) hands it to its workers: when nothing's
  wanted, up to half of them build the next one not kept, and keep it; it's meshed and sent only if it's been wanted
  meanwhile. TileCache takes Opts now, `hold` among them: its own world's tiles from that level up are never swept,
  nor counted against the cap. A radius-50k planet: 17 046 tiles (~39 MB), listed in 0.5 ms, built in 4.3 ms
  (coarsest) to 5.2 ms (finest) each on one thread: ~85 s of one thread, ~20 s on four. TestFarAhead (new): the
  list's order, wholeness and limit; a held tile through a sweep with a cap of one byte. TestFar, TestFarRelief,
  TestFarPalette, TestPlanetarium pass. Not yet seen in game.
