# Sprint 151: made once, read after

Sprints 147–150 made far tiles cheaper by asking less of the land each time, and the far view got coarser for it:
fast, and poor from any distance. The other way is to stop working out at every load what the world code already
decided. **Anything the code decides is made once, kept, and read after; runtime only reads it and adds what's
fine.**

## Where a load goes (8 Dec)

A cold load standing on the ground (TestFarPass's settling, `FAR_PASS_SPEEDS=""`, `FAR_PASS_NO_AHEAD=1`), Red Steppe
(`TF27.Z3E3cTNyZnc.BAKAqoCAAWZAgICAgICAgICCVQ`, radius 100k), 4 workers, an empty tile cache: ~8.5 s wall, 34 s of
work (the developer sees ~6 s in game). Split by temporary timers (removed) and terragen's stages turned on in the
workers:

| Work | Share | Done again every load |
|---|---|---|
| terragen's column reads | ~50% | |
| · the river network grown the first time in a region (under, grow, index, rings) | 12% | once a region |
| · the rivers' valleys under each column (carve, lattice) | 10% | |
| · the river lines and banks (ground) | 9% | |
| · the smooth surface | 7% | |
| · the rest (climate, rock, soil, landforms, …) | 12% | |
| tree shapes grown (80% of it each species' reference crown, `footprintOf`) | 13% | once a species |
| trees stamped | 6% | |
| plants' mesh | 7% | |
| plants' kinds chosen | 4% | |
| relief, pack, cache write | 5% | |
| the planet model (3.2 s, the first time) | | kept already |

By level: L0 27%, L1–L3 47%, the roots 4%. The eye on the ground wants L0–L3, which is why a load barely grows with
the planet. Dropping the finest river levels was measured (terragen −17% for one, −20% for two) and **not chosen**:
the fine streams stay.

**Found:** kept far tiles, the coarse levels made ahead and kept tree shapes are all keyed by `FAR_SOURCES`, the hash
of the far view's code (`tiles/tilecache.cpp`). Every release makes every one of them cold.

## Decided

- **Every river level stays.** Nothing here changes the land; no world code bump.
- **Bakes are keyed by the world code and terragen's version**, never by the far view's code.
- **Kept by code, not by world:** one cache a code (`<cache>/bake/<code hash>/`), shared by worlds of the same code
  and by clients joining one. A client makes its own from the code (deterministic); sending it is for later, if
  making it proves slow.
- **Exact or far-only, and never mixed.** An exact bake is what terragen would work out anyway, so the near world may
  read it and land stays byte for byte (check:terragen, the goldens, check:land-order). A far-only bake may be
  floats; the near world never reads it.
- **Three tiers:**
  - the game's build: the palette, grain and motion store, as now;
  - the world's creation: what's planet-wide and affordable;
  - a first visit, kept: what's too big for creation, made by background workers ahead of the player.
- **The low-end setting** is the heightfield's spacing (64, 32 or 16 blocks): creation time and disk against how good
  coarse land looks. Reading is cheap at every tier.
- **The creation budget** is set from phase 0's numbers, not guessed.

## What's baked

| Bake | Kind | When | Replaces |
|---|---|---|---|
| The planet model | exact | creation | kept already |
| **Plant species**: the world's lineages, each one's reference crown, the merged far shapes per level | exact | creation | 13% of a load |
| **River network**: every level's branches, their index, the runs round a cell, the coarse lattice | exact | coarse levels at creation; the finest by region, first visit, kept | ~15% of a load, and the near world's generation by as much |
| **Heightfield**: a planet grid of height, water, the top's substance, biome, plant cover | far | creation | coarse tiles (L4 up), flight, Planetarium, the map |
| **Plant field**: on the heightfield's grid, the canopy's lineage, its density, the undergrowth's colour | far | creation | the far view's kinds; populations later |
| Animals (later, not this sprint): species and density on the same grid | | creation | |

Not baked: each tree's spot (~400M a planet) and each column (~10¹⁰): they stay procedural, made cheap by what's baked
(a tree a lookup into its species' shape; a column a lookup into the rivers, plus the fast bands).

## Phases

0. **Measure.** The river network whole: branches by level, bytes in a compact form, time to grow, at radius 50k and
   100k, land only. The heightfield's time by spacing. Baseline: the cold load above, and the same load warm.
   Decides how much of the rivers creation makes.
1. **Keys.** Far tiles, made-ahead levels and tree shapes kept by a format version bumped on purpose and the world
   code's version, not `FAR_SOURCES`. A place seen once reads from disk after a release. A stale or missing kept file
   is made again and said in the log.
2. **Plant species.** At creation every lineage's reference crown and merged shapes grown and kept; `Stands` reads
   them. Exact: check:far as before.
3. **The river network.** A compact format on disk, mapped; the coarse levels written at creation, the finest region
   by region as they're first grown, kept; `Streams` reads before it grows. Its memory said by `trace::owned` (missed
   until now). The land byte for byte: test:hot terragen, check:terragen, check:land-order.
4. **Heightfield and plant field.** Made at creation at the chosen spacing; tiles whose cells are that wide or wider
   (and the roots, the made-ahead levels) built from them, not from columns. The Planetarium and the map read them.
5. **Creation.** The create screen says each step as it goes; the setting in the menu; a client joining a code it
   hasn't baked shows it being made.
6. **Level 0 shared with the near world** (not a bake; sprint 147's phase 5): its tiles read the columns the client's
   land maker already made. The biggest of what's left when walking.

## Measures

- The cold load (TestFarPass settling) and the same load warm, wall and work, by stage. Run three times a side.
- The load again after a release-like change to the far view's code: should read, not build.
- perf:gen: the near world's generation with the rivers baked.
- Creation's time and bytes, by step and setting, at 50k and 100k.

## Targets

- A cold load in game at about half today's (6 s → ~3 s); after a release, a place seen before in under a second.
- The near world's generation no slower, the rivers' share smaller.
- check:terragen, the goldens and check:land-order unchanged throughout.

## Not this sprint

- Fewer river levels, or any change to the land.
- Animals.
- The fast bands' cost per column (sprint 150 phases 2 and 3 carry on beside this).
- Sending bakes from the server.

## Log

**8 Dec: phases 1–3.** The cold load as above (Red Steppe, 4 workers, the planet model kept), three runs a side:

| | before | after |
|---|---|---|
| work, all tiles | 33.6–34.0 s | 28.0–28.3 s |
| wall (the test's) | 8.55–8.66 s | 7.14–7.24 s |
| terragen's reads (survey) | 16.4–16.6 s | 12.7–12.8 s |
| tree shapes grown in tiles | 4.4 s | 1.7 s (each tree's own, levels 0–2; kept too) |

- **Phase 1, keys.** `HashGridSources.cmake` names what it hashes "stable" in a release (`STABLE`, the tag; a stamp
  file reruns the hashes when that changes), so kept grids, atlas extents, river regions, far tiles and plants'
  shapes outlive a release. Each name still carries its layout: grids `GRID_SIZE`, the rest `KEPT_FORMAT`, far tiles
  `FAR_FORMAT` (tilecache.h). A dev tree keeps the source hashes. **TestFarFormat** pins what FAR_FORMAT builds: six
  tiles of the small planet (a stamped wood, the hand-over, surveyed, coarse, a sketch) hashed; a change that shows in
  a tile fails it until FAR_FORMAT and the pin go up together. TestFar's fixtures moved to `tests/unit/far_fixtures.h`.
- **Phase 2, plant species.** `Stands::bake`: every tree lineage's reference shape (the canopy and understory, as the
  forest files them) grown on all cores and kept, when the far view's world model is made (`Generator::bake`, the
  step "plants' shapes", the loading screen's "Growing the plants"). Red Steppe: 0.7 s. Shapes moved from under the
  tiles (swept by the tile cache's cap) to `<cache>/far-plants/<build>/<code>`, never swept, not keyed by block ids.
  TestFarFormat unchanged: the same shapes.
- **Phase 3, river regions.** A level's region, once built, is kept beside the world's grid
  (`grids/<build>-<code>.kept/streams/<level>/<ri>_<rj>_<rl>`: zigzag varint deltas, the cubes in key order) and read
  back by any later session or process (`Streams::made`, streams_kept.cpp; `loadKept`/`saveKept` in grid_file.cpp).
  Only where the game asks (`keepGridsIn(..., Keep::Land)`): terragen's tests keep grids alone, so they still build the
  land they test. A branch two regions share is read into each; a read visiting it twice cuts and wets as once (every
  comparison in `cut()` is strict). **RegionsKept** (slow): 1 200 columns over three patches read with every region
  grown, then by a new world reading them back: 0 differ, 249 regions read in ~3 ms against 57–65 ms of their own
  building. check:terragen 43/43 with the probe's server reading kept regions; terragen hot and slow, TestFar,
  TestFarRelief, TestFarPalette, TestFarAhead, TestFarSurvey, TestPlanetarium green.
  - What a load keeps: 395 regions, 2.3 MB (level 1 0.14 MB … level 5, the finest, 1.2 MB). By area: level 1 ~0.15 KB
    a km², 2 ~0.7, 3 ~2.8, 4 ~11, 5 ~44. Over a whole planet's land at radius 100k (~40 000 km²): levels 1–3 ~140 MB,
    level 4 ~400 MB, level 5 ~1.7 GB. So levels 1–3 can be made for the whole planet; the finest only as visited.
  - Their memory said (`terragen::memory`, base/memory.h: "Terrain: river regions", live bytes and count, every
    world's), wired to `trace::owned` in main.cpp. The rule missed since sprint 147.

**Measured against phases 4 and 6 (raised, not built):**
- **Phase 4, the heightfield, is what the made-ahead levels already are.** With them on (the game's way), a radius-100k
  planet builds 8 194 level-7 tiles (24 s of work) once and keeps them; since phase 1 they outlive releases. A second
  planet-wide format would duplicate them. Standing on the ground the load wants levels 0–3; the levels a heightfield
  could serve are only the roots' sketches (4.2 s of the 28) and level 10 (1.6 s), which the made-ahead levels serve
  after their first making.
- **Phase 6, sharing level 0 with the near world**, measured in sprint 147: level-0 tiles the near world fully covers
  aren't built already, so only the ring at the seam is shared (1 656 → 1 603 tiles built). Level 0's cost is the ring
  *outside* the near world, every cell read for the hand-over.

**8 Dec, later: the rivers' lattice kept; planet-wide rivers and phases 4 and 6 dropped.**

| | phases 1–3 | + lattice pages |
|---|---|---|
| work, all tiles (warm: land kept) | 28.0–28.3 s | 23.4–23.7 s |
| wall (warm) | 7.14–7.24 s | 6.02–6.06 s |
| terragen's reads (survey, warm) | 12.7–12.8 s | 10.2 s |
| wall, a first visit (nothing kept but the planet) | 8.55–8.66 s | 7.24–7.27 s |

- **The coarse levels' lattice, paged.** Its nodes (each cut exactly by levels 1–3) were made per thread, each worker
  again, in 4 096 slots that turned over. Now 64×64 nodes a page (512 blocks across), made whole by one thread, shared
  by all (256 kept in memory, the oldest asked for let go), and kept on disk beside the regions
  (`<code>.kept/lattice/<face>/<pi>_<pj>`, deltas). `Streams::pageOf`/`fetchPage`/`makePage`, streams_coarse.cpp.
  Its memory said as "Terrain: river lattice". A load keeps ~105 pages, 2.8 MB. The land unchanged: terragen hot
  and slow (the goldens), RegionsKept, check:terragen 43/43 reading kept pages, TestFar* green. Sharing alone is
  most of the first-visit gain (nothing kept: 8.6 → 7.3 s); reading kept pages and regions the rest.
- **The whole planet's coarse river levels at creation: built, measured, dropped.** Radius 100k, 8 cores: level 1
  6 224 regions 2.0 s 6.8 MB, level 2 24 320 regions 8.6 s 27 MB, level 3 97 136 regions 43.5 s 102 MB. A first visit
  with levels 1–2 already kept: 7.00–7.05 s against 7.24–7.27 s with nothing kept, 3%: a load's own regions of those
  levels are few and cheap; the cost is level 4–5's regions and the cutting. Not worth 11 s of creation and 30 000
  files. Regions stay kept as first visited.
- **Phases 4 and 6 dropped** (above: neither helps a load's runtime).
- **Unexplained, once each, not reproduced since:** DeterminismGolden and Volcanoes failed after the kept-file names
  changed; undoing the names passed, and restoring them passed too, then 4 runs from fresh grids (two processes at
  once) all passed. check:terragen once gave 0/0 columns (its probe logged nothing); 3 runs after, and 3 from no kept
  land, 43/43, and no core dump. Kept files are written whole (a part, then a rename). Kept land lasts, so a bad one
  would too: watch for it.
